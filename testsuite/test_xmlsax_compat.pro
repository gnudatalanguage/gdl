; Based on IDL observations. Skip GDL-specific checks when running on IDL.
; SAX callbacks are compared as an ordered stream. Characters can be split
; at arbitrary byte-buffer boundaries, so compare their combined text.
pro sax_compat_probe::StartDocument
  common sax_compat_result, events, text, errors, input
  events = ''
  text = ''
  self->GetProperty, filename=f, parser_uri=u, parser_publicid=p
  self->GetProperty, parser_location=loc
  if ~array_equal(loc, [1L,1L]) or (size(loc,/type) ne 3) then errors_add, errors, 'initial location'
  if (f ne '') or (u ne 'IDL STRING') or (p ne '') then errors_add, errors, 'string input identifiers'
  ; The parser must own its input across callbacks, even before the first read.
  input = ''
end

pro sax_compat_probe::StartElement, uri, local, qname, names, values
  common sax_compat_result, events, text, errors, input
  self->GetProperty, parser_location=loc
  if qname eq 'x' then if ~array_equal(loc,[2L,4L]) then errors_add, errors, 'start tag location'
  if qname eq 'multiline' then if ~array_equal(loc,[2L,10L]) then errors_add, errors, 'multiline location'
  if qname eq 'halt' then self->StopParsing
  events += '<' + uri + '|' + local + '|' + qname
  if n_elements(names) ne n_elements(values) then errors_add, errors, 'attribute array sizes'
  for i=0L,n_elements(names)-1 do events += ' ' + names[i] + '=' + values[i]
  events += '>'
end

pro sax_compat_probe::EndElement, uri, local, qname
  common sax_compat_result, events, text, errors, input
  events += '</' + uri + '|' + local + '|' + qname + '>'
end

pro sax_compat_probe::Characters, value
  common sax_compat_result, events, text, errors, input
  text += value
end

pro sax_compat_probe::ProcessingInstruction, target, data
  common sax_compat_result, events, text, errors, input
  events += 'PI(' + target + ',' + data + ')'
end

pro sax_compat_probe::StartDTD, name, pub, sys
  common sax_compat_result, events, text, errors, input
  events += 'DTD(' + name + ',' + pub + ',' + sys + ')'
end

pro sax_compat_probe::EndDTD
  common sax_compat_result, events, text, errors, input
  events += 'END'
end

pro sax_compat_probe::ElementDecl, name, model
  common sax_compat_result, events, text, errors, input
  events += name + '=' + model + ';'
end

pro sax_compat_probe::AttributeDecl, elem, name, kind, mode, value
  common sax_compat_result, events, text, errors, input
  events += name + '=' + mode + ':' + value + ';'
end

pro sax_compat_probe::InternalEntityDecl, name, value
  common sax_compat_result, events, text, errors, input
  events += 'INT(' + name + ',' + value + ')'
end

pro sax_compat_probe::ExternalEntityDecl, name, pub, sys
  common sax_compat_result, events, text, errors, input
  events += 'EXT(' + name + ',' + pub + ',' + sys + ')'
end

pro sax_compat_probe::UnparsedEntityDecl, name, pub, sys, notation
  common sax_compat_result, events, text, errors, input
  events += 'RAW(' + name + ',' + pub + ',' + sys + ',' + notation + ')'
end

pro sax_compat_probe::StartEntity, name
  common sax_compat_result, events, text, errors, input
  events += 'BEGIN(' + name + ')'
end

pro sax_compat_probe::EndEntity, name
  common sax_compat_result, events, text, errors, input
  events += 'END(' + name + ')'
end

pro sax_compat_probe::SkippedEntity, name
  common sax_compat_result, events, text, errors, input
  events += 'SKIP(' + name + ')'
end

