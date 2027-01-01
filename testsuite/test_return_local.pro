function return_local_increment, x
  x += 1L
  return, x
end

function return_local_after_execute, nested
  x = 7L
  if nested then begin
    ; The nested RETURN still evaluates its expression in this frame.
    status = execute("inner = execute('return, return_local_increment(x)')")
    if status ne 1 || inner ne 0 then return, -1L
  endif else begin
    status = execute('return, x')
    if status ne 0 then return, -1L
  endelse
  if n_elements(x) ne 1 then return, -1L
  return, x
end

function return_local_mapping, name
  view = shmvar(name)
  return, view
end

function return_local_argument, x
  return, x
end

function return_local_null
  x = !null
  return, x
end

function return_local_undefined
  catch, error
  if error ne 0 then begin
    catch, /cancel
    return, 1
  endif
  return, undefined_local
end

pro return_local_check_value, errors, name
  catch, error
  if error ne 0 then begin
    msg = !error_state.msg
    catch, /cancel
    errors_add, errors, name + ': ' + msg
    return
  endif

  case name of
    'EXECUTE': ok = return_local_after_execute(0) eq 7L
    'nested EXECUTE': ok = return_local_after_execute(1) eq 8L
    'reference argument': begin
      arg = lindgen(3)
      result = return_local_argument(arg)
      result[0] = 99L
      ok = array_equal(arg, lindgen(3))
    end
    'value argument': begin
      result = return_local_argument(lindgen(3) + 1L)
      ok = array_equal(result, [1L, 2L, 3L])
    end
    '!NULL': begin
      result = return_local_null()
      ok = n_elements(result) eq 0
    end
  endcase
  if ~ok then errors_add, errors, 'Incorrect behavior when returning ' + name
end

; Returning an undefined local is an error. GDL raises it inside the function
; (its CATCH returns 1), IDL in the caller: both are accepted.
pro return_local_check_undefined, errors
  catch, error
  if error ne 0 then begin
    catch, /cancel
    return
  endif
  result = return_local_undefined()
  catch, /cancel
  if n_elements(result) eq 0 then ok = 0 else ok = result eq 1
  if ~ok then errors_add, errors, 'Incorrect behavior when returning undefined local'
end

pro return_local_check_mapping, errors
  name = 'test_return_local_' + strtrim(randomu(seed, /ulong), 2)
  file = filepath(name, /tmp)
  mapped = 0
  catch, error
  if error ne 0 then begin
    msg = !error_state.msg
    catch, /cancel
    errors_add, errors, 'SHMVAR: ' + msg
  endif else begin
    get_lun, u
    openw, u, file
    writeu, u, [1L, 2L]
    close, u
    shmmap, name, 2, /long, filename=file
    mapped = 1
    observer = shmvar(name)
    result = return_local_mapping(name)
    result[0] = 99L
    if observer[0] ne 99L then errors_add, errors, 'A returned local SHMVAR is not the mapped view'
  endelse
  catch, /cancel
  if n_elements(u) ne 0 then free_lun, u
  if mapped then begin
    observer = 0
    result = 0
    shmunmap, name
  endif
  file_delete, file, /allow_nonexistent
end

pro test_return_local, no_exit=no_exit
  errors = 0
  foreach name, ['EXECUTE', 'nested EXECUTE', 'reference argument', 'value argument', '!NULL'] do $
    return_local_check_value, errors, name
  return_local_check_undefined, errors
  if !version.os_family ne 'Windows' then return_local_check_mapping, errors
  banner_for_testsuite, 'TEST_RETURN_LOCAL', errors
  if errors gt 0 && ~keyword_set(no_exit) then exit, status=1
end
