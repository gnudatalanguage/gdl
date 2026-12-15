; A shorter keyword can be declared after a longer one that starts with it.
function kw_abbreviation_target, unixexp=unixexp, unix=unix
  return, [keyword_set(unix), keyword_set(unixexp)]
end

pro test_keyword_abbreviation
  on_error, 2
  if ~array_equal(kw_abbreviation_target(/unixe), [0, 1]) then $
    message, '/UNIXE must select UNIXEXP'
  if ~array_equal(kw_abbreviation_target(_extra={unixe:1}), [0, 1]) then $
    message, 'UNIXE passed through _EXTRA must select UNIXEXP'

  catch, err
  if err ne 0 then begin
    catch, /cancel
    detail = strupcase(!error_state.msg)
    if strpos(detail, 'AMBIGUOUS') lt 0 or strpos(detail, 'UNIX') lt 0 then $
      message, 'Unexpected error for /UNIX: ' + detail
    return
  endif
  result = kw_abbreviation_target(/unix)
  catch, /cancel
  message, 'Expected /UNIX to be ambiguous'
end