pro sax_compat_probe::FatalError, sys, line, col, msg
  common sax_compat_result, events, text, errors, input
  events += 'ERROR'
  self->GetProperty, parser_location=loc
  if (size(line, /type) ne 3) or (size(col, /type) ne 3) then $
    errors_add, errors, 'FatalError needs LONG coordinates'
  if (sys ne 'IDL STRING') or (msg ne "expected end of tag 'x'") then $
    errors_add, errors, 'FatalError identifiers'
  if (line ne 2) or (col ne 40006L) or ~array_equal(loc, [line,col]) then $
    errors_add, errors, 'truncated parser location'
end

pro sax_compat_probe__define
  s = {sax_compat_probe, inherits IDLffXMLSAX}
end

pro sax_compat_array, parser, errors
  doc = ['<r>', '</r>']
  catch, err
  if err ne 0 then begin
    catch, /cancel
    if strpos(!error_state.msg, 'Expression must be a scalar in this context: DOC.') lt 0 then $
      errors_add, errors, 'wrong array error ' + !error_state.msg
    return
  endif
  parser->ParseFile, doc, /xml_string
  errors_add, errors, 'multi-element XML_STRING was accepted'
end

pro sax_compat_invalid_url, parser, url, as_string, expected, errors
  catch, err
  if err ne 0 then begin
    catch, /cancel
    if strpos(!error_state.msg, expected) lt 0 then errors_add, errors, !error_state.msg
    return
  endif
  parser->ParseFile, url, /url, xml_string=as_string
  errors_add, errors, 'invalid URL input accepted'
end

; The start tag location must not depend on the encoding, nor on how many times
; it is requested, with or without namespace attributes.
pro sax_location_probe::StartElement, uri, local, qname, names, values
  common sax_compat_result, events, text, errors, input
  expected = qname eq 'r' ? [2L,16L] : [3L,11L]
  for i=0,1 do begin
    self->GetProperty, parser_location=loc
    if ~array_equal(loc, expected) then errors_add, errors, $
      'location ' + strjoin(strtrim(loc,2), ',') + ' in ' + events
  endfor
end

pro sax_location_probe__define
  s = {sax_location_probe, inherits IDLffXMLSAX}
end

pro sax_compat_locations
  common sax_compat_result, events, text, errors, input
  lf = string(10B)
  foreach encoding, ['UTF-8', 'US-ASCII', 'ISO-8859-1'] do for prefixes=0,1 do begin
    parser = obj_new('sax_location_probe', namespace_prefixes=prefixes)
    events = encoding
    parser->ParseFile, '<?xml version="1.0" encoding="' + encoding + '"?>' + lf + $
      '<r xmlns:p="u">' + lf + '<s k="1"/></r>', /xml_string
    obj_destroy, parser
  endfor
end

; Unlike sax_compat_probe, record each Characters call.
pro sax_text_probe::StartDocument
  common sax_compat_result, events, text, errors, input
  events = ''
end
pro sax_text_probe::StartElement, uri, local, qname, names, values
  common sax_compat_result, events, text, errors, input
  if qname eq 'stop' then begin
    events += 'STOP'
    self->StopParsing
  endif
end
pro sax_text_probe::StartEntity, name
  common sax_compat_result, events, text, errors, input
  events += 'S(' + name + ')'
end
pro sax_text_probe::EndEntity, name
  common sax_compat_result, events, text, errors, input
  events += 'E(' + name + ')'
end
pro sax_text_probe::Error, sys, line, col, msg
  common sax_compat_result, events, text, errors, input
  if (size(line,/type) ne 3) or (size(col,/type) ne 3) then errors_add, errors, 'Error coordinates'
  events += 'ERR(' + msg + ')'
end
pro sax_text_probe::Characters, value
  common sax_compat_result, events, text, errors, input
  events += 'C(' + value + ')'
end
pro sax_text_probe::IgnorableWhitespace, value
  common sax_compat_result, events, text, errors, input
  events += 'W(' + value + ')'
end
pro sax_text_probe::EndDocument
  common sax_compat_result, events, text, errors, input
  events += 'END'
end
pro sax_text_probe::FatalError, sys, line, col, msg
  common sax_compat_result, events, text, errors, input
  events += 'ERROR'
