; Exercise native resource ownership and object reuse without depending on
; caller-side CATCH propagation (covered in a separate interpreter follow-up).
; Count open descriptors on systems with /proc/self/fd or /dev/fd.
pro sax_resource_check, condition, description
  common sax_resource_results, errors
  if ~condition then errors_add, errors, description
end

pro sax_resource_probe::properties, active
  self->GetProperty
  self->GetProperty, filename=filename, parser_location=location, $
    parser_publicid=publicid, parser_uri=uri, namespace_prefixes=prefixes, $
    schema_checking=schema, validation_mode=validation
  if active then begin
    sax_resource_check, filename eq self.filename, 'active filename'
    sax_resource_check, n_elements(location) eq 2, 'active location shape'
  endif else begin
    sax_resource_check, filename eq '', 'inactive filename'
    sax_resource_check, array_equal(location, [0, 0]), 'inactive location'
  endelse
  ; Overwriting one result must not delete another keyword's value.
  filename = 'changed'
  prefixes = 42
  sax_resource_check, publicid eq '', 'document has no public identifier'
  if active then begin
    sax_resource_check, uri eq self.filename, 'independent file URI'
  endif else sax_resource_check, uri eq '', 'inactive parser URI'
  sax_resource_check, (schema eq 0) and (validation eq self.validation_mode), 'independent integer results'
  ; The same variable may also be supplied for several output keywords.
  self->GetProperty, filename=shared, parser_publicid=shared, parser_uri=shared
  self->GetProperty, namespace_prefixes=shared, schema_checking=shared, validation_mode=shared
end

pro sax_resource_probe::configure, filename, mode
  self.filename = filename
  self.mode = mode
  self.starts = 0
  self.ends = 0
  self.elements = 0
  self.errors = 0
  self.attributes = 0
end

function sax_resource_probe::counts
  return, [self.elements, self.attributes, self.ends, self.errors]
end

pro sax_resource_probe::StartDocument
  self.starts++
  self->properties, 1
  if self.mode eq 4 then self->StopParsing
  if self.mode eq 12 then begin
    common sax_resource_copies, copied, savefile
    ; Simulate an obsolete parser address from an older saved object.
    self._xml_parser = 1LL
    struct_assign, self, copied
    ; Copied native tags must not expose or stop the original session.
    copied->properties, 0
    copied->StopParsing
    copied->IDLffXMLSAX::Cleanup
    copied->IDLffXMLSAX::FatalError
    save, self, filename=savefile
    ; Overwriting our tag must not hide the still-active native session.
    self._xml_parser = 0LL
    self->properties, 1
  endif
end

; Deliberately omit attribute VALUES, while accepting NAMES.
pro sax_resource_probe::StartElement, uri, local, name, names
  self.elements++
  if n_elements(names) gt 0 then self.attributes += n_elements(names)
  self->properties, 1
  case self.mode of
    5: self->StopParsing
    9: obj_destroy, self
    10: begin
      nested = obj_new('sax_resource_probe')
      nested->configure, self.filename, 0
      nested->ParseFile, self.filename
      obj_destroy, nested
      self->properties, 1
    end
    else:
  endcase
end

pro sax_resource_probe::EndDocument
  self.ends++
  self->properties, 1
end

; Omit every optional argument to exercise callbacks with short signatures.
pro sax_resource_probe::Characters
end
pro sax_resource_probe::Comment
end
pro sax_resource_probe::StartPrefixMapping
end
pro sax_resource_probe::EndPrefixMapping
end
pro sax_resource_probe::AttributeDecl
end
pro sax_resource_probe::ElementDecl
end
pro sax_resource_probe::NotationDecl
end
pro sax_resource_probe::StartEntity
end
pro sax_resource_probe::SkippedEntity
end
pro sax_resource_probe::StartDTD
end

pro sax_resource_probe::FatalError
  self.errors++
  self->properties, 1
  ; Return so resource checks do not depend on caller-side CATCH.
end

pro sax_resource_probe__define
  definition = {sax_resource_probe, inherits IDLffXMLSAX, filename:'', $
    mode:0, starts:0L, ends:0L, elements:0L, errors:0L, attributes:0L}
end

function sax_resource_probe::parser_tag
  return, self._xml_parser
end

pro sax_resource_probe::set_parser_tag, value
  self._xml_parser = value
end

pro sax_buffer_probe::Characters, chars
  sax_resource_check, strlen(chars) le 65536L, 'unbounded Characters callback'
  first = (byte(chars))[0]
  sax_resource_check, (first and 192B) ne 128B, 'split UTF-8 character'
  if self.mode eq 13 then self->StopParsing
  self.text += chars
end

pro sax_buffer_probe::StartDocument
  self.text = ''
  self->sax_resource_probe::StartDocument
end

function sax_buffer_probe::text
  return, self.text
end

pro sax_buffer_probe__define
  definition = {sax_buffer_probe, inherits sax_resource_probe, text:''}
end

