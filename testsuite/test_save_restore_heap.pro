;
; SAVE/RESTORE must not use array-sized stack temporaries for heap indexes.
; Exercise shared and null references in variables, structures and heap data.
; On POSIX, SPAWN runs SAVE and RESTORE separately with a 1 MiB stack.
;
pro SAVE_RESTORE_HEAP_OBJECT__DEFINE
  unused={SAVE_RESTORE_HEAP_OBJECT, value:0L}
end

function SAVE_RESTORE_HEAP_OBJECT::INIT, value
  self.value=value
  return, 1
end

function SAVE_RESTORE_HEAP_OBJECT::GET_VALUE
  return, self.value
end

pro SAVE_RESTORE_HEAP_WRITE, filename, n, errors, objects=objects, compress=compress
  ; Report here: an error raised in a called routine would not reach the caller's CATCH.
  CATCH, error
  if error NE 0 then begin
    CATCH, /CANCEL
    ERRORS_ADD, errors, !ERROR_STATE.MSG
    return
  endif
  if KEYWORD_SET(objects) then begin
    scalar=OBJ_NEW('SAVE_RESTORE_HEAP_OBJECT', 123L)
    second=OBJ_NEW('SAVE_RESTORE_HEAP_OBJECT', -456L)
    null=OBJ_NEW()
  endif else begin
    scalar=PTR_NEW(123L)
    second=PTR_NEW(-456L)
    null=PTR_NEW()
  endelse
  refs=REPLICATE(scalar, n)
  refs[n/2]=second
  refs[n-1]=null
  nested={refs:refs, marker:123456789L}
  indirect=PTR_NEW(refs)
  SAVE, scalar, refs, nested, indirect, FILENAME=filename, COMPRESS=compress
  print, 'SAVE_RESTORE_HEAP_WRITE_OK'
end

pro SAVE_RESTORE_HEAP_READ, filename, n, errors, objects=objects
  ; Report here: an error raised in a called routine would not reach the caller's CATCH.
  CATCH, error
  if error NE 0 then begin
    CATCH, /CANCEL
    ERRORS_ADD, errors, !ERROR_STATE.MSG
    return
  endif
  RESTORE, filename
  if N_ELEMENTS(refs) NE n then MESSAGE, 'Wrong reference array size'
  if ~ARRAY_EQUAL(SIZE(refs, /DIMENSIONS), [n]) then MESSAGE, 'Wrong array dimensions'
  if KEYWORD_SET(objects) then expected_type=11 else expected_type=10
  if SIZE(refs, /TYPE) NE expected_type then MESSAGE, 'Wrong reference type'
  if SIZE(scalar, /N_DIMENSIONS) NE 0 then MESSAGE, 'Wrong scalar dimensions'
  if ~ARRAY_EQUAL(refs, nested.refs) then MESSAGE, 'Structure references differ'
  if ~ARRAY_EQUAL(refs, *indirect) then MESSAGE, 'Heap references differ'
  if nested.marker NE 123456789L then MESSAGE, 'Data following references corrupted'
  if TOTAL(refs EQ scalar, /DOUBLE) NE n-2 then MESSAGE, 'Shared references lost'
  if refs[n/2] EQ scalar then MESSAGE, 'Distinct references merged'
  if KEYWORD_SET(objects) then begin
    if OBJ_VALID(refs[n-1]) then MESSAGE, 'Null object not restored'
    second=refs[n/2]
    if second->GET_VALUE() NE -456L then MESSAGE, 'Wrong object data'
  endif else begin
    if PTR_VALID(refs[n-1]) then MESSAGE, 'Null pointer not restored'
    if *refs[n/2] NE -456L then MESSAGE, 'Wrong pointer data'
  endelse
  second=0
  ; HEAP_REFCOUNT returns INT, so only check large counts below its limit.
  if n LT 10000 then begin
    if HEAP_REFCOUNT(scalar) NE 3L*(n-2)+1 then MESSAGE, 'Wrong restored reference count'
  endif
  kept=scalar
  refs=0
  nested=0
  scalar=0
  indirect=0
  if HEAP_REFCOUNT(kept) NE 1 then MESSAGE, 'References not released'
  if KEYWORD_SET(objects) then begin
    if kept->GET_VALUE() NE 123L then MESSAGE, 'Object lifetime not preserved'
  endif else begin
    if *kept NE 123L then MESSAGE, 'Pointer lifetime not preserved'
  endelse
  print, 'SAVE_RESTORE_HEAP_READ_OK'
end

