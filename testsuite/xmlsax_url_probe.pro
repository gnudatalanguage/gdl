; Invoked by test_xmlsax_url.py with a private loopback server.
pro sax_url_parser::StartDocument
  common sax_url_results, expected, events, text, errors
  self->GetProperty, filename=f, parser_uri=uri, parser_publicid=pub
  if (f ne '') or (uri ne expected) or (pub ne '') then errors_add, errors, 'URL properties'
  events = 'start'
  text = ''
end

pro sax_url_parser::StartElement, uri, local, qname
  common sax_url_results, expected, events, text, errors
  events += ' ' + qname
  if qname eq 'stop' then self->StopParsing
  if qname eq 'raise' then message, 'XML URL callback error'
  if qname eq 'destroy' then obj_destroy, self
end

pro sax_url_parser::Characters, chars
  common sax_url_results, expected, events, text, errors
  text += chars
end

pro sax_url_parser::FatalError, sys, line, col, msg
  common sax_url_results, expected, events, text, errors
  if (sys ne expected) or (msg eq '') then errors_add, errors, 'URL error details'
  events += ' fatal'
end

pro sax_url_parser::EndDocument
  common sax_url_results, expected, events, text, errors
  events += ' end'
end

pro sax_url_parser__define
  s = {sax_url_parser, inherits IDLffXMLSAX}
end

pro sax_url_attempt, parser, url, failure
  failure = ''
  catch, err
  if err ne 0 then begin
    catch, /cancel
    failure = !error_state.msg
    return
  endif
  parser->ParseFile, url, /url
end

pro xmlsax_url_probe, base
  common sax_url_results, expected, events, text, errors
  errors = 0
  parser = obj_new('sax_url_parser')
  foreach path, ['/redirect','/stop','/raise','/bad','/unfinished','/empty', $
                 '/missing','/blocked','/partial','/ok'] do begin
    expected = base + path
    sax_url_attempt, parser, expected, failure
    parser->GetProperty, filename=f, parser_uri=uri
    if (f ne '') or (uri ne '') then errors_add, errors, 'URL state after parse'
    case path of
      '/raise': begin
        if (strpos(failure, 'XML URL callback error') lt 0) or (events ne 'start raise') then $
          errors_add, errors, 'callback error lost ' + failure
      end
      '/missing': begin
        if (strpos(failure, '404') lt 0) or (events ne 'start') then errors_add, errors, 'HTTP error ' + failure
      end
      '/blocked': begin
        if (failure eq '') or (events ne 'start') then errors_add, errors, 'non-HTTP redirect'
      end
      '/partial': begin
        if (strpos(failure, 'transfer failed') lt 0) or (events ne 'start r') then $
          errors_add, errors, 'partial HTTP transfer ' + failure
      end
      else: begin
        if failure ne '' then errors_add, errors, path + ' ' + failure
        case path of
          '/stop': wanted = 'start stop'
          '/bad': wanted = 'start r fatal'
          '/unfinished': wanted = 'start r fatal'
          '/empty': wanted = 'start fatal'
          else: begin
            wanted = 'start r end'
            if text ne string(replicate(120B, 70000L)) + string([226B,130B,172B]) then $
              errors_add, errors, 'downloaded XML text changed'
          end
        endcase
        if events ne wanted then errors_add, errors, path + ' ' + events
      end
    endcase
  endforeach
  expected = base + '/destroy'
  sax_url_attempt, parser, expected, failure
  if obj_valid(parser) or (events ne 'start destroy') or (failure ne '') then $
    errors_add, errors, 'destroying SELF during transfer ' + failure
  if obj_valid(parser) then obj_destroy, parser
  if errors gt 0 then exit, status=1
  print, 'XMLSAX URL OK'
end
