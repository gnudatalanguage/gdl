pro SAVE_RESTORE_ERRORS_FAIL, text
  print, text
  EXIT, STATUS=1
end

;
; SAVE and RESTORE must close their streams when an exception is caught.
; RESTORE must also release compressed-record buffers on errors.
; Repeated failures must not exhaust a child's file-descriptor limit.
;
function SAVE_RESTORE_ERROR_MESSAGE, filename, kind
  CATCH, error
  if error NE 0 then begin
    CATCH, /CANCEL
    return, !ERROR_STATE.MSG
  endif
  if kind EQ 1 then begin
    names=['TEST_SAVE_RESTORE_ERRORS', 'TEST_SAVE_RESTORE_ERRORS']
    SAVE, names, /ROUTINES, FILENAME=filename
  endif else RESTORE, filename
  return, ''
end

function SAVE_RESTORE_METADATA_STRING, value
  length=LONG(STRLEN(value))
  encoded=length
  BYTEORDER, encoded, /HTONL
  data=BYTE(encoded, 0, 4)
  if length GT 0 then data=[data, BYTE(value)]
  padding=(4-length MOD 4) MOD 4
  if padding GT 0 then data=[data, BYTARR(padding)]
  return, data
end

pro SAVE_RESTORE_METADATA_CHECK, filename
  ; Exercise empty strings and the maximum lengths accepted by metadata readers.
  longest=STRING(REPLICATE(65b, 2048L))
  OPENW, unit, filename, /GET_LUN
  WRITEU, unit, [83b,82b,0b,4b]
  offset=4L
  foreach rectype, [10L,14L,19L,13L] do begin
    case rectype of
      10: data=[BYTARR(1024), SAVE_RESTORE_METADATA_STRING(longest), $
                SAVE_RESTORE_METADATA_STRING(''), SAVE_RESTORE_METADATA_STRING('host')]
      14: data=[0b,0b,0b,9b, SAVE_RESTORE_METADATA_STRING('arch'), $
                SAVE_RESTORE_METADATA_STRING(longest), SAVE_RESTORE_METADATA_STRING('')]
      19: data=SAVE_RESTORE_METADATA_STRING(STRING(REPLICATE(78b, 20480L)))
      13: data=[SAVE_RESTORE_METADATA_STRING(longest), SAVE_RESTORE_METADATA_STRING(''), $
                SAVE_RESTORE_METADATA_STRING(longest)]
    endcase
    offset+=16L+LONG(N_ELEMENTS(data))
    header=[rectype, offset, 0L, 0L]
    BYTEORDER, header, /HTONL
    WRITEU, unit, header, data
  endforeach
  header=[6L,0L,0L,0L]
  BYTEORDER, header, /HTONL
  WRITEU, unit, header
  FREE_LUN, unit
  RESTORE, filename, /VERBOSE
end

pro SAVE_RESTORE_ERROR_OBJECT__DEFINE
  unused={SAVE_RESTORE_ERROR_OBJECT, payload:LONARR(65536L)}
end

function SAVE_RESTORE_SHORT_WRITE, ref, filename, compressed
  CATCH, error
  if error NE 0 then begin
    CATCH, /CANCEL
    return, !ERROR_STATE.MSG
  endif
  SAVE, ref, FILENAME=filename, COMPRESS=compressed
  return, ''
end