pro SAVE_RESTORE_HEAP_MANY_WRITE, filename, n, compress=compress
  ; Unlike REPLICATE, this produces one HEAP_HEADER index per array element.
  p=PTRARR(n, /ALLOCATE_HEAP)
  *p[0]=17L
  *p[n/2]=23L
  *p[n-1]=31L
  SAVE, p, FILENAME=filename, COMPRESS=compress
  print, 'SAVE_RESTORE_HEAP_WRITE_OK'
end

pro SAVE_RESTORE_HEAP_MANY_READ, filename, n
  RESTORE, filename
  if N_ELEMENTS(p) NE n then MESSAGE, 'Wrong distinct heap array size'
  if TOTAL(PTR_VALID(p), /DOUBLE) NE n then MESSAGE, 'Distinct heap entries lost'
  ids=PTR_VALID(p, /GET_HEAP_IDENTIFIER)
  if N_ELEMENTS(UNIQ(ids, SORT(ids))) NE n then MESSAGE, 'Distinct heap entries merged'
  if *p[0] NE 17L OR *p[n/2] NE 23L OR *p[n-1] NE 31L then $
    MESSAGE, 'Wrong distinct heap data'
  print, 'SAVE_RESTORE_HEAP_READ_OK'
end

pro SAVE_RESTORE_HEAP_UNKNOWN, filename, errors, objects=objects
  ; Report here: an error raised in a called routine would not reach the caller's CATCH.
  CATCH, error
  if error NE 0 then begin
    CATCH, /CANCEL
    ERRORS_ADD, errors, !ERROR_STATE.MSG
    return
  endif
  if KEYWORD_SET(objects) then begin
    target=OBJ_NEW('SAVE_RESTORE_HEAP_OBJECT', 123L)
  endif else begin
    target=PTR_NEW(123L)
  endelse
  survivor=target
  SAVE, target, survivor, FILENAME=filename

  ; Change TARGET's scalar heap index to 999 in an uncompressed save file.
  ; Follow the record offsets instead of depending on timestamps/header sizes.
  OPENR, lun, filename, /GET_LUN
  info=FSTAT(lun)
  data=BYTARR(info.size, /NOZERO)
  READU, lun, data
  FREE_LUN, lun
  offset=4LL
  found=0
  while offset+20 LT N_ELEMENTS(data) do begin
    header=LONG(data, offset, 4)
    BYTEORDER, header, /NTOHL
    next=ULONG64(ULONG(header[1]))+ISHFT(ULONG64(ULONG(header[2])), 32)
    if header[0] EQ 2 then begin
      length=LONG(data, offset+16, 1)
      BYTEORDER, length, /NTOHL
      name=STRING(data[offset+20:offset+19+length[0]])
      if name EQ 'TARGET' then begin
        data[next-4:next-1]=[0b, 0b, 3b, 231b]
        found=1
        break
      endif
    endif
    if next LE offset then break
    offset=next
  endwhile
  if ~found then MESSAGE, 'TARGET record not found'
  OPENW, lun, filename, /GET_LUN
  WRITEU, lun, data
  FREE_LUN, lun

  RESTORE, filename
  if KEYWORD_SET(objects) then begin
    if OBJ_VALID(target) then MESSAGE, 'Unknown object index did not become null'
    if survivor->GET_VALUE() NE 123L then MESSAGE, 'Known object index lost'
  endif else begin
    if PTR_VALID(target) then MESSAGE, 'Unknown pointer index did not become null'
    if *survivor NE 123L then MESSAGE, 'Known pointer index lost'
  endelse
  if HEAP_REFCOUNT(survivor) NE 1 then MESSAGE, 'Unknown index changed reference count'
end

; Quote command arguments for the POSIX shell, including embedded apostrophes.
function SAVE_RESTORE_HEAP_QUOTE, value
  quote="'"
  return, quote+STRJOIN(STRSPLIT(value, quote, /EXTRACT, /PRESERVE_NULL), $
                       quote+'"'+quote+'"'+quote)+quote
end

pro SAVE_RESTORE_HEAP_RUN, executable, expression, marker, label, errors, $
                           limited=limited, success=success
  prefix='ulimit -c 0; '
  ; If ulimit fails, the hard limit is already below 1 MiB and the check still holds.
  if KEYWORD_SET(limited) then prefix+='ulimit -s 1024; '
  child_expression="RESOLVE_ROUTINE, 'test_save_restore_heap' & "+ $
                   "filename=GETENV('GDL_SAVE_RESTORE_HEAP_FILE') & "+expression+ $
                   " & PRINT, 'SAVE_RESTORE_HEAP_CHILD_OK'"
  ; Keep the shell to report a child's signal as a nonzero exit status.
  command=prefix+'env GDL_STARTUP= IDL_STARTUP= OMP_NUM_THREADS=1 '+ $
          SAVE_RESTORE_HEAP_QUOTE(executable)+' -quiet -e '+ $
          SAVE_RESTORE_HEAP_QUOTE(child_expression)+'; exit $?'
  SPAWN, command, output, errout, /SH, EXIT_STATUS=status
  log=STRJOIN([output, errout], STRING(10b))
  success=(status EQ 0) AND (STRPOS(log, marker) GE 0) AND $
          (STRPOS(log, 'SAVE_RESTORE_HEAP_CHILD_OK') GE 0)
  if ~success then begin
    ERRORS_ADD, errors, label+' (exit '+STRTRIM(status, 2)+')'
    print, log
  endif
