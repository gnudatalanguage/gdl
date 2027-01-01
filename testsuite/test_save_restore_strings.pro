pro SAVE_RESTORE_STRINGS_FAIL, text
  print, text
  EXIT, STATUS=1
end

; Exercise strings decoded from data, metadata, object definitions and routines.
pro SAVE_RESTORE_STRINGS_BASE__DEFINE
  unused={SAVE_RESTORE_STRINGS_BASE, INHERITS IDL_OBJECT, label:''}
end

pro SAVE_RESTORE_STRINGS_CHILD__DEFINE
  unused={SAVE_RESTORE_STRINGS_CHILD, INHERITS SAVE_RESTORE_STRINGS_BASE, value:''}
end

function SAVE_RESTORE_STRINGS_CHILD::INIT
  self.label='base'
  self.value='child'
  return, 1
end

function SAVE_RESTORE_STRINGS_CHILD::GET_TEXT
  return, self.label+'/'+self.value
end

function SAVE_RESTORE_STRINGS_LITERAL, x
  prefix='sum'
  return, prefix+STRTRIM(x+3L, 2)
end

function SAVE_RESTORE_STRINGS_CONSTANTS
  return, {b:255b, i:-32768, u:65535U, l:2147483647L, ul:4294967295UL, $
           ll:-9223372036854775807LL-1LL, ull:18446744073709551615ULL, $
           f:1.25, d:1.25D, text:'a saved string literal longer than the small string buffer'}
end

pro SAVE_RESTORE_STRINGS_DATA, filename, compress, description
  ; An error raised here would not reach the caller's CATCH.
  CATCH, error
  if error NE 0 then begin
    CATCH, /CANCEL
    SAVE_RESTORE_STRINGS_FAIL, !ERROR_STATE.MSG
  endif
  COMMON SAVE_RESTORE_STRINGS_BLOCK, cvar
  expected=['', 'x', 'xy', 'xyz', 'four', STRING(REPLICATE(90b, 16385L))]
  beta_long_name=expected
  record={SAVE_RESTORE_STRINGS_RECORD, A:'one', B:['two', ''], $
          C:{inner:'deep', values:[4L, 5L]}}
  object=OBJ_NEW('SAVE_RESTORE_STRINGS_CHILD')
  cvar='common text'
  SAVE, beta_long_name, record, object, cvar, /COMM, FILENAME=filename, $
        COMPRESS=compress, DESCRIPTION=description
  for iteration=0, 9 do begin
    OBJ_DESTROY, object
    beta_long_name='changed'
    record.a='changed'
    record.b=['changed', 'changed']
    record.c.inner='changed'
    record.c.values=0L
    cvar='changed'
    actual_description='changed'
    RESTORE, filename, DESCRIPTION=actual_description, VERBOSE=(iteration EQ 0)
    if ~ARRAY_EQUAL(beta_long_name, expected, /NO_TYPECONV) then $
      SAVE_RESTORE_STRINGS_FAIL, 'String array not restored'
    if record.a NE 'one' OR ~ARRAY_EQUAL(record.b, ['two', '']) then $
      SAVE_RESTORE_STRINGS_FAIL, 'Structure strings not restored'
    if record.c.inner NE 'deep' OR ~ARRAY_EQUAL(record.c.values, [4L, 5L]) then $
      SAVE_RESTORE_STRINGS_FAIL, 'Nested structure not restored'
    if cvar NE 'common text' then SAVE_RESTORE_STRINGS_FAIL, 'Common variable not restored'
    if N_ELEMENTS(SCOPE_VARNAME(COMMON='SAVE_RESTORE_STRINGS_BLOCK')) NE 1 then $
      SAVE_RESTORE_STRINGS_FAIL, 'RESTORE added duplicate common-block members'
    if ~OBJ_ISA(object, 'SAVE_RESTORE_STRINGS_CHILD') OR $
       ~OBJ_ISA(object, 'SAVE_RESTORE_STRINGS_BASE') then $
      SAVE_RESTORE_STRINGS_FAIL, 'Object inheritance not restored'
    if object->GET_TEXT() NE 'base/child' then SAVE_RESTORE_STRINGS_FAIL, 'Object strings not restored'
    if actual_description NE description then SAVE_RESTORE_STRINGS_FAIL, 'Description not restored'
  endfor
  OBJ_DESTROY, object
  FILE_DELETE, filename