pro SAVE_RESTORE_ERROR_RUN
  filename=GETENV('GDL_SAVE_RESTORE_ERRORS_FILE')
  SAVE_RESTORE_METADATA_CHECK, filename
  ; A writer name longer than the metadata limit must not reuse the previous timestamp.
  old_user=GETENV('USER')
  SETENV, 'USER='+STRING(REPLICATE(65b, 2049L))
  for compressed=0,1 do begin
    payload=42L
    SAVE, payload, FILENAME=filename, COMPRESS=compressed
    payload=0
    RESTORE, filename, /VERBOSE
    if payload NE 42L then SAVE_RESTORE_ERRORS_FAIL, 'Variable lost after unreadable timestamp'
  endfor
  SETENV, 'USER='+old_user

  ; The child file-size limit forces a short write inside each heap loop.
  for objects=0,1 do begin
    if objects then begin
      ref=OBJ_NEW('SAVE_RESTORE_ERROR_OBJECT')
      unrelated=OBJ_NEW('SAVE_RESTORE_ERROR_OBJECT')
    endif else begin
      ref=PTR_NEW(LINDGEN(65536L))
      unrelated=PTR_NEW(17L)
    endelse
    for compressed=0,1 do begin
      before=[HEAP_REFCOUNT(ref), HEAP_REFCOUNT(unrelated)]
      text=SAVE_RESTORE_SHORT_WRITE(ref, filename, compressed)
      if STRPOS(text, 'Error writing numeric data.') LT 0 then $
        SAVE_RESTORE_ERRORS_FAIL, 'Expected a short heap write: '+text
      if ~ARRAY_EQUAL(before, [HEAP_REFCOUNT(ref), HEAP_REFCOUNT(unrelated)]) then $
        SAVE_RESTORE_ERRORS_FAIL, 'Failed SAVE changed heap reference counts'
    endfor
  endfor
  for kind=0,11 do begin
    case kind of
      0: begin
        ; A zero next-record offset raises an error while reading the header.
        data=[83b,82b,0b,4b, 0b,0b,0b,10b, BYTARR(12)]
        expected='error in pointers'
      end
      ; /ROUTINES with a non-scalar name fails after SAVE opens the file.
      1: expected='scalar'
      2: begin
        data=BYTE('NOPE')
        expected='not a valid save file'
      end
      3: begin
        ; A VERSION record with an invalid zlib payload.
        data=[83b,82b,0b,6b, 0b,0b,0b,14b, 0b,0b,0b,24b, BYTARR(12)]
        expected='fatal error when uncompressing data'
      end
      4: begin
        ; Fail after decompressing a record, while RESTORE still owns its buffer.
        payload=17L
        SAVE, payload, FILENAME=filename, /COMPRESS
        OPENR, unit, filename, /GET_LUN
        info=FSTAT(unit)
        data=BYTARR(info.size, /NOZERO)
        READU, unit, data
        FREE_LUN, unit
        next=LONG(data, 8, 1)
        BYTEORDER, next, /NTOHL
        data[next[0]+4:next[0]+11]=0b
        expected='error in pointers'
      end
      5: begin
        ; A compressed record pointing backwards must not request a huge buffer.
        payload=17L
        SAVE, payload, FILENAME=filename, /COMPRESS
        OPENR, unit, filename, /GET_LUN
        info=FSTAT(unit)
        data=BYTARR(info.size, /NOZERO)
        READU, unit, data
        FREE_LUN, unit
        next=LONG(data, 8, 1)
        BYTEORDER, next, /NTOHL
        data[next[0]+4:next[0]+7]=[0b,0b,0b,8b]
        expected='error in pointers'
      end
      6: begin
        ; A VERSION string declares three bytes but only one remains in the file.
        data=[83b,82b,0b,4b, 0b,0b,0b,14b, 0b,0b,0b,29b, BYTARR(8), $
              0b,0b,0b,9b, 0b,0b,0b,3b, 65b]
        expected='error reading file'
      end
      7: begin
        ; A huge forward offset must be rejected before allocating its payload.
        data=[83b,82b,0b,6b, 0b,0b,0b,14b, $
              255b,255b,255b,255b, 127b,255b,255b,255b, BYTARR(4)]
        expected='error in pointers'
      end
      8: begin
        ; The payload extends past EOF even though the requested size is small.
        data=[83b,82b,0b,6b, 0b,0b,0b,14b, 0b,0b,0b,32b, BYTARR(8)]
        expected='error in pointers'
      end
      9: begin
        ; A next-record offset at the start of the payload leaves no zlib data.
        data=[83b,82b,0b,6b, 0b,0b,0b,14b, 0b,0b,0b,20b, BYTARR(8)]
        expected='error in pointers'
      end
      10: begin
        ; Fail with one decoded variable queued and another allocated.
        first=LINDGEN(32)
        second=first+100L
        SAVE, first, second, FILENAME=filename
        OPENR, unit, filename, /GET_LUN
        info=FSTAT(unit)
        data=BYTARR(info.size, /NOZERO)
        READU, unit, data
        FREE_LUN, unit
        offset=4LL
        variables=0
        while offset+20 LT N_ELEMENTS(data) do begin
          header=LONG(data, offset, 4)
          BYTEORDER, header, /NTOHL
          next=ULONG64(ULONG(header[1]))+ISHFT(ULONG64(ULONG(header[2])), 32)
          if header[0] EQ 2 then begin
            variables++
            if variables EQ 2 then begin
              marker=next-4L*N_ELEMENTS(second)-4
              original=LONG(data, marker, 1)
              BYTEORDER, original, /NTOHL
              if original[0] NE 7 then SAVE_RESTORE_ERRORS_FAIL, 'Variable data marker not found'
              data[marker:marker+3]=0b
              break
            endif
          endif
          if next LE offset then break
          offset=next
        endwhile
        if variables NE 2 then SAVE_RESTORE_ERRORS_FAIL, 'Two variable records not found'
        expected='lost track in variable definition'
      end
      11: begin
        ; Reject a named structure with a conflicting field name.
        record={SAVE_RESTORE_ERROR_RECORD, A:PTR_NEW(1L)}
        SAVE, record, FILENAME=filename
        OPENR, unit, filename, /GET_LUN
        info=FSTAT(unit)
        data=BYTARR(info.size, /NOZERO)
        READU, unit, data
        FREE_LUN, unit
        matches=0
        for pos=0L, N_ELEMENTS(data)-8 do begin
          if ARRAY_EQUAL(data[pos:pos+7], [0b,0b,0b,1b,65b,0b,0b,0b]) then begin
            data[pos+4]=66b
            matches++
          endif
        endfor
        if matches NE 1 then SAVE_RESTORE_ERRORS_FAIL, 'Unique structure field name not found'
        expected='structure not restored due to conflict'
      end
    endcase
    if kind NE 1 then begin
      OPENW, unit, filename, /GET_LUN
      WRITEU, unit, data
      FREE_LUN, unit
    endif
    unused=PTR_VALID(PTR_NEW(), COUNT=before)
    for iteration=0,127 do begin
      text=SAVE_RESTORE_ERROR_MESSAGE(filename, kind)
      if STRPOS(STRLOWCASE(text), expected) LT 0 then $
        SAVE_RESTORE_ERRORS_FAIL, 'Unexpected error for kind '+STRTRIM(kind,2)+': '+text
    endfor
    unused=PTR_VALID(PTR_NEW(), COUNT=after)
    if after NE before then SAVE_RESTORE_ERRORS_FAIL, 'Failed RESTORE left heap entries'
    payload=[17L,-23L,31L]
    SAVE, payload, FILENAME=filename
    payload=0
    RESTORE, filename
    if ~ARRAY_EQUAL(payload, [17L,-23L,31L]) then SAVE_RESTORE_ERRORS_FAIL, 'Round trip after errors failed'
  endfor
  print, 'SAVE_RESTORE_ERRORS_OK'