pro sax_resource_buffers, directory
  filename = filepath('buffer.xml', root_dir=directory)
  parser = obj_new('sax_buffer_probe')
  ; Must match chunkSize in src/sax.cpp to exercise input-buffer boundaries.
  chunk = 65536L
  for test=0,7 do begin
    expected_errors = 0
    expected_attributes = 0
    case test of
      0: length = chunk - 1
      1: length = chunk
      2: length = chunk + 1
      3: length = 2 * chunk
      4: begin
        ; The first byte of this UTF-8 character ends the first input chunk.
        text = string(replicate(120B, chunk - 7)) + string([226B, 130B, 172B]) + 'tail'
        document = '<root>' + text + '</root>'
      end
      5: begin
        ; A token longer than two chunks exercises Expat's buffer growth.
        text = 'body'
        document = '<root key="' + string(replicate(120B, 2 * chunk)) + '">body</root>'
        expected_attributes = 1
      end
      6: begin
        ; Detect an unclosed element on the final empty read at an exact boundary.
        text = string(replicate(120B, chunk - 6))
        document = '<root>' + text
        expected_errors = 1
      end
      7: begin
        ; This time the character crosses the output buffer boundary.
        text = string(replicate(120B, chunk - 1)) + string([226B, 130B, 172B]) + $
               string(replicate(121B, 2 * chunk))
        document = '<root>' + text + '</root>'
      end
    endcase
    if test le 3 then begin
      text = string(replicate(120B, length - 13))
      document = '<root>' + text + '</root>'
    endif
    openw, lun, filename, /get_lun
    writeu, lun, document
    free_lun, lun
    parser->configure, filename, 0
    parser->ParseFile, filename
    parser->properties, 0
    counts = parser->counts()
    sax_resource_check, counts[0] eq 1, 'buffered parse lost root element'
    sax_resource_check, counts[1] eq expected_attributes, 'buffered parse lost attributes'
    sax_resource_check, counts[2] eq (1-expected_errors), 'wrong buffered EndDocument count'
    sax_resource_check, counts[3] eq expected_errors, 'wrong final-buffer status'
    sax_resource_check, parser->text() eq text, 'buffered parse changed character data'
  endfor
  parser->configure, filename, 13
  parser->ParseFile, filename
  counts = parser->counts()
  sax_resource_check, strlen(parser->text()) eq chunk - 1, 'stop while streaming text'
  sax_resource_check, (counts[2] eq 0) and (counts[3] eq 0), 'events after stopping in Characters'
  obj_destroy, parser
end

function sax_resource_restore, filename
  restore, filename
  return, self
end

function sax_resource_fds
  foreach directory, ['/proc/self/fd', '/dev/fd'] do begin
    if file_test(directory, /directory) then begin
      fds = file_search(directory + '/*', count=count)
      if count gt 0 then return, count
    endif
  endforeach
  return, -1L
end

pro sax_resource_write, filename, lines
  openw, lun, filename, /get_lun
  printf, lun, lines, format='(A)'
  free_lun, lun
end

pro sax_resource_fixtures, directory, good, bad, external
  file_mkdir, directory
  good = filepath('good.xml', root_dir=directory)
  bad = filepath('bad.xml', root_dir=directory)
  external = filepath('external.xml', root_dir=directory)
  sax_resource_write, good, ['<!DOCTYPE root [', $
    '<!ELEMENT root (child*)>', '<!ELEMENT child (#PCDATA)>', $
    '<!ATTLIST root key CDATA #IMPLIED>', '<!ENTITY text "content">', $
    '<!NOTATION image SYSTEM "image">', '<!ENTITY picture SYSTEM "image" NDATA image>', $
    ']>', '<root key="value" xmlns:p="urn:test"><!--comment-->', $
    '<child>&text;</child><child><![CDATA[data]]></child></root>']
  sax_resource_write, bad, ['<root>', '<child></root>', replicate(' ', 1024)]
  sax_resource_write, external, ['<!DOCTYPE root SYSTEM "unused.dtd">', '<root/>']

end

pro test_xmlsax_resources, iterations=iterations