end
pro sax_text_probe__define
  s = {sax_text_probe, inherits IDLffXMLSAX}
end

pro sax_compat_file, parser, doc
  filename = filepath('sax_' + strtrim(string(systime(/seconds), format='(F20.6)'),2) + '.xml', /tmp)
  if file_test(filename) then message, 'Temporary path already exists'
  openw, lun, filename, /get_lun
  writeu, lun, doc
  free_lun, lun
  parser->ParseFile, filename
  file_delete, filename
end

pro sax_compat_text, is_gdl
  common sax_compat_result, events, text, errors, input
  parser = obj_new('sax_text_probe')
  lines = 'A' + string(10B) + 'B' + string(10B) + 'C'
  parser->ParseFile, '<r>' + lines + '</r>', /xml_string
  if events ne 'C(' + lines + ')END' then errors_add, errors, 'lines reported apart ' + events
  parser->ParseFile, '<r>A &amp; B' + string(10B) + 'C</r>', /xml_string
  if events ne 'C(A )C(& B' + string(10B) + 'C)END' then errors_add, errors, 'reference split ' + events
  ; IDL 9 stops a file immediately, but continues parsing an XML string.
  doc = '<stop><e/>text</stop>'
  sax_compat_file, parser, doc
  if events ne 'STOP' then errors_add, errors, 'stop in file ' + events
  parser->ParseFile, doc, /xml_string
  if events ne 'STOPC(text)END' then errors_add, errors, 'stop in XML string ' + events
  parser->ParseFile, '<stop><e/>text</other>', /xml_string
  if events ne 'STOPC(text)ERROR' then errors_add, errors, 'error after string stop ' + events
  parser->ParseFile, '<r>text</other>', /xml_string
  if events ne 'C(text)ERROR' then errors_add, errors, 'text before an error ' + events
  spaces = '<!DOCTYPE r [<!ELEMENT r (a)><!ELEMENT a (#PCDATA)>]><r> <a> </a> </r>'
  parser->ParseFile, spaces, /xml_string
  if events ne 'W( )C( )W( )END' then errors_add, errors, 'ignorable white space ' + events
  empty = '<!DOCTYPE r [<!ENTITY n "">]><r>a&n;b</r>'
  missing = "ERR(no declaration found for element 'r')"
  parser->ParseFile, empty, /xml_string
  if events ne missing + 'C(a)S(n)E(n)C(b)END' then errors_add, errors, 'empty entity ' + events
  parser->ParseFile, '<!DOCTYPE r [<!ENTITY i "in"><!ENTITY o "x&i;y">]><r>&o;</r>', /xml_string
  if events ne missing + 'S(o)C(x)S(i)C(in)E(i)C(y)E(o)END' then $
    errors_add, errors, 'nested entities ' + events
  parser->SetProperty, schema_checking=2, validation_mode=2
  parser->GetProperty, schema_checking=sc, validation_mode=vm, namespace_prefixes=ns
  if (sc ne 2) or (vm ne 2) or (ns ne 0) then errors_add, errors, 'changed properties'
  if is_gdl then begin
    parser->SetProperty, /namespace_prefixes
    parser->GetProperty, schema_checking=sc, validation_mode=vm, namespace_prefixes=ns
    if (sc ne 2) or (vm ne 2) or (ns ne 1) then errors_add, errors, 'prefix changed levels'
    parser->ParseFile, '<r><a/></r>', /xml_string
    if events ne missing + "ERR(no declaration found for element 'a')END" then $
      errors_add, errors, 'required declarations ' + events
    parser->ParseFile, '<!DOCTYPE r SYSTEM "unused.dtd"><r/>', /xml_string
    if events ne 'END' then errors_add, errors, 'unread declarations ' + events
    parser->ParseFile, '<!DOCTYPE r [<!ELEMENT r (a)><!ELEMENT a EMPTY>]><r><![CDATA[ ]]><a/></r>', /xml_string
    if events ne 'C( )END' then errors_add, errors, 'literal whitespace ' + events
    ; Without validation, all text is reported as Characters.
    parser->SetProperty, validation_mode=0
    parser->ParseFile, spaces, /xml_string
    if events ne 'C( )C( )C( )END' then errors_add, errors, 'white space without validation ' + events
    parser->ParseFile, empty, /xml_string
    if events ne 'C(a)S(n)E(n)C(b)END' then errors_add, errors, 'disabled validation ' + events
    parser->ParseFile, '<!DOCTYPE r [<!ENTITY i "in">]><r>&i;</other>', /xml_string
    if events ne 'S(i)C(in)E(i)ERROR' then errors_add, errors, 'error after entity ' + events
    ; Exercise adjacent references, an empty expansion across the 64 KiB
    ; input boundary, and literal text that looks like a reference.
    head = '<!DOCTYPE r [<!ENTITY n ""><!ENTITY i "z"><!ENTITY o "&i;&i;">]><r>'
    pad = string(replicate(120B, 65535L - strlen(head)))
    parser->ParseFile, head + pad + '&n;&n;&o;<![CDATA[&n;]]></r>', /xml_string
    if events ne 'C(' + pad + ')S(n)E(n)S(n)E(n)S(o)S(i)C(z)E(i)S(i)C(z)E(i)E(o)C(&n;)END' then $
      errors_add, errors, 'entities across an input boundary'
    ; UTF-16LE file with a byte order mark.
    doc = head + 'x&i;&n;y</r>'
    units = bytarr(2, 1 + strlen(doc))
    units[*,0] = [255B,254B]
    units[0,1:*] = byte(doc)
    sax_compat_file, parser, units
    if events ne 'C(x)S(i)C(z)E(i)S(n)E(n)C(y)END' then errors_add, errors, 'UTF-16 entities ' + events
  endif
  obj_destroy, parser
