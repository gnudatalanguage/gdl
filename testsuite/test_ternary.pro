;
; Ternary operator (a ? b : c) where its result is passed as an argument.
;
; by @dasergatskov, Dec 2026
;
; For the record : Issue #2328 and PR #2329 for the double call
; See also issue #1576 for related problem
;
;
function ternary_pointer, p
  common ternary_calls, calls
  calls++
  return, p
end

pro ternary_sink, x, n, value
  n = n_elements(x)
  if n gt 0 then value = x
end

pro ternary_check_once, errors
  common ternary_calls, calls
  ; A branch that fails after a side effect must not be evaluated again.
  calls = 0
  msg = ''
  catch, error
  if error eq 0 then ternary_sink, 1 ? *(ternary_pointer(ptr_new())) : 0 $
  else msg = !error_state.msg
  catch, /cancel
  if calls ne 1 then $
    errors_add, errors, 'failing branch evaluated ' + strtrim(calls, 2) + ' times'
  if strpos(msg, 'NULL pointer') lt 0 then $
    errors_add, errors, 'failing branch error: ' + msg

  calls = 0
  p = ptr_new(5L)
  ternary_sink, 1 ? *(ternary_pointer(p)) : 0, n, value
  ptr_free, p
  if calls ne 1 || n ne 1 || value ne 5 then $
    errors_add, errors, 'pointer branch'
end

pro ternary_check_values, errors
  ; #2233: a defined condition may select an undefined variable.
  ternary_sink, 1 ? undefined_variable : 1, n
  if n ne 0 then errors_add, errors, 'undefined variable branch'

  a = 0 & b = 0 & c = 0
  if cos(a ? b : c) ne 1 then errors_add, errors, '#1576 variable branch'
  if cos(a ? b : !radeg) ne cos(!radeg) then errors_add, errors, '#1576 system variable branch'

  ternary_sink, 0 ? 1 : 2.5, n, value
  if n ne 1 || value ne 2.5 then errors_add, errors, 'constant branch'
  ternary_sink, 1 ? findgen(3) + 1 : 0, n, value
  if n ne 3 || ~array_equal(value, [1., 2., 3.]) then errors_add, errors, 'expression branch'

  a = dist(3)
  a[2] = keyword_set(undefined_keyword) ? 33 : findgen(2) + 10
  if a[2] ne 10 || a[3] ne 11 then errors_add, errors, 'assignment'
end

pro test_ternary, no_exit=no_exit
  errors = 0
  ternary_check_once, errors
  ternary_check_values, errors
  banner_for_testsuite, 'TEST_TERNARY', errors
  if errors gt 0 && ~keyword_set(no_exit) then exit, status=1
end
