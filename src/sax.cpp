/***************************************************************************
                          |FILENAME|  -  description
                             -------------------
    begin                : |DATE|
    copyright            : (C) |YEAR| by |AUTHOR|
    email                : |EMAIL|
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "dinterpreter.hpp"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>
#include <expat.h>

#ifdef USE_XMLSAX_CURL
#include <curl/curl.h>
#endif

// Callback strings are copied into DString (std::string).
static_assert(std::is_same<XML_Char, char>::value,
              "IDLffXMLSAX needs Expat built with char XML_Char");

namespace {

DStructGDL* GetOBJ(BaseGDL* self, EnvUDT* e)
{
  if (!self || self->Type() != GDL_OBJ)
    ThrowFromInternalUDSub(e, "Objptr not of type OBJECT. Please report.");
  if (!self->Scalar())
    ThrowFromInternalUDSub(e, "Objptr must be a scalar. Please report.");
  const auto id = (*static_cast<DObjGDL*>(self))[0];
  auto* object = GDLInterpreter::GetObjHeapNoThrow(id);
  if (!object)
    ThrowFromInternalUDSub(e, "Object ID <" + i2s(id) + "> not found.");
  return object;
}

struct SaxLocation {
  uint64_t line;
  uint64_t column;
};

DInt& haltTag(DStructGDL* object, unsigned index)
{
  return (*static_cast<DIntGDL*>(object->GetTag(index)))[0];
}

struct CloseFile {
  void operator()(FILE* file) const noexcept { std::fclose(file); }
};

struct FreeParser {
  void operator()(XML_Parser parser) const noexcept { XML_ParserFree(parser); }
};

// Expat emits plain names, URI + local, or URI + local + prefix.
// A control character forbidden in XML 1.0 cannot occur in any field.
constexpr char nsSeparator = '\x1f';

struct SaxName {
  DString uri, local, qualified;

  explicit SaxName(const char* name)
  {
    const auto* first = std::strchr(name, nsSeparator);
    if (!first) {
      local = qualified = name;
      return;
    }
    uri.assign(name, first);
    const auto* prefix = std::strchr(first + 1, nsSeparator);
    if (prefix) {
      local.assign(first + 1, prefix);
      qualified = DString(prefix + 1) + ':' + local;
    } else {
      local = qualified = first + 1;
    }
  }
};

// Keep the existing object layout for SAVE/RESTORE. GDL has never used
// _XML_LOCATOR. Store NAMESPACE_PREFIXES (bit 0) and SCHEMA_CHECKING (bits 1
// and 2) there, never a pointer.
DLong64& packedOptions(DStructGDL* object)
{
  const auto index = object->Desc()->TagIndex("_XML_LOCATOR");
  return (*static_cast<DLong64GDL*>(object->GetTag(index)))[0];
}

bool prefixOption(DStructGDL* object) { return packedOptions(object) & 1; }
SizeT schemaOption(DStructGDL* object) { return (packedOptions(object) >> 1) & 3; }

DInt& validationMode(DStructGDL* object)
{
  const auto index = object->Desc()->TagIndex("VALIDATION_MODE");
  return (*static_cast<DIntGDL*>(object->GetTag(index)))[0];
}

void setOptions(EnvUDT* e, bool init)
{
  auto* object = GetOBJ(e->GetParDefined(0), e);
  const auto prefixes = e->GetKeywordIx("NAMESPACE_PREFIXES");
  // Forwarded undefined variables and !NULL leave the default or current value intact.
  const auto level = [e](const char* name, SizeT value) {
    if (auto* requested = e->GetDefinedKW(e->GetKeywordIx(name))) {
      if (requested->Scalar2Index(value) <= 0 || value > 2)
        e->Throw(DString(name) + " must be 0, 1 or 2.");
    }
    return value;
  };
  // Check all options before committing any. Expat has no schema validator.
  const auto mode = level("VALIDATION_MODE", init ? 1 : validationMode(object));
  const auto schema = level("SCHEMA_CHECKING", init ? 0 : schemaOption(object));
  const bool prefix = e->GetDefinedKW(prefixes) ? e->BooleanKeywordSet(prefixes)
                                               : (!init && prefixOption(object));
  validationMode(object) = static_cast<DInt>(mode);
  packedOptions(object) = static_cast<DLong64>((schema << 1) | prefix);
}

struct NamespaceAttribute {
  DString name, value;
  SizeT position;
};

// For text-only entities, keep the unexpanded spelling only if there are
// references to follow. Expat already owns the replacement text.
struct EntityValue {
  const std::size_t length;
  const bool textOnly;
  DString references;

  EntityValue(const char* value, std::size_t size)
    : length(size), textOnly(!std::memchr(value, '<', size))
  {
    if (textOnly && std::memchr(value, '&', size)) references.assign(value, size);
  }
};

using Entities = std::unordered_map<DString, EntityValue>;

struct EntityCursor {
  const Entities::value_type* declaration;
  std::size_t next = 0;
};

enum class SaxInput { File, String, Url };
constexpr std::size_t chunkSize = 64 * 1024;

// All native resources belong to one ParseFile invocation. Active sessions
// are found by object ID. No native pointer is stored in an object tag, since
// user code can copy, SAVE or overwrite tags.
class SaxParseSession {
  DObj objectId_;
  unsigned haltIndex_;
  std::unique_ptr<FILE, CloseFile> file_;
  DString xml_;
  std::size_t offset_ = 0;
  std::unique_ptr<std::remove_pointer_t<XML_Parser>, FreeParser> parser_;
  std::exception_ptr callbackException_;
  SaxLocation tagStart_{}; // valid while startTag is not empty
  SaxParseSession* previous_ = nullptr;
  static SaxParseSession* innermost_;

public:
  EnvUDT* const env;
  const SaxInput source;
  const DString filename;
  const DString uri;
  const bool prefixes;
  const DInt validation;
  bool checkDeclarations;
  std::vector<NamespaceAttribute> declarations;
  std::vector<DString> elements;
  bool inStartElement = false;
  DString startTag;
  bool inCData = false;
  DString text; // character data not yet reported
  std::unordered_map<DString, XML_Content_Type> models;
  Entities internalEntities;
  std::vector<EntityCursor> expansion;
  int64_t entityOffset = -1;
  uint64_t lastEventEnd = 0;

  // Sessions live on the C++ stack, so they always end in reverse order.
  static SaxParseSession* find(DObj objectId)
  {
    for (auto* session = innermost_; session; session = session->previous_)
      if (session->objectId_ == objectId) return session;
    return nullptr;
  }

  SaxParseSession(EnvUDT* e, DObj objectId, const DString& input, SaxInput kind)
    : objectId_(objectId), env(e), source(kind),
      filename(kind == SaxInput::File ? input : ""),
      uri(kind == SaxInput::String ? "IDL STRING" : input),
      prefixes(prefixOption(e->GetObjHeap(objectId))),
      validation(validationMode(e->GetObjHeap(objectId))),
      checkDeclarations(validation == 2)
  {
    auto* object = e->GetObjHeap(objectId_);
    // Resolve the name before acquiring resources. Teardown and callback-stop
    // checks must not allocate even when handling an allocation failure.
    haltIndex_ = object->Desc()->TagIndex("HALT_PROCESSING");
    if (find(objectId_))
      e->Throw("ParseFile is already active on this object.");

    if (source == SaxInput::String) {
      // A callback can replace the caller's input, even in StartDocument.
      xml_ = input;
    } else if (source == SaxInput::File) {
      file_.reset(std::fopen(filename.c_str(), "rb"));
      if (!file_) e->Throw("file " + filename + " does not exist.");
    }
    parser_.reset(XML_ParserCreateNS(nullptr, nsSeparator));
    if (!parser_) e->Throw("Couldn't allocate memory for parser.");

    XML_SetReturnNSTriplet(parser(), 1);
    XML_SetUserData(parser(), this);
    haltTag(object, haltIndex_) = 0;
    previous_ = innermost_;
    innermost_ = this;
  }

  SaxParseSession(const SaxParseSession&) = delete;
  SaxParseSession& operator=(const SaxParseSession&) = delete;

  ~SaxParseSession()
  {
    assert(innermost_ == this);
    innermost_ = previous_;
    // A callback can explicitly destroy SELF. Never retain a pointer to its
    // structure or tags across a call into the interpreter.
    auto* object = GDLInterpreter::GetObjHeapNoThrow(objectId_);
    if (object) haltTag(object, haltIndex_) = 0;
  }

  XML_Parser parser() const { return parser_.get(); }

  std::size_t read(char* buffer, std::size_t size)
  {
    if (file_) {
      const auto length = std::fread(buffer, 1, size, file_.get());
      if (std::ferror(file_.get())) env->Throw("Error reading XML file: " + filename);
      return length;
    }
    const auto length = xml_.copy(buffer, size, offset_);
    offset_ += length;
    return length;
  }

  // Expat can return the decoded source of the current start tag. Ask
  // only when an override needs its location or xmlns attribute order.
  static void XMLCALL appendMarkup(void* data, const XML_Char* text, int length) noexcept
  {
    auto& session = *static_cast<SaxParseSession*>(data);
    try {
      session.startTag.append(text, length);
    } catch (...) {
      session.callbackException_ = std::current_exception();
    }
  }

  const DString& markup()
  {
    if (startTag.empty()) {
      // Expat moves its current position when it converts the tag to UTF-8.
      tagStart_ = eventLocation();
      XML_SetDefaultHandlerExpand(parser(), appendMarkup);
      XML_DefaultCurrent(parser());
      XML_SetDefaultHandlerExpand(parser(), nullptr);
      rethrowCallbackException();
    }
    return startTag;
  }

  // Expat supplies namespace declarations separately, in declaration order.
  // Merge them back at their original positions. Only inspect the spelling
  // of names here. Expat supplies the decoded attribute values throughout.
  void orderDeclarations()
  {
    if (declarations.empty()) return;
    const auto& tag = markup();
    auto decl = declarations.begin();
    auto pos = tag.find_first_of(" \t\r\n");
    for (SizeT index = 0; decl != declarations.end() && pos != DString::npos; ++index) {
      const auto name = tag.find_first_not_of(" \t\r\n", pos);
      const auto end = tag.find_first_of(" \t\r\n=", name);
      if (end == DString::npos) break;
      if (tag.compare(name, end - name, decl->name) == 0) {
        decl->position = index;
        ++decl;
      }
      const auto quote = tag.find_first_of("\"'", end);
      if (quote == DString::npos) break;
      pos = tag.find(tag[quote], quote + 1);
      if (pos != DString::npos) ++pos;
    }
  }

  SaxLocation eventLocation() const
  {
#if XML_MAJOR_VERSION > 2 || (XML_MAJOR_VERSION == 2 && XML_MINOR_VERSION >= 9)
    return {XML_GetCurrentLineNumber64(parser()), XML_GetCurrentColumnNumber64(parser()) + 1};
#else
    return {XML_GetCurrentLineNumber(parser()), XML_GetCurrentColumnNumber(parser()) + uint64_t{1}};
#endif
  }

  SaxLocation location()
  {
    if (!inStartElement) return eventLocation();
    // IDL reports the cursor after the start tag, in one-based characters.
    const auto& tag = markup();
    auto result = tagStart_;
    bool cr = false;
    for (unsigned char c : tag) {
      if (c == '\r' || c == '\n') {
        if (c != '\n' || !cr) ++result.line;
        result.column = 1;
      } else if ((c & 0xc0) != 0x80) {
        ++result.column;
      }
      cr = c == '\r';
    }
    return result;
  }

  DString errorMessage() const
  {
    const auto code = XML_GetErrorCode(parser());
    if (code == XML_ERROR_TAG_MISMATCH && !elements.empty())
      return "expected end of tag '" + elements.back() + "'";
    const auto* message = XML_ErrorString(code);
    return message ? message : "";
  }

  bool stopped() const
  {
    auto* object = GDLInterpreter::GetObjHeapNoThrow(objectId_);
    return !object || haltTag(object, haltIndex_) != 0;
  }
  void stop()
  {
    // IDL continues the in-memory document, including later errors. Its
    // behavior should not depend on how we split a string across Expat reads.
    if (source == SaxInput::String) return;
    auto* object = GDLInterpreter::GetObjHeapNoThrow(objectId_);
    if (object) haltTag(object, haltIndex_) = 1;
  }

  template<typename Callback>
  void callback(Callback&& invoke) noexcept
  {
    // Expat may deliver more callbacks after XML_StopParser. Suppress them,
    // but let resource-owning handlers release their arguments first.
    if (callbackException_ || stopped()) return;
    try {
      invoke();
    } catch (...) {
      callbackException_ = std::current_exception();
    }
    if (callbackException_ || stopped()) XML_StopParser(parser(), XML_FALSE);
  }

  void rethrowCallbackException() const
  {
    if (callbackException_) std::rethrow_exception(callbackException_);
  }
};

SaxParseSession* SaxParseSession::innermost_ = nullptr;

SaxParseSession& sessionFrom(void* data)
{
  return *static_cast<SaxParseSession*>(data);
}

SaxParseSession* activeSession(EnvUDT* e)
{
  auto* self = e->GetParDefined(0);
  GetOBJ(self, e); // validates SELF
  return SaxParseSession::find((*static_cast<DObjGDL*>(self))[0]);
}

// The interpreter frame owns each supplied argument. Only construct arguments
// accepted by the override; SAX subclasses may declare fewer parameters.
class SaxMethodCall {
  // The frame borrows the address of SELF until stack_ destroys it.
  DObjGDL* object_;
  StackGuard<EnvStackT> stack_;
  DPro* method_;
  EnvUDT* env_;
  int parameter_ = 1; // SELF occupies parameter zero.

  void add(std::unique_ptr<BaseGDL> value)
  {
    env_->SetNextPar(value.get());
    value.release();
    ++parameter_;
  }

public:
  SaxMethodCall(EnvUDT* e, const DString& name)
    : stack_(e->Interpreter()->CallStack())
  {
    object_ = static_cast<DObjGDL*>(e->GetParDefined(0));
    method_ = GetOBJ(object_, e)->Desc()->GetPro(name);
    if (!method_) e->Throw("Method not found: " + name);
    // Retain ownership until push_back succeeds, including on allocation failure.
    auto frame = std::make_unique<EnvUDT>(e->CallingNode(), method_, &object_);
    e->Interpreter()->CallStack().push_back(frame.get());
    env_ = frame.release();
  }

  SaxMethodCall(const SaxMethodCall&) = delete;
  SaxMethodCall& operator=(const SaxMethodCall&) = delete;

  bool acceptsParameter() const { return method_->NPar() > parameter_; }

  void string(const char* value)
  {
    if (acceptsParameter())
      add(std::make_unique<DStringGDL>(value ? value : ""));
  }

  void string(const DString& value) { string(value.c_str()); }

  void number(uint64_t value)
  {
    if (acceptsParameter())
      add(std::make_unique<DLongGDL>(static_cast<DLong>(value)));
  }

  void element(const SaxName& parts)
  {
    string(parts.uri);
    string(parts.local);
    string(parts.qualified);
  }

  void characters(const XML_Char* value, int length)
  {
    if (acceptsParameter())
      add(std::make_unique<DStringGDL>(DString(value, length)));
  }

  void attributes(const XML_Char** attributes, const std::vector<NamespaceAttribute>& declarations)
  {
    if (!acceptsParameter()) return;
    SizeT count = 0;
    while (attributes[2 * count]) ++count;
    const auto total = count + declarations.size();
    if (!total) return;
    auto names = std::make_unique<DStringGDL>(dimension(total));
    auto values = method_->NPar() > parameter_ + 1
                    ? std::make_unique<DStringGDL>(dimension(total)) : nullptr;
    auto decl = declarations.begin();
    SizeT attr = 0;
    for (SizeT i = 0; i < total; ++i) {
      if (decl != declarations.end() && (attr == count || decl->position == i)) {
        (*names)[i] = decl->name;
        if (values) (*values)[i] = decl->value;
        ++decl;
      } else {
        (*names)[i] = SaxName(attributes[2 * attr]).qualified;
        if (values) (*values)[i] = attributes[2 * attr + 1];
        ++attr;
      }
    }
    add(std::move(names));
    if (values) add(std::move(values));
  }

  void run() { env_->Interpreter()->call_pro(method_->GetTree()); }
};

// IDL joins lines and distinguishes whitespace in element-only content.
// CDATA is always character data, even when it contains only blanks.
void flushText(SaxParseSession& session)
{
  if (session.text.empty()) return;
  bool ignorable = false;
  if (!session.inCData && !session.models.empty() && !session.elements.empty()) {
    const auto model = session.models.find(session.elements.back());
    ignorable = model != session.models.end() &&
                (model->second == XML_CTYPE_SEQ || model->second == XML_CTYPE_CHOICE) &&
                session.text.find_first_not_of(" \t\r\n") == DString::npos;
  }
  SaxMethodCall call(session.env, ignorable ? "IGNORABLEWHITESPACE" : "CHARACTERS");
  call.string(session.text);
  session.text.clear();
  call.run();
}

// Read one reference from Expat's raw input context. This context is valid
// only inside the callback. Accept UTF-8 and ASCII names in either UTF-16 byte
// order. Leave expansion, encoding checks and all replacement text to Expat.
DString referenceName(const char*& first, const char* last)
{
  if (last - first < 3) return {};
  if (*first == '&' && first[1] != 0) {
    const auto* end = std::find(first + 1, last, ';');
    if (end == last) return {};
    DString name(first + 1, end);
    first = end + 1;
    return name;
  }
  const int low = *first == 0 ? 1 : 0;
  if (first[low] != '&' || first[1 - low] != 0) return {};
  DString name;
  for (auto p = first + 2; last - p >= 2; p += 2) {
    if (p[1 - low] != 0 || static_cast<unsigned char>(p[low]) >= 128) break;
    if (p[low] == ';') {
      first = p + 2;
      return name;
    }
    name += p[low];
  }
  return {};
}

void entityEvent(SaxParseSession& session, const char* method, const DString& name)
{
  flushText(session);
  if (session.stopped()) return;
  SaxMethodCall call(session.env, method);
  call.string(name);
  call.run();
}

void endEntity(SaxParseSession& session)
{
  entityEvent(session, "ENDENTITY", session.expansion.back().declaration->first);
  session.expansion.pop_back();
}

// Expat's byte position stays on the outer reference during expansion.
// Follow nested references only as Expat emits their text. Never expand
// a value ourselves or infer a name by comparing replacement strings.
void entityText(SaxParseSession& session, std::size_t length)
{
  auto& stack = session.expansion;
  while (!stack.empty() && !session.stopped()) {
    auto& frame = stack.back();
    const auto& value = frame.declaration->second;
    if (frame.next == value.length && stack.size() > 1) {
      endEntity(session);
      continue;
    }
    if (!value.textOnly || frame.next >= value.length) return;
    const auto& refs = value.references;
    if (refs.empty() || refs[frame.next] != '&') {
      frame.next += length;
      return;
    }
    const auto end = refs.find(';', frame.next);
    if (end == DString::npos) return;
    const auto child = session.internalEntities.find(refs.substr(frame.next + 1, end - frame.next - 1));
    frame.next = end + 1;
    if (child == session.internalEntities.end()) {
      flushText(session); // a character reference
      return;
    }
    // Mixed markup has its own Expat events. Keep the enclosing boundary.
    if (!child->second.textOnly || stack.size() >= session.internalEntities.size()) {
      frame.next = DString::npos;
      return;
    }
    stack.push_back({&*child});
    entityEvent(session, "STARTENTITY", child->first);
  }
}

int64_t byteIndex(XML_Parser parser)
{
#if XML_MAJOR_VERSION > 2 || (XML_MAJOR_VERSION == 2 && XML_MINOR_VERSION >= 9)
  return XML_GetCurrentByteIndex64(parser);
#else
  return XML_GetCurrentByteIndex(parser);
#endif
}

void finishExpansion(SaxParseSession& session)
{
  while (!session.expansion.empty() && !session.stopped()) endEntity(session);
  session.entityOffset = -1;
}

// All callbacks in an expansion share the enclosing reference's byte index.
// Empty replacements have no callback. Look for their exact references in
// the gap between consecutive events, only when Expat retained those bytes.
void updateEntity(SaxParseSession& session)
{
  const auto parser = session.parser();
  const auto index = byteIndex(parser);
  if (index == session.entityOffset) return;
  if (!session.expansion.empty()) finishExpansion(session);
  if (index < 0 || session.stopped()) return;

#if XML_MAJOR_VERSION > 2 || (XML_MAJOR_VERSION == 2 && XML_MINOR_VERSION >= 9)
  int64_t offset = 0;
  uint64_t size = 0;
  const auto* buffer = XML_GetInputContext64(parser, &offset, &size);
  const auto length = XML_GetCurrentByteCount64(parser);
#else
  int offset = 0, size = 0;
  const auto* buffer = XML_GetInputContext(parser, &offset, &size);
  const auto length = XML_GetCurrentByteCount(parser);
#endif
  if (!buffer || offset < 0) return;
  const auto begin = static_cast<uint64_t>(offset);
  const auto available = static_cast<uint64_t>(size);
  if (begin > available || static_cast<uint64_t>(length) > available - begin) return;
  const auto position = static_cast<uint64_t>(index);
  const auto previous = session.lastEventEnd;
  session.lastEventEnd = position + length;
  if (session.inCData) return;
  const auto* token = buffer + offset;
  if (!session.elements.empty() && !session.internalEntities.empty() &&
      previous < position && position - previous <= begin) {
    const auto* p = token - (position - previous);
    while (p < token) {
      const auto name = referenceName(p, token);
      const auto match = session.internalEntities.find(name);
      if (match == session.internalEntities.end() || match->second.length != 0) break;
      entityEvent(session, "STARTENTITY", name);
      if (session.stopped()) return;
      entityEvent(session, "ENDENTITY", name);
      if (session.stopped()) return;
    }
  }

  const auto* end = token + length;
  const auto name = referenceName(token, end);
  if (name.empty() || token != end) return;
  const auto match = session.internalEntities.find(name);
  if (match == session.internalEntities.end()) {
    // IDL starts a new Characters call at a predefined or numeric reference
    // and joins the following plain text to the replacement character.
    flushText(session);
    return;
  }
  session.entityOffset = index;
  session.expansion.push_back({&*match});
  entityEvent(session, "STARTENTITY", name);
}

bool beginEvent(SaxParseSession& session)
{
  if (!session.internalEntities.empty()) updateEntity(session);
  // A skipped reference inside a text replacement consumes no output bytes.
  if (!session.expansion.empty()) entityText(session, 0);
  if (session.stopped()) return false;
  flushText(session);
  return !session.stopped();
}

template<typename Arguments>
void callHandler(void* data, const char* name, Arguments&& arguments) noexcept
{
  auto& session = sessionFrom(data);
  session.callback([&] {
    if (!beginEvent(session)) return;
    SaxMethodCall call(session.env, name);
    arguments(call);
    call.run();
  });
}

void callHandler(void* data, const char* name) noexcept
{
  callHandler(data, name, [](SaxMethodCall&) {});
}

// Render the DTD content model without recursing on document nesting.
DString contentModel(const XML_Content* model)
{
  struct Frame {
    const XML_Content* node;
    unsigned next;
  };
  DString text;
  std::vector<Frame> stack{{model, 0}};
  while (!stack.empty()) {
    auto& frame = stack.back();
    const auto& node = *frame.node;
    const bool quantifiedGroup = (node.type == XML_CTYPE_SEQ || node.type == XML_CTYPE_CHOICE)
                              && node.quant != XML_CQUANT_NONE;
    if (frame.next == 0) {
      if (quantifiedGroup) text += '(';
      switch (node.type) {
        case XML_CTYPE_EMPTY: text += "EMPTY"; break;
        case XML_CTYPE_ANY: text += "ANY"; break;
        case XML_CTYPE_NAME: text += node.name; break;
        case XML_CTYPE_MIXED: text += "(#PCDATA"; break;
        case XML_CTYPE_SEQ:
        case XML_CTYPE_CHOICE: text += '('; break;
      }
    }
    if (frame.next < node.numchildren) {
      if (frame.next || node.type == XML_CTYPE_MIXED)
        text += node.type == XML_CTYPE_SEQ ? ',' : '|';
      const auto* child = &node.children[frame.next++];
      stack.push_back({child, 0});
      continue;
    }
    if (node.type == XML_CTYPE_SEQ || node.type == XML_CTYPE_CHOICE ||
        node.type == XML_CTYPE_MIXED) text += ')';
    if (quantifiedGroup) text += ')';
    switch (node.quant) {
      case XML_CQUANT_NONE: break;
      case XML_CQUANT_OPT: text += '?'; break;
      case XML_CQUANT_REP: text += '*'; break;
      case XML_CQUANT_PLUS: text += '+'; break;
    }
    stack.pop_back();
  }
  return text;
}

void XMLCALL eldecl(void* data, const XML_Char* name, XML_Content* model)
{
  auto parser = sessionFrom(data).parser();
  auto freeModel = [parser](XML_Content* value) { XML_FreeContentModel(parser, value); };
  std::unique_ptr<XML_Content, decltype(freeModel)> content(model, freeModel);
  callHandler(data, "ELEMENTDECL", [&](SaxMethodCall& call) {
    auto& session = sessionFrom(data);
    if (session.validation != 0) session.models.emplace(name, model->type);
    call.string(name);
    if (call.acceptsParameter()) call.string(contentModel(model));
  });
}

void XMLCALL attdecl(void* data, const XML_Char* elname,
                     const XML_Char* attname, const XML_Char* type,
                     const XML_Char* value, int required)
{
  callHandler(data, "ATTRIBUTEDECL", [&](SaxMethodCall& call) {
    call.string(elname);
    call.string(attname);
    if (std::strncmp(type, "NOTATION(", 9) == 0)
      call.string(DString("NOTATION ") + (type + 8));
    else
      call.string(type);
    call.string(required ? (value ? "#FIXED" : "#REQUIRED") : (value ? "null" : "#IMPLIED"));
    call.string(value);
  });
}

void XMLCALL entdecl(void* data, const XML_Char* name, int parameter,
                     const XML_Char* value, int length, const XML_Char*,
                     const XML_Char* systemId, const XML_Char* publicId,
                     const XML_Char* notation)
{
  // Declarations and expansions are different events. Expat provides
  // replacement text with an explicit length, including empty values.
  const char* event = value ? "INTERNALENTITYDECL" :
                      notation ? "UNPARSEDENTITYDECL" : "EXTERNALENTITYDECL";
  callHandler(data, event, [&](SaxMethodCall& call) {
    if (parameter) call.string(DString("%") + name);
    else call.string(name);
    if (value) {
      if (!parameter) sessionFrom(data).internalEntities.emplace(name, EntityValue(value, length));
      call.characters(value, length);
    } else {
      call.string(publicId);
      call.string(systemId);
      if (notation) call.string(notation);
    }
  });
}

void XMLCALL skippedEntity(void* data, const XML_Char* name, int parameter)
{
  callHandler(data, "SKIPPEDENTITY", [&](SaxMethodCall& call) {
    if (parameter) call.string(DString("%") + name);
    else call.string(name);
  });
}

// Entities stored outside the document are not loaded. Report each reference in
// the content, otherwise the text would go missing without notice. The context
// lists namespace bindings (with '=') and the names of the open entities.
int XMLCALL externalEntityRef(XML_Parser parser, const XML_Char* context,
                              const XML_Char*, const XML_Char*, const XML_Char*)
{
  auto* data = XML_GetUserData(parser);
  if (!context) {
    // The unread external subset or parameter entity may declare elements.
    sessionFrom(data).checkDeclarations = false;
    return XML_STATUS_OK;
  }
  callHandler(data, "SKIPPEDENTITY", [&](SaxMethodCall& call) {
    const auto& internal = sessionFrom(data).internalEntities;
    const DString open(context);
    for (SizeT begin = 0; begin <= open.size();) {
      const auto end = std::min(open.find('\f', begin), open.size());
      const auto name = open.substr(begin, end - begin);
      if (name.find('=') == DString::npos && !internal.count(name)) return call.string(name);
      begin = end + 1;
    }
  });
  return XML_STATUS_OK;
}

void XMLCALL processingInstruction(void* data, const XML_Char* target, const XML_Char* text)
{
  callHandler(data, "PROCESSINGINSTRUCTION", [&](SaxMethodCall& call) {
    call.string(target);
    call.string(text);
  });
}

void XMLCALL startElement(void* data, const XML_Char* name, const XML_Char** atts)
{
  auto& session = sessionFrom(data);
  session.callback([&] {
    if (!beginEvent(session)) return;
    SaxName parts(name);
    session.inStartElement = true;
    if (session.checkDeclarations && !session.models.count(parts.qualified)) {
      // A missing declaration is a recoverable validity error. We can check
      // this from Expat's declarations without validating content models.
      const auto location = session.location();
      SaxMethodCall error(session.env, "ERROR");
      error.string(session.uri);
      error.number(location.line);
      error.number(location.column);
      error.string("no declaration found for element '" + parts.qualified + "'");
      error.run();
      if (session.stopped()) return;
    }
    SaxMethodCall call(session.env, "STARTELEMENT");
    call.element(parts);
    session.elements.push_back(std::move(parts.qualified));
    session.orderDeclarations();
    call.attributes(atts, session.declarations);
    call.run();
  });
  session.inStartElement = false;
  session.startTag.clear();
  session.declarations.clear();
}

void XMLCALL endElement(void* data, const XML_Char* name)
{
  callHandler(data, "ENDELEMENT", [&](SaxMethodCall& call) {
    call.element(SaxName(name));
    sessionFrom(data).elements.pop_back();
  });
}

void XMLCALL characters(void* data, const XML_Char* chars, int length)
{
  auto& session = sessionFrom(data);
  session.callback([&] {
    // A character reference decodes to one UTF-8 character (up to four bytes).
    if (!session.internalEntities.empty() || (!session.inCData && length <= 4))
      updateEntity(session);
    if (!session.expansion.empty()) entityText(session, length);
    // Bound pending text even for one enormous element on a streaming URL.
    // Never divide a UTF-8 character between two interpreter strings.
    auto remaining = static_cast<std::size_t>(length);
    while (remaining && !session.stopped()) {
      auto take = std::min(remaining, chunkSize - session.text.size());
      if (take < remaining)
        while (take && (chars[take] & 0xc0) == 0x80) --take;
      session.text.append(chars, take);
      chars += take;
      remaining -= take;
      if (remaining || session.text.size() == chunkSize) flushText(session);
    }
  });
}

void XMLCALL handle_comment(void* data, const XML_Char* comment)
{
  callHandler(data, "COMMENT", [&](SaxMethodCall& call) { call.string(comment); });
}

void XMLCALL startPrefixMapping(void* data, const XML_Char* prefix, const XML_Char* uri)
{
  callHandler(data, "STARTPREFIXMAPPING", [&](SaxMethodCall& call) {
    auto& session = sessionFrom(data);
    if (session.prefixes)
      session.declarations.push_back({prefix ? DString("xmlns:") + prefix : "xmlns",
                                      uri ? uri : "", DString::npos});
    call.string(prefix);
    call.string(uri);
  });
}

void XMLCALL endPrefixMapping(void* data, const XML_Char* prefix)
{
  callHandler(data, "ENDPREFIXMAPPING", [&](SaxMethodCall& call) { call.string(prefix); });
}

void XMLCALL startcdatasectionhandler(void* data)
{
  callHandler(data, "STARTCDATA");
  sessionFrom(data).inCData = true;
}

void XMLCALL endcdatasectionhandler(void* data)
{
  callHandler(data, "ENDCDATA");
  sessionFrom(data).inCData = false;
}

void XMLCALL notationdeclhandler(void* data, const XML_Char* name,
                                 const XML_Char*, const XML_Char* systemId,
                                 const XML_Char* publicId)
{
  callHandler(data, "NOTATIONDECL", [&](SaxMethodCall& call) {
    call.string(name);
    call.string(publicId);
    call.string(systemId);
  });
}

void XMLCALL startDTD(void* data, const XML_Char* name, const XML_Char* systemId,
                      const XML_Char* publicId, int)
{
  callHandler(data, "STARTDTD", [&](SaxMethodCall& call) {
    auto& session = sessionFrom(data);
    session.checkDeclarations = session.validation != 0 && !systemId;
    call.string(name);
    call.string(publicId);
    call.string(systemId);
  });
}

void XMLCALL endDTD(void* data) { callHandler(data, "ENDDTD"); }

#ifdef USE_XMLSAX_CURL
struct CurlLibrary {
  const CURLcode result = curl_global_init(CURL_GLOBAL_DEFAULT);
  ~CurlLibrary() { if (result == CURLE_OK) curl_global_cleanup(); }
};

struct UrlTransfer {
  SaxParseSession& session;
  XML_Status status = XML_STATUS_OK;
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> handle{curl_easy_init(), curl_easy_cleanup};

  // libcurl passes size == 1 and at most CURL_MAX_WRITE_SIZE body bytes.
  // Defer exceptions from SAX handlers until Expat and libcurl have returned.
  static std::size_t write(char* data, std::size_t, std::size_t bytes, void* context) noexcept
  {
    auto& transfer = *static_cast<UrlTransfer*>(context);
    long code = 0;
    if (curl_easy_getinfo(transfer.handle.get(), CURLINFO_RESPONSE_CODE, &code) != CURLE_OK ||
        code < 200 || code >= 300)
      return 0;
    transfer.status = XML_Parse(transfer.session.parser(), data, static_cast<int>(bytes), XML_FALSE);
    return transfer.status == XML_STATUS_OK ? bytes : 0;
  }

  // libcurl calls this about once a second, even if the server sends nothing.
  // The interpreter handles the interrupt itself once ParseFile has returned.
  static int interrupted(void*, curl_off_t, curl_off_t, curl_off_t, curl_off_t) noexcept
  {
    return sigControlC;
  }
};

XML_Status parseUrl(SaxParseSession& session)
{
  // One library lifetime, independent easy handles for nested parses.
  static const CurlLibrary library;
  auto* e = session.env;
  if (library.result != CURLE_OK) e->Throw("Could not initialize libcurl.");
  UrlTransfer transfer{session};
  auto* curl = transfer.handle.get();
  if (!curl) e->Throw("Could not allocate a libcurl handle.");
  const auto set = [&](CURLoption option, auto value) {
    const auto code = curl_easy_setopt(curl, option, value);
    if (code != CURLE_OK)
      e->Throw(DString("Could not configure XML URL transfer: ") + curl_easy_strerror(code));
  };
  const bool https = StrUpCase(session.uri.substr(0, 8)) == "HTTPS://";
#if LIBCURL_VERSION_NUM >= 0x075500
  set(CURLOPT_PROTOCOLS_STR, "http,https");
  set(CURLOPT_REDIR_PROTOCOLS_STR, https ? "https" : "http,https");
#else
  constexpr long protocols = CURLPROTO_HTTP | CURLPROTO_HTTPS;
  set(CURLOPT_PROTOCOLS, protocols);
  set(CURLOPT_REDIR_PROTOCOLS, https ? CURLPROTO_HTTPS : protocols);
#endif
  set(CURLOPT_URL, session.uri.c_str());
  set(CURLOPT_USERAGENT, "GDL-XMLSAX (+https://github.com/gnudatalanguage/gdl)");
#if defined(_WIN32) && defined(CURLSSLOPT_NATIVE_CA)
  // A relocated Windows package may lack the build system's CA bundle.
  set(CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));
#endif
  set(CURLOPT_FOLLOWLOCATION, 1L);
  set(CURLOPT_MAXREDIRS, 5L);
  set(CURLOPT_FAILONERROR, 1L);
  set(CURLOPT_NOSIGNAL, 1L);
  set(CURLOPT_CONNECTTIMEOUT, 30L);
  set(CURLOPT_LOW_SPEED_LIMIT, 1L);
  set(CURLOPT_LOW_SPEED_TIME, 30L);
  set(CURLOPT_WRITEFUNCTION, &UrlTransfer::write);
  set(CURLOPT_WRITEDATA, static_cast<void*>(&transfer));
  set(CURLOPT_NOPROGRESS, 0L);
  set(CURLOPT_XFERINFOFUNCTION, &UrlTransfer::interrupted);

  const auto result = curl_easy_perform(curl);
  // A deliberate short write cancels the download on a SAX stop, XML
  // failure or callback exception. Preserve the original result in each case.
  session.rethrowCallbackException();
  if (session.stopped() || transfer.status == XML_STATUS_ERROR)
    return transfer.status;
  if (result == CURLE_ABORTED_BY_CALLBACK) e->Throw("XML URL transfer interrupted.");
  long response = 0;
  if ((result == CURLE_OK || result == CURLE_HTTP_RETURNED_ERROR || result == CURLE_WRITE_ERROR) &&
      curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response) == CURLE_OK &&
      response && (response < 200 || response >= 300))
    e->Throw("XML URL request failed with HTTP status " + i2s(response) + ".");
  if (result != CURLE_OK)
    e->Throw(DString("XML URL transfer failed: ") + curl_easy_strerror(result));
  // Even an empty response must be finalized so Expat detects incomplete XML.
  return XML_Parse(session.parser(), "", 0, XML_TRUE);
}
#endif

XML_Status parseDocument(SaxParseSession& session)
{
#ifdef USE_XMLSAX_CURL
  if (session.source == SaxInput::Url) return parseUrl(session);
#endif
  const auto parser = session.parser();
  for (;;) {
    void* buffer = XML_GetBuffer(parser, static_cast<int>(chunkSize));
    if (!buffer) session.env->Throw("Couldn't allocate memory for parser.");
    const auto length = session.read(static_cast<char*>(buffer), chunkSize);
    const bool done = length < chunkSize;
    const auto status = XML_ParseBuffer(parser, static_cast<int>(length), done);
    if (done || status != XML_STATUS_OK || session.stopped()) return status;
  }
}

void handleFatalError(SaxParseSession& session)
{
  SaxMethodCall call(session.env, "FATALERROR");
  call.string(session.uri);
  const auto location = session.location();
  call.number(location.line);
  call.number(location.column);
  call.string(session.errorMessage());
  call.run();
}

} // namespace

namespace lib {
  BaseGDL* GDLffXmlSax___Init(EnvUDT* e)
  {
    setOptions(e, true);
    return new DLongGDL(1);
  }

  void GDLffXmlSax___Cleanup(EnvUDT* e)
  {
    // ParseFile owns its resources, including when a callback destroys SELF.
  }

  void GDLffXmlSax__ParseFile(EnvUDT* e)
  {
    auto* myObj = static_cast<DObjGDL*>(e->GetParDefined(0));
    auto* object = GetOBJ(myObj, e);
    // IDLffXMLSAX is a base class and must be subclassed to process a file.
    if (object->Desc()->Name() == "IDLFFXMLSAX") return;

    auto* input = e->GetParDefined(1);
    if (input->Type() != GDL_STRING) e->Throw("No xml file provided.");
    static const int xmlString = e->GetKeywordIx("XML_STRING");
    static const int url = e->GetKeywordIx("URL");
    const bool fromUrl = e->KeywordSet(url);
    const bool fromString = e->KeywordSet(xmlString);
    if (fromUrl && fromString) e->Throw("Conflicting keywords: URL and XML_STRING.");
    if (!input->Scalar()) {
      auto* caller = e->Caller();
      e->Throw("Expression must be a scalar in this context: " +
               (caller ? caller->GetString(input) : e->GetParString(1)) + ".");
    }
    const auto& value = (*static_cast<DStringGDL*>(input))[0];
    if (fromUrl) {
      const auto prefix = StrUpCase(value.substr(0, 8));
      if (value.find('\0') != DString::npos ||
          (prefix.compare(0, 7, "HTTP://") != 0 && prefix != "HTTPS://"))
        e->Throw("ParseFile requires an HTTP or HTTPS URL.");
#ifndef USE_XMLSAX_CURL
      e->Throw("ParseFile /URL requires GDL built with libcurl.");
#endif
    }
    const auto source = fromUrl ? SaxInput::Url : fromString ? SaxInput::String : SaxInput::File;
    SaxParseSession session(e, (*myObj)[0], value, source);
    const auto parser = session.parser();

    XML_SetParamEntityParsing(parser, XML_PARAM_ENTITY_PARSING_ALWAYS);
    XML_SetAttlistDeclHandler(parser, attdecl);
    XML_SetElementDeclHandler(parser, eldecl);
    XML_SetEntityDeclHandler(parser, entdecl);
    XML_SetNamespaceDeclHandler(parser, startPrefixMapping, endPrefixMapping);
    XML_SetCharacterDataHandler(parser, characters);
    XML_SetElementHandler(parser, startElement, endElement);
    XML_SetCommentHandler(parser, handle_comment);
    XML_SetCdataSectionHandler(parser, startcdatasectionhandler, endcdatasectionhandler);
    // Report declarations without fetching external subsets or entities.
    XML_SetDoctypeDeclHandler(parser, startDTD, endDTD);
    XML_SetProcessingInstructionHandler(parser, processingInstruction);
    XML_SetNotationDeclHandler(parser, notationdeclhandler);
    XML_SetSkippedEntityHandler(parser, skippedEntity);
    XML_SetExternalEntityRefHandler(parser, externalEntityRef);

    SaxMethodCall(e, "STARTDOCUMENT").run();
    if (session.stopped()) return;
    const auto status = parseDocument(session);
    session.rethrowCallbackException();
    if (session.stopped()) return;
    // A cancelled transfer or a fatal error has no EndDocument event.
    if (status == XML_STATUS_ERROR) {
      // A syntax error after a reference may be the next event. Expat's
      // input context is no longer available outside a parser callback.
      if (!session.expansion.empty() && byteIndex(parser) > session.entityOffset)
        finishExpansion(session);
      if (session.stopped()) return;
      flushText(session);
      if (!session.stopped()) handleFatalError(session);
      return;
    }
    SaxMethodCall(e, "ENDDOCUMENT").run();
  }

  void GDLffXmlSax__FatalError(EnvUDT* e)
  {
    if (auto* session = activeSession(e)) {
      const auto location = session->location();
      e->Throw("Parser SAX fatal error: File: " + session->uri + ", line: " +
               i2s(location.line) + ", column: " + i2s(location.column) +
               " :: " + session->errorMessage());
    }
  }

  void GDLffXmlSax__GetProperty(EnvUDT* e)
  {
    auto* self = e->GetParDefined(0);
    auto* object = GetOBJ(self, e);
    auto* session = SaxParseSession::find((*static_cast<DObjGDL*>(self))[0]);
    const bool prefixes = prefixOption(object);
    const auto schema = static_cast<DLong>(schemaOption(object));
    const DInt validation = validationMode(object);
    static const int FILENAME = e->GetKeywordIx("FILENAME");
    static const int NAMESPACE_PREFIXES = e->GetKeywordIx("NAMESPACE_PREFIXES");
    static const int PARSER_LOCATION = e->GetKeywordIx("PARSER_LOCATION");
    static const int PARSER_PUBLICID = e->GetKeywordIx("PARSER_PUBLICID");
    static const int PARSER_URI = e->GetKeywordIx("PARSER_URI");
    static const int SCHEMA_CHECKING = e->GetKeywordIx("SCHEMA_CHECKING");
    static const int VALIDATION_MODE = e->GetKeywordIx("VALIDATION_MODE");

    // The document itself has no public identifier. A DOCTYPE public
    // identifier describes the external subset, which we do not load.
    if (e->KeywordPresent(FILENAME))
      e->SetKW(FILENAME, new DStringGDL(session ? session->filename : ""));
    if (e->KeywordPresent(PARSER_PUBLICID))
      e->SetKW(PARSER_PUBLICID, new DStringGDL(""));
    if (e->KeywordPresent(PARSER_URI))
      e->SetKW(PARSER_URI, new DStringGDL(session ? session->uri : ""));
    if (e->KeywordPresent(NAMESPACE_PREFIXES))
      e->SetKW(NAMESPACE_PREFIXES, new DLongGDL(prefixes ? 1 : 0));
    if (e->KeywordPresent(SCHEMA_CHECKING))
      e->SetKW(SCHEMA_CHECKING, new DLongGDL(schema));
    if (e->KeywordPresent(VALIDATION_MODE))
      e->SetKW(VALIDATION_MODE, new DIntGDL(validation));
    if (e->KeywordPresent(PARSER_LOCATION)) {
      auto location = std::make_unique<DLongGDL>(dimension(2));
      if (session) {
        const auto position = session->location();
        (*location)[0] = static_cast<DLong>(position.line);
        (*location)[1] = static_cast<DLong>(position.column);
      }
      e->SetKW(PARSER_LOCATION, location.release());
    }
  }

  void GDLffXmlSax__StopParsing(EnvUDT* e)
  {
    if (auto* session = activeSession(e)) session->stop();
  }

  void GDLffXmlSax__SetProperty(EnvUDT* e)
  {
    setOptions(e, false);
  }

  void GDLffXmlSax__ExternalEntityDecl(EnvUDT* e) {
  }

  void GDLffXmlSax__IgnorableWhitespace(EnvUDT* e) {
  }

  void GDLffXmlSax__InternalEntityDecl(EnvUDT* e) {
  }

  void GDLffXmlSax__NotationDecl(EnvUDT* e) { }

  void GDLffXmlSax__ProcessingInstruction(EnvUDT* e) {
  }

  void GDLffXmlSax__Characters(EnvUDT* e)
  {
  }

  void GDLffXmlSax__AttributeDecl(EnvUDT* e)
  {
  }

  void GDLffXmlSax__Comment(EnvUDT* e)
  {
  }

  void GDLffXmlSax__ElementDecl(EnvUDT* e)
  {
  }

  void GDLffXmlSax__EndCDATA(EnvUDT* e)
  {
  }

  void GDLffXmlSax__EndDocument(EnvUDT* e)
  {
  }

  void GDLffXmlSax__EndDTD(EnvUDT* e)
  {
  }

  void GDLffXmlSax__EndElement(EnvUDT* e)
  {
  }

  void GDLffXmlSax__EndEntity(EnvUDT* e)
  {
  }

  void GDLffXmlSax__EndPrefixMapping(EnvUDT* e)
  {
  }

  void GDLffXmlSax__Error(EnvUDT* e)
  {
  }

  void GDLffXmlSax__SkippedEntity(EnvUDT* e)
  {
  }

  void GDLffXmlSax__StartCDATA(EnvUDT* e)
  {
  }

  void GDLffXmlSax__StartDocument(EnvUDT* e)
  {
  }

  void GDLffXmlSax__StartDTD(EnvUDT* e)
  {
  }

  void GDLffXmlSax__StartElement(EnvUDT* e)
  {
  }

  void GDLffXmlSax__StartEntity(EnvUDT* e)
  {
  }

  void GDLffXmlSax__StartPrefixmapping(EnvUDT* e)
  {
  }


  void GDLffXmlSax__UnparsedEntityDecl(EnvUDT* e)
  {
  }

  void GDLffXmlSax__Warning(EnvUDT* e)
  {
  }

}