end

; IDL 9 treats forwarded undefined values and !NULL as omitted properties.
function sax_option_wrapper::Init, validation_mode=vm, schema_checking=sc, namespace_prefixes=ns
  return, self->IDLffXMLSAX::Init(validation_mode=vm, schema_checking=sc, namespace_prefixes=ns)
end

pro sax_option_wrapper__define
  s = {sax_option_wrapper, inherits IDLffXMLSAX}
end

pro sax_compat_options, label, initial, updated, mode=mode, schema=schema, prefixes=prefixes
  common sax_compat_result, events, text, errors, input
  foreach classname, ['sax_compat_probe', 'sax_option_wrapper'] do begin
    parser = obj_new(classname, validation_mode=mode, schema_checking=schema, namespace_prefixes=prefixes)
    parser->GetProperty, validation_mode=vm, schema_checking=sc, namespace_prefixes=ns
    if ~array_equal([vm,sc,ns], initial) then errors_add, errors, classname + ' Init ' + label
    parser->SetProperty, validation_mode=2, schema_checking=2, /namespace_prefixes
    parser->SetProperty, validation_mode=mode, schema_checking=schema, namespace_prefixes=prefixes
    parser->GetProperty, validation_mode=vm, schema_checking=sc, namespace_prefixes=ns
    if ~array_equal([vm,sc,ns], updated) then errors_add, errors, classname + ' SetProperty ' + label
    obj_destroy, parser
  endforeach
end

pro sax_compat_invalid_level, parser, schema, mode
  common sax_compat_result, events, text, errors, input
  catch, err
  if err ne 0 then begin
    catch, /cancel
    parser->GetProperty, schema_checking=sc, validation_mode=vm, namespace_prefixes=ns
    if (sc ne 0) or (vm ne 1) or (ns ne 0) then errors_add, errors, 'partial property update'
    return
  endif
  parser->SetProperty, schema_checking=schema, validation_mode=mode, /namespace_prefixes
  errors_add, errors, 'accepted invalid property'
end