end

pro SAVE_RESTORE_HEAP_STACK, filename, errors
  if STRLOWCASE(!VERSION.OS_FAMILY) NE 'unix' then begin
    MESSAGE, /CONTINUE, 'Limited-stack checks require a POSIX shell; skipping'
    return
  endif
  executable=GETENV('GDL_BUILD_EXECUTABLE')
  ; Also allow direct runs outside CTest on Linux.
  if executable EQ '' AND FILE_TEST('/proc/self/exe') then $
    executable=FILE_READLINK('/proc/self/exe')
  if executable EQ '' then begin
    MESSAGE, /CONTINUE, 'Set GDL_BUILD_EXECUTABLE to run limited-stack checks'
    return
  endif
  old_path=GETENV('GDL_PATH')
  old_file=GETENV('GDL_SAVE_RESTORE_HEAP_FILE')
  SETENV, 'GDL_PATH='+FILE_DIRNAME(ROUTINE_FILEPATH('TEST_SAVE_RESTORE_HEAP'))+':'+old_path
  SETENV, 'GDL_SAVE_RESTORE_HEAP_FILE='+filename
  ; 4*n exceeds the entire 1 MiB child stack. The parent stack is unchanged.
  n=262145L
  for kind=0,2 do begin
    for compressed=0,1 do begin
      args='filename, '+STRTRIM(n, 2)+'L'
      if kind LT 2 then begin
        args+=', OBJECTS='+STRTRIM(kind, 2)
        writer='SAVE_RESTORE_HEAP_WRITE, '+args
        reader='SAVE_RESTORE_HEAP_READ, '+args
      endif else begin
        writer='SAVE_RESTORE_HEAP_MANY_WRITE, '+args
        reader='SAVE_RESTORE_HEAP_MANY_READ, '+args
      endelse
      writer+=', COMPRESS='+STRTRIM(compressed, 2)
      label='kind='+STRTRIM(kind, 2)+', compress='+STRTRIM(compressed, 2)
      ; A normal-stack writer supplies a file independently of the SAVE check.
      SAVE_RESTORE_HEAP_RUN, executable, writer, 'SAVE_RESTORE_HEAP_WRITE_OK', $
        'prepare '+label, errors, SUCCESS=ready
      if ready then SAVE_RESTORE_HEAP_RUN, executable, reader, $
        'SAVE_RESTORE_HEAP_READ_OK', 'RESTORE '+label, errors, /LIMITED
      SAVE_RESTORE_HEAP_RUN, executable, writer, 'SAVE_RESTORE_HEAP_WRITE_OK', $
        'SAVE '+label, errors, /LIMITED
    endfor
  endfor
  SETENV, 'GDL_PATH='+old_path
  SETENV, 'GDL_SAVE_RESTORE_HEAP_FILE='+old_file
end

pro TEST_SAVE_RESTORE_HEAP
  errors=0
  stamp=STRTRIM(STRING(SYSTIME(1), FORMAT='(F24.6)'), 2)
  filename=FILEPATH('gdl-test-save-restore-heap-'+stamp+'.sav', /TMP)
  CATCH, error
  if error NE 0 then begin
    CATCH, /CANCEL
    ERRORS_ADD, errors, !ERROR_STATE.MSG
    GOTO, cleanup
  endif
  foreach n, [4L, 4097L, 16385L] do begin
    for objects=0,1 do begin
      for compressed=0,1 do begin
        SAVE_RESTORE_HEAP_WRITE, filename, n, errors, OBJECTS=objects, COMPRESS=compressed
        SAVE_RESTORE_HEAP_READ, filename, n, errors, OBJECTS=objects
      endfor
    endfor
  endforeach
  for objects=0,1 do SAVE_RESTORE_HEAP_UNKNOWN, filename, errors, OBJECTS=objects
  SAVE_RESTORE_HEAP_STACK, filename, errors
cleanup:
  if FILE_TEST(filename) then FILE_DELETE, filename
  BANNER_FOR_TESTSUITE, 'TEST_SAVE_RESTORE_HEAP', errors
  if errors GT 0 then EXIT, STATUS=1
end