end

pro SAVE_RESTORE_STRINGS_ROUTINE, filename, compress, completed
  completed=0
  expected=SAVE_RESTORE_STRINGS_CONSTANTS()
  SAVE, 'SAVE_RESTORE_STRINGS_LITERAL', 'SAVE_RESTORE_STRINGS_CONSTANTS', /ROUTINES, FILENAME=filename, COMPRESS=compress
  for iteration=0, 9 do begin
    RESTORE, filename
    ; Restored routines have no source filename.
    source=ROUTINE_INFO('SAVE_RESTORE_STRINGS_LITERAL', /FUNCTIONS, /SOURCE)
    if source.path NE '' then SAVE_RESTORE_STRINGS_FAIL, 'Routine was not restored from the file'
    if SAVE_RESTORE_STRINGS_LITERAL(4L) NE 'sum7' then SAVE_RESTORE_STRINGS_FAIL, 'Routine string literal not restored'
    actual=SAVE_RESTORE_STRINGS_CONSTANTS()
    for tag=0, N_TAGS(expected)-1 do begin
      if ~ARRAY_EQUAL(actual.(tag), expected.(tag), /NO_TYPECONV) then $
        SAVE_RESTORE_STRINGS_FAIL, 'Routine constant not restored'
    endfor
    SAVE, 'SAVE_RESTORE_STRINGS_LITERAL', 'SAVE_RESTORE_STRINGS_CONSTANTS', /ROUTINES, FILENAME=filename, COMPRESS=compress
  endfor
  FILE_DELETE, filename
  completed=1
end

; RESTORE in the inner frame adds a local to the routine's variable table.
; The outer frame still has its original, shorter environment when SAVE enumerates it.
pro SAVE_RESTORE_STRINGS_RECURSE, file, inner, completed
  if inner then begin
    restore, file
    return
  endif
  completed=0
  SAVE_RESTORE_STRINGS_RECURSE, file, 1
  save, /variables, filename=file+'.outer'
  restore, file
  if ~execute("completed = late_local eq 'inner frame'") then completed=0
  file_delete, file+'.outer'
end

pro TEST_SAVE_RESTORE_STRINGS
  CATCH, error
  if error NE 0 then begin
    CATCH, /CANCEL
    print, !ERROR_STATE.MSG
    EXIT, STATUS=1
  endif
  filename=FILEPATH('gdl_save_restore_strings_'+STRTRIM(STRING(SYSTIME(/SECONDS), $
                    FORMAT='(F20.6)'), 2)+'.sav', /TMP)
  late_local='inner frame'
  SAVE, late_local, FILENAME=filename
  SAVE_RESTORE_STRINGS_RECURSE, filename, 0, completed
  if ~KEYWORD_SET(completed) then SAVE_RESTORE_STRINGS_FAIL, 'Recursive caller lost restored local'
  FILE_DELETE, filename
  for compress=0, 1 do begin
    SAVE_RESTORE_STRINGS_DATA, filename, compress, 'a description'
    ; Empty DESCRIPTION= must also work when RESTORE reads the description.
    SAVE_RESTORE_STRINGS_DATA, filename, compress, ''
    SAVE_RESTORE_STRINGS_ROUTINE, filename, compress, completed
    if ~KEYWORD_SET(completed) then SAVE_RESTORE_STRINGS_FAIL, 'Routine round trip did not finish'
  endfor
  BANNER_FOR_TESTSUITE, 'TEST_SAVE_RESTORE_STRINGS', 0
end