end

function SAVE_RESTORE_ERROR_QUOTE, value
  quote="'"
  return, quote+STRJOIN(STRSPLIT(value, quote, /EXTRACT, /PRESERVE_NULL), $
                       quote+'"'+quote+'"'+quote)+quote
end

pro TEST_SAVE_RESTORE_ERRORS
  if STRLOWCASE(!VERSION.OS_FAMILY) NE 'unix' then EXIT, STATUS=77
  executable=GETENV('GDL_BUILD_EXECUTABLE')
  if executable EQ '' AND FILE_TEST('/proc/self/exe') then $
    executable=FILE_READLINK('/proc/self/exe')
  if executable EQ '' then begin
    MESSAGE, /CONTINUE, 'Set GDL_BUILD_EXECUTABLE to run file-descriptor checks'
    EXIT, STATUS=77
  endif
  errors=0
  stamp=STRTRIM(STRING(SYSTIME(1), FORMAT='(F24.6)'), 2)
  filename=FILEPATH('gdl-test-save-restore-errors-'+stamp+'.sav', /TMP)
  path=FILE_DIRNAME(ROUTINE_FILEPATH('TEST_SAVE_RESTORE_ERRORS'))+':'+GETENV('GDL_PATH')
  expression="RESOLVE_ROUTINE, 'test_save_restore_errors' & SAVE_RESTORE_ERROR_RUN"
  command='ulimit -c 0; ulimit -n 64 || exit 77; ulimit -f 128 || exit 77; '+ $
          'trap "" XFSZ || exit 77; env GDL_STARTUP= IDL_STARTUP= '+ $
          'GDL_PATH='+SAVE_RESTORE_ERROR_QUOTE(path)+' '+ $
          'GDL_SAVE_RESTORE_ERRORS_FILE='+SAVE_RESTORE_ERROR_QUOTE(filename)+' '+ $
          SAVE_RESTORE_ERROR_QUOTE(executable)+' -quiet -e '+ $
          SAVE_RESTORE_ERROR_QUOTE(expression)+'; exit $?'
  SPAWN, command, output, errout, /SH, EXIT_STATUS=status
  if FILE_TEST(filename) then FILE_DELETE, filename
  if status EQ 77 then EXIT, STATUS=77
  log=STRJOIN([output, errout], STRING(10b))
  lines=[output, errout]
  if TOTAL(STRPOS(lines, 'Save file written by ') GE 0) NE 1 OR $
     STRPOS(log, 'Save file written by @host,') LT 0 OR $
     TOTAL(STRPOS(lines, 'error in TIMESTAMP') GE 0) NE 2 then $
    ERRORS_ADD, errors, 'Incorrect RESTORE timestamp diagnostic or attribution'
  if status NE 0 OR STRPOS(log, 'SAVE_RESTORE_ERRORS_OK') LT 0 then begin
    ERRORS_ADD, errors, 'SAVE/RESTORE file-descriptor cleanup failed'
    print, log
  endif
  BANNER_FOR_TESTSUITE, 'TEST_SAVE_RESTORE_ERRORS', errors
  if errors GT 0 then EXIT, STATUS=1
end