pro sax_compat_gdl_only, parser
  common sax_compat_result, events, text, errors, input
  sax_compat_invalid_level, parser, -1, 2
  sax_compat_invalid_level, parser, 3, 2
  sax_compat_invalid_level, parser, 1, 3
  sax_compat_invalid_level, parser, 2, [0,1]
  sax_compat_invalid_url, parser, 'file:///not-an-http-url', 0, 'HTTP or HTTPS', errors
  sax_compat_invalid_url, parser, 'host/path', 0, 'HTTP or HTTPS', errors
  sax_compat_invalid_url, parser, '<r/>', 1, 'Conflicting keywords', errors
  ; GDL does not load external DTD subsets or entities. IDL does.
  parser->ParseFile, '<!DOCTYPE r PUBLIC "pub" "unused.dtd"><r/>', /xml_string
  if events ne 'DTD(r,pub,unused.dtd)END<|r|r></|r|r>' then errors_add, errors, 'external DTD ' + events
  ; A reference to an external entity must not disappear without notice.
  parser->ParseFile, '<!DOCTYPE r [<!ENTITY e SYSTEM "unread.ent"><!ENTITY i "x&e;y">]>' + $
    '<r xmlns:p="u">a&e;b&i;</r>', /xml_string
  if (events ne 'DTD(r,,)EXT(e,,unread.ent)INT(i,x&e;y)END<|r|r>SKIP(e)BEGIN(i)SKIP(e)END(i)</|r|r>') or $
    (text ne 'abxy') then errors_add, errors, 'external entity ' + events
  ; An undeclared entity may be declared in the external subset.
  parser->ParseFile, '<!DOCTYPE r SYSTEM "unused.dtd"><r>a&e;b</r>', /xml_string
  if events ne 'DTD(r,,unused.dtd)END<|r|r>SKIP(e)</|r|r>' then errors_add, errors, 'undeclared entity ' + events
end

pro test_xmlsax_compat

FORWARD_FUNCTION EXPAT_EXISTS

