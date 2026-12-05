pro test_common_reset_object::link, other
  self.other = other
end

pro test_common_reset_object__define
  definition = {test_common_reset_object, value:0, other:obj_new()}
end

pro test_common_reset_node__define
  definition = {test_common_reset_node, next:ptr_new()}
end

; heap variables that the reset has to free
pro test_common_reset_setup
  common test_common_reset_block, held, held_ptr
  ; held by a COMMON block, directly and through a pointer
  held = obj_new('test_common_reset_object')
  held_ptr = ptr_new(obj_new('test_common_reset_object'))
  ; still on the heap when no variable refers to them any more:
  ; a reference cycle, a self-reference, garbage collection disabled,
  ; and a named structure pointing to itself
  a = obj_new('test_common_reset_object')
  b = obj_new('test_common_reset_object')
  a->link, b
  b->link, a
  self_ref = obj_new('test_common_reset_object')
  self_ref->link, self_ref
  no_gc = obj_new('test_common_reset_object')
  count = heap_refcount(no_gc, /disable)
  node = ptr_new({test_common_reset_node})
  (*node).next = node
end

pro test_common_reset_child, executable, reset, input, output, status
  openw, lun, input, /get_lun
  printf, lun, [ $
    "RESOLVE_ROUTINE, 'test_common_reset'", $
    'test_common_reset_setup', $
    reset, $
    "print, 'COMMON_RESET_MARKER'", $
    'p = ptr_valid(count=n_ptr) & o = obj_valid(count=n_obj)', $
    'if n_ptr ne 0 || n_obj ne 0 then exit, status=3', $
    "RESOLVE_ROUTINE, 'test_common_reset'", $
    "new_object=obj_new('test_common_reset_object')", $
    'if ~obj_valid(new_object) then exit, status=2', $
    'obj_destroy, new_object', $
    "print, 'COMMON_RESET_POST_OBJECT_OK'", $
    'exit'], format='(A)'
  free_lun, lun

  if !version.os_family eq 'Windows' then begin
    spawn, 'set "GDL_STARTUP=" & set "IDL_STARTUP=" & "' + executable + $
      '" -quiet < "' + input + '" 2>&1', output, exit_status=status
  endif else begin
    spawn, ['/bin/sh', '-c', $
      'GDL_STARTUP= IDL_STARTUP= "$0" -quiet < "$1" 2>&1; exit $?', $
      executable, input], output, /noshell, exit_status=status
  endelse
end

pro TEST_COMMON_RESET
  errors = 0
  executable = GET_PATH_TO_EXE()
  stamp = strtrim(string(systime(1), format='(F24.6)'), 2)
  input = filepath('gdl-common-reset-' + stamp + '.pro', /tmp)

  foreach reset, ['.RESET_SESSION', '.FULL_RESET_SESSION'] do begin
    output = ['']
    test_common_reset_child, executable, reset, input, output, status
    log = strjoin(output, string(10b))
    if (status ne 0) or $
       (strpos(log, 'COMMON_RESET_MARKER') lt 0) or $
       (strpos(log, 'COMMON_RESET_POST_OBJECT_OK') lt 0) then begin
      errors = errors + 1
      print, reset + ': exit status ' + strtrim(status, 2)
      print, log
    endif
  endforeach

  if file_test(input) then file_delete, input
  BANNER_FOR_TESTSUITE, 'TEST_COMMON_RESET', errors
  if errors gt 0 then exit, status=1
end
