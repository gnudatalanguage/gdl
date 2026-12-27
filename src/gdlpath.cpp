/***************************************************************************
                       gdlpath.cpp  -  file names and wildcards
                             -------------------
    begin                : 2026
    copyright            : (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "includefirst.hpp"

#include "gdlpath.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <system_error>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <pwd.h>
#  include <unistd.h>
#endif

#include "gdlexception.hpp"
#include "str.hpp"

namespace fs = std::filesystem;

namespace gdlpath {

namespace {

  constexpr auto npos = std::string_view::npos;
  constexpr std::string_view separators = onWindows ? "/\\" : "/";
  constexpr std::string_view wildcards = "*?[";

  bool IsSeparator(char c) { return separators.find(c) != npos; }

  // ------------------------------------------------------------------------
  // Quoted text: inside this file a '\' always quotes the next character, and '/' is the only
  // separator. The constructor of Pattern translates the names of the user to this form.

  // Adds text whose characters are all ordinary ones.
  void AppendQuoted(std::string& out, std::string_view text)
  {
    static constexpr std::string_view special = "\\*?[]{},";
    for (const char c : text) {
      if (onWindows && c == '\\') {
        out += '/';
        continue;
      }
      if (special.find(c) != npos) out += '\\';
      out += c;
    }
  }

  std::string Unquote(std::string_view text)
  {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
      if (text[i] == '\\' && i + 1 < text.size()) ++i;
      out += text[i];
    }
    return out;
  }

  // The next of these characters that is not quoted, or npos.
  size_t FindUnquoted(std::string_view text, std::string_view chars, size_t pos = 0)
  {
    for (; pos < text.size(); ++pos) {
      if (text[pos] == '\\') ++pos;
      else if (chars.find(text[pos]) != npos) return pos;
    }
    return npos;
  }

  // The brace that closes a group whose content starts at pos, or npos.
  size_t FindClosingBrace(std::string_view text, size_t pos, bool escapes = true)
  {
    for (int depth = 1; pos < text.size(); ++pos) {
      pos = escapes ? FindUnquoted(text, "{}", pos) : text.find_first_of("{}", pos);
      if (pos == npos) break;
      depth += text[pos] == '{' ? 1 : -1;
      if (depth == 0) return pos;
    }
    return npos;
  }

  // ------------------------------------------------------------------------
  // Environment variables

  struct Variable {
    std::string name;
    std::optional<std::string_view> alternative; // the text in ${name-text}
    bool replacesEmpty = false;                  // written ${name:-text}
    size_t length = 0;                           // of the whole reference

    const char* Value() const
    {
      const char* value = std::getenv(name.c_str());
      return value != nullptr && *value == '\0' && replacesEmpty ? nullptr : value;
    }
  };

  // Reads the reference at the start of text, if it is one.
  std::optional<Variable> ReadVariable(std::string_view text, bool escapes = !onWindows)
  {
    const bool braces = text.substr(1, 1) == "{";
    const size_t start = braces ? 2 : 1;
    size_t end = start;
    while (end < text.size() && (std::isalnum(static_cast<unsigned char>(text[end])) || text[end] == '_'))
      ++end;
    if (end == start || std::isdigit(static_cast<unsigned char>(text[start]))) return std::nullopt;

    Variable variable;
    variable.name = text.substr(start, end - start);
    variable.length = end;
    if (!braces) return variable;

    variable.replacesEmpty = text.substr(end, 2) == ":-";
    if (variable.replacesEmpty || text.substr(end, 1) == "-") {
      const size_t first = end + (variable.replacesEmpty ? 2 : 1);
      end = FindClosingBrace(text, first, escapes);
      if (end == npos) return std::nullopt;
      variable.alternative = text.substr(first, end - first);
    }
    if (text.substr(end, 1) != "}") return std::nullopt;
    variable.length = end + 1;
    return variable;
  }

  // ------------------------------------------------------------------------
  // From the name given by the user to quoted text

  std::string Translate(std::string_view name, const Syntax& syntax)
  {
    std::string out;
    while (!name.empty()) {
      const char c = name.front();
      size_t length = 1;
      const auto variable = c == '$' && syntax.environment ? ReadVariable(name, syntax.escapes) : std::nullopt;
      if (c == '\\' && syntax.escapes && name.size() > 1) {
        length = 2;
        if (IsSeparator(name[1])) out += '/';
        else (out += c) += name[1];
      } else if (c == '\\') {
        out += onWindows ? "/" : "\\\\";
      } else if (variable) {
        length = variable->length;
        // Wildcards and braces in the value of a variable are active, as in IDL; a '\' is not an escape.
        if (const char* value = variable->Value())
          out += Translate(value, {false, false, false});
        else if (variable->alternative)
          out += Translate(*variable->alternative, {false, true, syntax.escapes});
      } else if (syntax.environment && name.substr(0, 2) == "${") {
        throw GDLException("Invalid variable in a file name, use ${NAME} or ${NAME:-text}: " + std::string(name));
      } else {
        out += c;
      }
      name.remove_prefix(length);
    }

    // The variables come first, as in IDL: "~$USER" is a home directory, and so is a value "~/a".
    if (syntax.tilde && out.substr(0, 1) == "~") {
      const size_t end = std::min(out.find('/'), out.size());
      const std::string user = Unquote(std::string_view(out).substr(1, end - 1));
      if (auto home = HomeDirectory(user)) {
        while (end < out.size() && !home->empty() && IsSeparator(home->back())) home->pop_back();
        std::string directory;
        AppendQuoted(directory, *home);
        out.replace(0, end, directory);
      } else if (syntax.knownUser && !user.empty()) {
        throw GDLException(onWindows ? "~user form of tilde expansion only supported under Unix" : "Unknown user: " + user);
      }
    }
    return out;
  }

  // a{x,y}b -> axb ayb, a{x}b -> axb
  void AppendAlternatives(std::vector<std::string>& out, const std::string& text, size_t pos = 0)
  {
    for (; (pos = FindUnquoted(text, "{", pos)) != npos; ++pos) {
      const size_t close = FindClosingBrace(text, pos + 1);
      if (close == npos) break;
      std::vector<size_t> commas;
      for (size_t i = pos + 1; (i = FindUnquoted(text, "{,", i)) < close; ++i) {
        if (text[i] == ',') commas.push_back(i);
        else i = FindClosingBrace(text, i + 1);
      }
      commas.push_back(close);
      size_t start = pos + 1;
      for (const size_t end : commas) {
        AppendAlternatives(out, text.substr(0, pos) + text.substr(start, end - start) + text.substr(close + 1), pos);
        start = end + 1;
      }
      return;
    }
    out.push_back(text);
  }

  // ------------------------------------------------------------------------
  // Matching

  char Fold(char c, bool foldCase)
  {
    return foldCase ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : c;
  }

  // Compares c with the set at pattern[pos] == '[', and moves pos behind it.
  // Without a closing bracket the '[' is an ordinary character.
  bool MatchSet(std::string_view pattern, size_t& pos, char c, bool foldCase)
  {
    size_t i = pos + 1;
    const bool negated = i < pattern.size() && (pattern[i] == '!' || pattern[i] == '^');
    if (negated) ++i;

    auto next = [&] {
      if (pattern[i] == '\\' && i + 1 < pattern.size()) ++i;
      return Fold(pattern[i++], foldCase);
    };
    const auto code = [](char x) { return static_cast<unsigned char>(x); };
    c = Fold(c, foldCase);
    bool found = false;
    for (bool first = true; i < pattern.size(); first = false) {
      if (pattern[i] == ']' && !first) {
        pos = i + 1;
        return found != negated;
      }
      const char low = next();
      char high = low;
      if (i + 1 < pattern.size() && pattern[i] == '-' && pattern[i + 1] != ']') {
        ++i;
        high = next();
      }
      if (code(low) <= code(c) && code(c) <= code(high)) found = true;
    }
    ++pos;
    return c == '[';
  }

  bool MatchText(std::string_view pattern, std::string_view name, bool foldCase)
  {
    size_t p = 0, n = 0;
    size_t afterStar = npos, retry = 0; // where to continue if the text after the last '*' differs
    while (n < name.size()) {
      if (p < pattern.size() && pattern[p] == '*') {
        afterStar = ++p;
        retry = n;
        continue;
      }
      bool same = false;
      if (p < pattern.size()) {
        if (pattern[p] == '?') {
          ++p;
          same = true;
        } else if (pattern[p] == '[') {
          same = MatchSet(pattern, p, name[n], foldCase);
        } else {
          if (pattern[p] == '\\' && p + 1 < pattern.size()) ++p;
          same = Fold(pattern[p++], foldCase) == Fold(name[n], foldCase);
        }
      }
      if (same) {
        ++n;
      } else {
        if (afterStar == npos) return false;
        p = afterStar;
        n = ++retry;
      }
    }
    return pattern.find_first_not_of('*', p) == npos;
  }

  bool MatchComponent(std::string_view pattern, std::string_view name, const Matching& how)
  {
    const bool isDotDirectory = name == "." || name == "..";
    if (isDotDirectory && !how.dotDirectories) return false;
    if (name.substr(0, 1) == "." && pattern.substr(0, 1) != "." && pattern.substr(0, 2) != "\\.")
      if (!how.allInitialDots && (!how.initialDot || isDotDirectory)) return false;
    return MatchText(pattern, name, how.foldCase);
  }

  bool HasLetters(std::string_view text)
  {
    return std::any_of(text.begin(), text.end(), [](unsigned char c) { return std::isalpha(c); });
  }

  // Inside this file the parts of a name are separated by '/'.
  void UseBackslash(std::string& name) { std::replace(name.begin(), name.end(), '/', '\\'); }

  void ReportError(const Matching& how, const std::string& directory, const std::error_code& error)
  {
    if (how.reportErrors && error && error != std::errc::no_such_file_or_directory && error != std::errc::not_a_directory)
      throw GDLException("Unable to read directory: " + directory + ", " + error.message());
  }

  // Finds the files below base that match the rest of a pattern, one directory level per call.
  void FindFiles(std::vector<std::string>& files, std::string base, std::string_view rest, const Matching& how)
  {
    const size_t start = std::min(rest.find_first_not_of('/'), rest.size());
    base += rest.substr(0, start);
    rest.remove_prefix(start);
    if (rest.empty()) { // the pattern ends with '/'
      if (IsDirectory(base)) files.push_back(base);
      return;
    }
    const std::string_view component = rest.substr(0, rest.find('/'));
    rest.remove_prefix(component.size());

    const auto add = [&](const std::string& name) {
      if (!rest.empty()) FindFiles(files, name, rest, how);
      else if (Exists(name)) files.push_back(name);
    };

    if (FindUnquoted(component, wildcards) == npos) {
      const std::string name = base + Unquote(component);
#ifdef _WIN32
      // An exact Windows lookup can succeed with the wrong case. Check the directory
      // entry for each component, including the literal parent of a wildcard.
      if (!how.foldCase && component != "." && component != "..") {
        const fs::path path = ToPath(name);
        if (const auto stored = StoredName(path); stored && path.filename().native() != *stored) return;
      }
#endif
      // With /FOLD_CASE on Unix, list all spellings, including on case-sensitive Mac volumes.
      if (!how.foldCase || !HasLetters(component) || (onWindows && Exists(name))) return add(name);
    }

    if (how.dotDirectories)
      for (const char* name : {".", ".."})
        if (MatchComponent(component, name, how)) add(base + name);

    std::error_code error;
    fs::directory_iterator entry(ToPath(base.empty() ? "." : base), error);
    for (const fs::directory_iterator end; !error && entry != end; entry.increment(error)) {
      const auto converted = EntryName(*entry);
      if (!converted) {
        ReportError(how, base.empty() ? "." : base, std::make_error_code(std::errc::illegal_byte_sequence));
        continue;
      }
      const std::string& name = *converted;
      if (!MatchComponent(component, name, how)) continue;
      std::error_code ignored;
      if (rest.empty()) files.push_back(base + name);
      else if (entry->is_directory(ignored)) FindFiles(files, base + name, rest, how);
    }
    ReportError(how, base, error);
  }

  // The part of a name in front of its directories: "C:" or "\\host" on Windows. The library of
  // MinGW does not recognize the latter, and drops a '\' when it takes such a name apart.
  size_t RootLength(std::string_view name)
  {
    if (!onWindows) return 0;
    if (name.size() > 1 && name[1] == ':') return 2;
    if (name.size() > 2 && IsSeparator(name[0]) && IsSeparator(name[1]) && !IsSeparator(name[2]))
      return std::min(name.find_first_of(separators, 2), name.size());
    return 0;
  }

  // IDL cleans a name as text before looking up a file. It removes "/." and "/component/..", also if
  // the component is a pattern, a part of {x,y}, a link or missing. The first component of a relative name has no
  // slash in front of it, so d/../a stays d/../a, but ./d/../a becomes ./a.
  void CleanSteps(std::string& name, bool keepParentLeaf)
  {
    std::string_view path(name);
    size_t first = path.find('/');
    if (first == npos) return;
    const bool rooted = first == 0 || (onWindows && first == 2 && path[1] == ':');
    const bool hasHost = onWindows && path.substr(0, 2) == "//";
    if (hasHost) {
      // Leave both the server and the share in a UNC root.
      const size_t server = path.find('/', 2);
      if (server == npos) return;
      first = path.find('/', server + 1);
      if (first == npos) return;
    }

    std::string result(path.substr(0, first + 1));
    path.remove_prefix(first + 1);
    std::vector<std::string_view> parts;
    bool parent = false;
    while (!path.empty()) {
      const auto part = path.substr(0, path.find('/'));
      path.remove_prefix(std::min(path.size(), part.size() + 1));
      if (part.empty() || part == ".") continue;
      parent = part == "..";
      if (parent && !parts.empty() && parts.back() != "..") parts.pop_back();
      else if (!parent || !parts.empty() || !rooted) parts.push_back(part);
    }
    // CheckRemovable needs the original final "..", even in "dir/sub/../.".
    if (keepParentLeaf && parent) return;

    for (const auto part : parts) (result += part) += '/';
    const bool isRoot = parts.empty() && (rooted || hasHost);
    if (name.back() != '/' && !isRoot) result.pop_back();
    name.swap(result);
  }

} // namespace

Pattern::Pattern(std::string_view name, const Syntax& syntax)
{
  std::string text = Translate(name, syntax);
  if (!syntax.keepEnds) text = TrimSeparators(text);
  usesBackslash = lib::PathSeparator() == "\\" && name.find('/') == npos;
  // Qualification supplies the slash before the first component, so even
  // "missing/../a" finds "a". Keep the working directory out of the pattern.
  if (syntax.fullyQualify && !text.empty() && text.front() != '/' && RootLength(text) == 0)
    text.insert(0, "./");
  // Before the braces: "./{x,y}/../a" is "./a", and "./{a,x/../a}" is "./a}".
  CleanSteps(text, syntax.keepParentLeaf);
  if (!syntax.keepEnds && text.size() > 2 && text.compare(0, 2, "./") == 0) text.erase(0, 2);
  AppendAlternatives(alternatives, text);
  literal = Unquote(alternatives.front());
  if (usesBackslash) UseBackslash(literal);
  hasWildcards = alternatives.size() > 1 || FindUnquoted(alternatives.front(), wildcards) != npos;
}

std::vector<std::string> Pattern::Files(const Matching& how) const
{
  std::vector<std::string> files;
  for (const std::string& pattern : alternatives) {
    const size_t root = RootLength(pattern);
    FindFiles(files, pattern.substr(0, root), std::string_view(pattern).substr(root), how);
  }
  if (usesBackslash) std::for_each(files.begin(), files.end(), UseBackslash);
  if (how.sort) std::sort(files.begin(), files.end());
  return files;
}

std::vector<std::string> Pattern::FilesBelow(const std::string& directory, const Matching& how) const
{
  const bool isPath = std::any_of(alternatives.begin(), alternatives.end(),
                                  [](const std::string& pattern) { return pattern.find('/') != npos; });
  std::vector<std::string> files, pending{directory};
  while (!pending.empty()) {
    const std::string base = pending.back().empty() ? "" : Join(pending.back(), "");
    pending.pop_back();
    if (isPath)
      for (const std::string& pattern : alternatives) FindFiles(files, base, pattern, how);
    std::error_code error;
    fs::directory_iterator entry(ToPath(base.empty() ? "." : base), error);
    for (const fs::directory_iterator end; !error && entry != end; entry.increment(error)) {
      const auto converted = EntryName(*entry);
      if (!converted) {
        ReportError(how, base.empty() ? "." : base, std::make_error_code(std::errc::illegal_byte_sequence));
        continue;
      }
      const std::string& name = *converted;
      if (!isPath && MatchesName(name, how)) files.push_back(base + name);
      std::error_code ignored;
      if (MatchComponent("*", name, how) && entry->is_directory(ignored) && !IsLink(entry->path()))
        pending.push_back(base + name);
    }
    ReportError(how, base, error);
  }
  if (lib::PathSeparator() == "\\") std::for_each(files.begin(), files.end(), UseBackslash);
  if (how.sort) std::sort(files.begin(), files.end());
  return files;
}

bool Pattern::MatchesName(std::string_view name, const Matching& how) const
{
  return std::any_of(alternatives.begin(), alternatives.end(),
                     [&](const std::string& pattern) { return MatchComponent(pattern, name, how); });
}

// A file change must not silently skip an entry, even when only the first match is used.
static Matching ForAccess(Access access)
{
  Matching how;
  how.reportErrors = onWindows && access == Access::write;
  return how;
}

std::string Pattern::First(const Matching& how) const
{
  if (HasWildcards())
    if (const auto files = Files(how); !files.empty()) return files.front();
  return Literal();
}

// On Windows "~user" is an ordinary name, except in FILE_SEARCH.
std::string Expand(std::string_view name, Access access)
{
  // The original spelling selects expansion, even if $VAR is just "plain".
  Syntax syntax;
  syntax.knownUser = !onWindows && (access != Access::test || name.find_first_of("$*?[{") != npos);
  return Pattern(name, syntax).First(ForAccess(access));
}

std::vector<std::string> ExpandAll(std::string_view name, bool quote, bool keepParentLeaf)
{
  Syntax syntax;
  syntax.knownUser = !onWindows;
  syntax.escapes = quote && !onWindows;
  syntax.keepParentLeaf = keepParentLeaf;
  const Pattern pattern(name, syntax);
  if (pattern.HasWildcards()) return pattern.Files(ForAccess(Access::write));
  return {pattern.Literal()};
}

std::vector<std::string> SplitList(std::string_view list)
{
  std::vector<std::string> names;
  const char separator = lib::SearchPathSeparator().front();
  for (size_t pos = 0; pos < list.size(); ++pos) {
    if (list[pos] == '$') {
      if (const auto variable = ReadVariable(list.substr(pos))) pos += variable->length - 1;
    } else if (list[pos] == separator) {
      names.emplace_back(list.substr(0, pos));
      list.remove_prefix(pos + 1);
      pos = npos; // continue at 0
    }
  }
  names.emplace_back(list);
  return names;
}

std::optional<std::string> HomeDirectory(const std::string& user)
{
  if (user.empty())
    if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') return home;
#ifdef _WIN32
  if (!user.empty()) return std::nullopt;
  if (const char* home = std::getenv("USERPROFILE"); home != nullptr && *home != '\0') return home;
  if (const char* home = std::getenv("HOMEPATH"); home != nullptr && *home != '\0') {
    const char* drive = std::getenv("HOMEDRIVE");
    return (drive != nullptr ? drive : "") + std::string(home);
  }
#else
  const passwd* entry = user.empty() ? getpwuid(getuid()) : getpwnam(user.c_str());
  if (entry != nullptr && entry->pw_dir != nullptr) return entry->pw_dir;
#endif
  return std::nullopt;
}

std::string ExpandHome(std::string_view name)
{
  if (name.substr(0, 1) != "~") return std::string(name);
  const size_t end = std::min(name.find_first_of(separators), name.size());
  const auto home = HomeDirectory(std::string(name.substr(1, end - 1)));
  if (!home) return std::string(name);
  return end + 1 < name.size() ? Join(*home, name.substr(end + 1)) : *home;
}

std::optional<fs::path> HistoryFile()
{
  const auto home = HomeDirectory();
  if (!home) return std::nullopt;
  return ToPath(*home) / ".gdl" / "history";
}

std::string Basename(std::string_view name)
{
  if (name.empty()) return "";
  const size_t root = RootLength(name);
  name.remove_prefix(root);
  const size_t last = name.find_last_not_of(separators);
  if (last == npos) return name.empty() ? "" : lib::PathSeparator();
  name = name.substr(0, last + 1);
  return std::string(name.substr(name.find_last_of(separators) + 1)); // npos + 1 is 0
}

std::string Dirname(std::string_view name)
{
  const size_t length = RootLength(name);
  const std::string root(name.substr(0, length));
  name.remove_prefix(length);
  if (const size_t last = name.find_last_not_of(separators); last != npos) name = name.substr(0, last + 1);
  const size_t separator = name.find_last_of(separators);
  if (separator == npos) return root.empty() ? "." : root;
  const size_t last = name.find_last_not_of(separators, separator);
  return root + (last == npos ? lib::PathSeparator() : std::string(name.substr(0, last + 1)));
}

std::string Join(std::string_view directory, std::string_view name)
{
  std::string joined(directory);
  if (!joined.empty() && !IsSeparator(joined.back())) joined += lib::PathSeparator();
  return joined += name;
}

std::string TrimSeparators(std::string_view name)
{
  const size_t root = RootLength(name) + 1; // with the first separator behind it
  while (name.size() > root && IsSeparator(name.back())) name.remove_suffix(1);
  return std::string(name);
}

std::string CleanDirectory(std::string name)
{
  if (onWindows) std::replace(name.begin(), name.end(), '\\', '/');
  CleanSteps(name, false);
  return Clean(name);
}

std::string Clean(std::string_view name)
{
  const size_t root = RootLength(name);
  fs::path result;
  for (const fs::path& part : ToPath(name.substr(root)))
    if (part != "." && !part.empty()) result /= part;
  const std::string cleaned = ToString(ToPath(name.substr(0, root))) + ToString(result);
  return cleaned.empty() && !name.empty() ? "." : cleaned;
}

std::string Absolute(std::string_view name)
{
  fs::path path = ToPath(name);
  const bool hasHost = RootLength(name) > 0 && IsSeparator(name[0]); // absolute too, but not for MinGW
  if (!path.is_absolute() && !hasHost) path = ToPath(CurrentDirectory()) / path;
  const std::string complete = ToString(path);
  const size_t root = RootLength(complete);
  std::string result = complete.substr(0, root);
  if (IsSeparator(complete[root])) result += lib::PathSeparator();
  for (const fs::path& part : ToPath(complete.substr(root)).relative_path()) {
    if (part == "..") {
      result = Dirname(result);
    } else if (part != "." && !part.empty()) {
      result = Join(result, ToString(part));
    }
  }
  return result;
}

#ifdef _WIN32
std::optional<std::wstring> StoredName(const fs::path& path)
{
  if (path.filename().native().find_first_of(L"*?") != std::wstring::npos) return std::nullopt;
  WIN32_FIND_DATAW entry;
  const HANDLE handle = FindFirstFileW(path.c_str(), &entry);
  if (handle == INVALID_HANDLE_VALUE) return std::nullopt;
  FindClose(handle);
  return entry.cFileName;
}

// The C library functions use the ANSI code page for file names. Use the same one here,
// so that a name means the same file for both.
fs::path ToPath(std::string_view name)
{
  if (name.empty()) return {};
  const int length = MultiByteToWideChar(CP_ACP, 0, name.data(), static_cast<int>(name.size()), nullptr, 0);
  std::wstring wide(length, L'\0');
  MultiByteToWideChar(CP_ACP, 0, name.data(), static_cast<int>(name.size()), wide.data(), length);
  return wide;
}

std::string ToString(const fs::path& path)
{
  std::wstring wide = path.native();
  std::replace(wide.begin(), wide.end(), lib::posixpaths ? L'\\' : L'/', lib::posixpaths ? L'/' : L'\\');
  if (wide.empty()) return "";
  const int length = WideCharToMultiByte(CP_ACP, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
  std::string name(length, '\0');
  WideCharToMultiByte(CP_ACP, 0, wide.data(), static_cast<int>(wide.size()), name.data(), length, nullptr, nullptr);
  return name;
}
#else
fs::path ToPath(std::string_view name) { return name; }
std::string ToString(const fs::path& path) { return path.native(); }
#endif

std::optional<std::string> EntryName(const fs::directory_entry& entry)
{
  const fs::path leaf = entry.path().filename();
  std::string name = ToString(leaf);
#ifdef _WIN32
  // Best-fit conversions can silently turn one NTFS name into another.
  if (ToPath(name).native() != leaf.native()) return std::nullopt;
#endif
  return name;
}

std::string CurrentDirectory()
{
  std::error_code error;
  const fs::path path = fs::current_path(error);
  if (error) throw GDLException("Unable to get the current directory: " + error.message());
  return ToString(path);
}

bool Exists(const std::string& name)
{
  std::error_code ignored;
  return fs::exists(fs::symlink_status(ToPath(name), ignored));
}

bool IsDirectory(const std::string& name)
{
  std::error_code ignored;
  return fs::is_directory(ToPath(name), ignored);
}

bool IsLink(const fs::path& path)
{
#ifdef _WIN32
  // The library of MinGW does not recognize links.
  WIN32_FIND_DATAW data;
  const HANDLE search = FindFirstFileW(path.c_str(), &data);
  if (search == INVALID_HANDLE_VALUE) return false;
  FindClose(search);
  return (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
         (data.dwReserved0 == IO_REPARSE_TAG_SYMLINK || data.dwReserved0 == IO_REPARSE_TAG_MOUNT_POINT);
#else
  std::error_code ignored;
  return fs::is_symlink(path, ignored);
#endif
}

} // namespace gdlpath
