; HANDLE_CREATE, HANDLE_VALUE, HANDLE_FREE and HANDLE_INFO.
; All these checks also pass in IDL 9.1.
;
pro CHECK_HANDLE, ok, text, nb_errors
  if ok then return
  MESSAGE, /continue, 'failed: ' + text
  nb_errors++
end
;
pro TEST_HANDLE, no_exit=no_exit, test=test
  nb_errors = 0
  ;
  ; reading an empty handle gives an undefined variable
  h = HANDLE_CREATE()
  v = 5
  HANDLE_VALUE, h, v
  CHECK_HANDLE, N_ELEMENTS(v) eq 0, 'empty handle, defined variable', nb_errors
  HANDLE_VALUE, h, w
  CHECK_HANDLE, N_ELEMENTS(w) eq 0, 'empty handle, undefined variable', nb_errors
  HANDLE_VALUE, h, w, /no_copy
  CHECK_HANDLE, N_ELEMENTS(w) eq 0, 'empty handle, /no_copy', nb_errors
  ;
  ; the value is copied by default
  a = [1, 2, 3]
  HANDLE_VALUE, h, a, /set
  HANDLE_VALUE, h, v
  HANDLE_VALUE, h, w
  CHECK_HANDLE, ARRAY_EQUAL(a, [1, 2, 3]), 'set keeps the variable', nb_errors
  CHECK_HANDLE, ARRAY_EQUAL(v, a) && ARRAY_EQUAL(w, a), 'get keeps the value', nb_errors
  ;
  ; /no_copy moves it
  HANDLE_VALUE, h, v, /no_copy
  HANDLE_VALUE, h, w
  CHECK_HANDLE, ARRAY_EQUAL(v, a) && N_ELEMENTS(w) eq 0, 'get, /no_copy', nb_errors
  HANDLE_VALUE, h, a, /set, /no_copy
  HANDLE_VALUE, h, w
  CHECK_HANDLE, N_ELEMENTS(a) eq 0 && ARRAY_EQUAL(w, [1, 2, 3]), 'set, /no_copy', nb_errors
  a = 7
  h2 = HANDLE_CREATE(value=a, /no_copy)
  HANDLE_VALUE, h2, w
  CHECK_HANDLE, N_ELEMENTS(a) eq 0 && ARRAY_EQUAL(w, 7), 'create, /no_copy', nb_errors
  ;
  ; new handles after the last one is freed
  HANDLE_FREE, h2
  CHECK_HANDLE, HANDLE_INFO(h2) eq 0, 'freed handle is not valid', nb_errors
  ids = LONARR(3)
  for i = 0, 2 do ids[i] = HANDLE_CREATE(value=10 + i)
  CHECK_HANDLE, MIN(ids) gt 0 && N_ELEMENTS(UNIQ([h, ids], SORT([h, ids]))) eq 4, 'ids after free', nb_errors
  for i = 0, 2 do begin
    HANDLE_VALUE, ids[i], v
    CHECK_HANDLE, ARRAY_EQUAL(v, 10 + i), 'value after free' + STRING(i), nb_errors
  endfor
  ;
  if nb_errors eq 0 then MESSAGE, /continue, 'all tests passed' $
  else MESSAGE, /continue, STRTRIM(nb_errors, 2) + ' error(s)'
  if KEYWORD_SET(test) then STOP
  if nb_errors gt 0 && ~KEYWORD_SET(no_exit) then EXIT, status=1
end