common sax_compat_result, events, text, errors, input
DEFSYSV, '!GDL', exists=is_gdl
if is_gdl then if ~EXPAT_EXISTS() then EXIT, status=77
;
errors = 0
sax_compat_options, 'undefined', [1,0,0], [2,2,1]
sax_compat_options, '!NULL', [1,0,0], [2,2,1], mode=!null, schema=!null, prefixes=!null
sax_compat_options, 'zero', [0,0,0], [0,0,0], mode=0, schema=0, prefixes=0
  sax_compat_options, 'mixed', [1,1,0], [2,1,1], schema=1, prefixes=!null
  parser = obj_new('sax_compat_probe')
  parser->GetProperty, namespace_prefixes=ns, schema_checking=sc, validation_mode=vm
  if (ns ne 0) or (sc ne 0) or (vm ne 1) or (size(ns,/type) ne 3) or $
    (size(sc,/type) ne 3) or (size(vm,/type) ne 2) then errors_add, errors, 'property defaults'
  doc = '<?app data?><r a="b" xmlns:p="urn:x" p:k="v"><p:e/>' + $
        '<d xmlns="urn:d"><z xmlns=""/></d></r>'
  input = doc
  parser->ParseFile, input, /xml_string
  plain = 'PI(app,data)<|r|r a=b p:k=v><urn:x|e|p:e></urn:x|e|p:e>' + $
          '<urn:d|d|d><|z|z></|z|z></urn:d|d|d></|r|r>'
  if events ne plain then errors_add, errors, 'namespace or PI events ' + events
  with_ns = 'PI(app,data)<|r|r a=b xmlns:p=urn:x p:k=v><urn:x|e|p:e></urn:x|e|p:e>' + $
            '<urn:d|d|d xmlns=urn:d><|z|z xmlns=></|z|z></urn:d|d|d></|r|r>'
  parser->SetProperty, /namespace_prefixes
  parser->ParseFile, doc, /xml_string
  if events ne with_ns then errors_add, errors, 'SetProperty prefix handling ' + events
  obj_destroy, parser
  parser = obj_new('sax_compat_probe', /namespace_prefixes)
  parser->GetProperty, namespace_prefixes=ns
  parser->ParseFile, doc, /xml_string
  if (ns ne 1) or (events ne with_ns) then errors_add, errors, 'Init prefix handling'
  input = '<r a="xmlns:p= &gt;" xmlns:q="urn:q" q:k="v" xmlns:p="urn:p" p:z="2"/>'
  parser->ParseFile, input, /xml_string
  expected = '<|r|r a=xmlns:p= > xmlns:q=urn:q q:k=v xmlns:p=urn:p p:z=2></|r|r>'
  if events ne expected then errors_add, errors, 'quoted attributes and namespace order ' + events
  parser->SetProperty, namespace_prefixes=0
  parser->ParseFile, doc, /xml_string
  if events ne plain then errors_add, errors, 'prefix handling after disabling'

  sax_compat_array, parser, errors
  parser->ParseFile, '<halt><child/></halt>', /xml_string
  if events ne '<|halt|halt><|child|child></|child|child></|halt|halt>' then $
    errors_add, errors, 'child following StopParsing in string'
  input = '<r>A' + string([10B,66B,10B,10B]) + 'C</r>'
  parser->ParseFile, input, /xml_string
  if ~array_equal(byte(text), [65B,10B,66B,10B,10B,67B]) then $
    errors_add, errors, 'string line endings'
  input = '<multiline' + string([13B,10B]) + ' a="' + string([195B,169B]) + 'x"/>'
  parser->ParseFile, input, /xml_string
  sax_compat_locations
  sax_compat_text, is_gdl

  input = '<!DOCTYPE r [<!ELEMENT r (a, (b|c)*)><!ELEMENT a (#PCDATA)>' + $
          '<!ELEMENT b EMPTY><!ELEMENT c ANY><!ATTLIST r x CDATA "def" y CDATA #IMPLIED>' + $
          '<!ENTITY word "ok"><!ENTITY nil ""><!ENTITY unused SYSTEM "unused.ent">' + $
          '<!NOTATION gif SYSTEM "gif"><!ENTITY img SYSTEM "im.gif" NDATA gif>]>' + $
          '<r><a>&word;</a></r>'
  parser->ParseFile, input, /xml_string
  expected = 'DTD(r,,)r=(a,((b|c))*);a=(#PCDATA);b=EMPTY;c=ANY;x=null:def;y=#IMPLIED:;' + $
             'INT(word,ok)INT(nil,)EXT(unused,,unused.ent)RAW(img,,im.gif,gif)END' + $
             '<|r|r x=def><|a|a>BEGIN(word)END(word)</|a|a></|r|r>'
  if (events ne expected) or (text ne 'ok') then errors_add, errors, 'declarations ' + events

  ; Identical replacement text does not identify the entity. CDATA is literal.
  input = '<!DOCTYPE r [<!ENTITY a "T"><!ENTITY b "T">]>' + $
          '<r>&a;&b;<![CDATA[&a;]]>&a;</r>'
  parser->ParseFile, input, /xml_string
  expected = 'DTD(r,,)INT(a,T)INT(b,T)END<|r|r>BEGIN(a)END(a)BEGIN(b)END(b)BEGIN(a)END(a)</|r|r>'
  if (events ne expected) or (text ne 'TT&a;T') then errors_add, errors, 'entity boundaries ' + events

  input = '<r>' + string(10B) + '<x>' + string(replicate(120B, 40000L)) + '</r>'
  parser->ParseFile, input, /xml_string
  if events ne '<|r|r><|x|x>ERROR' then errors_add, errors, 'malformed string'
  input = '<r>' + string(replicate(120B, 65529L)) + '</r>'
  parser->ParseFile, input, /xml_string
  if (strlen(text) ne 65529L) or (events ne '<|r|r></|r|r>') then $
    errors_add, errors, 'exact buffer boundary after failure'
  if is_gdl then sax_compat_gdl_only, parser
  obj_destroy, parser
  banner_for_testsuite, 'TEST_XMLSAX_COMPAT', errors
  if errors gt 0 then exit, status=1
end