FORWARD_FUNCTION EXPAT_EXISTS

  common sax_resource_results, errors
  common sax_resource_copies, copied, savefile
  errors = 0
  ; Internal tags, descriptors and buffer sizes are specific to GDL.
  defsysv, '!GDL', exists=is_gdl
  if ~is_gdl then begin
    message, 'GDL only, skipped.', /informational
    return
  endif
  if ~EXPAT_EXISTS() then exit, status=77
  if n_elements(iterations) eq 0 then iterations = 20
  ; Use generated fixtures independently of test_xmlsax's path fix.
  suffix = strtrim(string(systime(/seconds), format='(F20.6)'), 2)
  directory = filepath('gdl_xmlsax_resources_' + suffix, /tmp)
  parser = obj_new()
  copied = obj_new()
  restored = obj_new()
  catch, error
  if error ne 0 then begin
    catch, /cancel
    errors_add, errors, !error_state.msg
    if obj_valid(parser) then obj_destroy, parser
    if obj_valid(copied) then obj_destroy, copied
    if obj_valid(restored) then obj_destroy, restored
    if file_test(directory, /directory) then file_delete, directory, /recursive
    banner_for_testsuite, 'TEST_XMLSAX_RESOURCES', errors
    exit, status=1
  endif
  sax_resource_fixtures, directory, good, bad, external

  before = sax_resource_fds()
  level = scope_level()
  objects = obj_valid(count=objects_before)
  pointers = ptr_valid(count=pointers_before)
  parser = obj_new('sax_resource_probe')
  parser->properties, 0
  parser->IDLffXMLSAX::FatalError ; Safe before parsing, too.
  for iteration=1,iterations do begin
    foreach mode, [0, 4, 5] do begin
      parser->configure, good, mode
      parser->ParseFile, good
      parser->properties, 0
      sax_resource_check, scope_level() eq level, 'callback frame left on stack'
      sax_resource_check, sax_resource_fds() eq before, 'descriptor leak after parse'
      counts = parser->counts()
      case mode of
        0: begin
          sax_resource_check, counts[0] eq 3, 'incomplete successful parse'
          sax_resource_check, counts[1] eq 1, 'attribute names not delivered'
          sax_resource_check, counts[2] eq 1, 'missing end document'
        end
        4: begin
          sax_resource_check, counts[0] eq 0, 'stop in StartDocument ignored'
          sax_resource_check, counts[2] eq 0, 'EndDocument after stop'
        end
        5: begin
          sax_resource_check, counts[0] eq 1, 'callbacks continued after stop'
          sax_resource_check, counts[3] eq 0, 'StopParsing reported as fatal error'
          sax_resource_check, counts[2] eq 0, 'EndDocument after stop'
        end
        else:
      endcase
    endforeach
    ; Reuse after stopping must start a fresh parse.
    parser->configure, good, 0
    parser->ParseFile, good
    counts = parser->counts()
    sax_resource_check, counts[0] eq 3, 'object did not recover'
    parser->configure, bad, 0
    parser->ParseFile, bad
    counts = parser->counts()
    sax_resource_check, counts[3] eq 1, 'repeated fatal error notification'
    sax_resource_check, counts[2] eq 0, 'EndDocument after returning FatalError'
    parser->properties, 0
    parser->configure, external, 0
    parser->ParseFile, external
    obj_destroy, parser
    sax_resource_check, sax_resource_fds() eq before, 'descriptor leak after destruction'
    parser = obj_new('sax_resource_probe')
  endfor
  ; Nested sessions on different objects must keep their own callback state.
  parser->configure, good, 10
  parser->ParseFile, good
  parser->properties, 0
  counts = parser->counts()
  sax_resource_check, counts[0] eq 3, 'nested parsing corrupted outer session'
  ; Copies of legacy objects may contain a stale native tag. Neither
  ; STRUCT_ASSIGN nor SAVE/RESTORE transfers ownership of the native session.
  copied = obj_new('sax_resource_probe')
  savefile = filepath('active.sav', root_dir=directory)
  parser->configure, good, 12
  parser->ParseFile, good
  counts = parser->counts()
  sax_resource_check, counts[0] eq 3, 'copy stopped original session'
  sax_resource_check, copied->parser_tag() eq 1, 'copy did not capture legacy tag'
  copied->properties, 0
  copied->configure, good, 0
  copied->ParseFile, good
  counts = copied->counts()
  sax_resource_check, counts[0] eq 3, 'copied object could not parse'
  copied->properties, 0
  obj_destroy, copied

  restored = sax_resource_restore(savefile)
  sax_resource_check, restored->parser_tag() eq 1, 'SAVE did not capture legacy tag'
  restored->properties, 0
  restored->StopParsing
  restored->IDLffXMLSAX::FatalError
  restored->configure, good, 0
  restored->ParseFile, good
  counts = restored->counts()
  sax_resource_check, counts[0] eq 3, 'restored object could not parse'
  restored->properties, 0
  obj_destroy, restored

  ; An arbitrary persisted value must be harmless even if it is not an address.
  parser->set_parser_tag, 1LL
  parser->properties, 0
  parser->StopParsing
  parser->IDLffXMLSAX::Cleanup
  parser->IDLffXMLSAX::FatalError
  parser->SetProperty, namespace_prefixes=0
  parser->configure, good, 0
  parser->ParseFile, good
  parser->properties, 0
  counts = parser->counts()
  sax_resource_check, counts[0] eq 3, 'garbage tag prevented parsing'
  sax_resource_buffers, directory
  ; Destroying SELF from a native callback must not leave borrowed tags in use.
  parser->configure, good, 9
  parser->ParseFile, good
  sax_resource_check, ~obj_valid(parser), 'SELF was not destroyed'
  sax_resource_check, sax_resource_fds() eq before, 'descriptor leak after destroying SELF'
  objects = obj_valid(count=objects_after)
  pointers = ptr_valid(count=pointers_after)
  sax_resource_check, objects_after eq objects_before, 'object heap leak'
  sax_resource_check, pointers_after eq pointers_before, 'pointer heap leak'
  file_delete, directory, /recursive
  banner_for_testsuite, 'TEST_XMLSAX_RESOURCES', errors
  if errors gt 0 then exit, status=1
end
