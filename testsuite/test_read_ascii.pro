;
; Script : test-read_ascii
;
function TEST_READ_ASCII_ERROR, filename, data_start=data_start
  CATCH, error
  if error ne 0 then begin
    CATCH, /cancel
    return, !ERROR_STATE.MSG
  endif
  data = READ_ASCII(filename, data_start=data_start, header=header)
  return, '<no error>'
end

pro TEST_READ_ASCII_FILES, errors
  stamp = STRTRIM(STRING(SYSTIME(1), format='(F24.6)'), 2)
  dir = FILEPATH('test_read_ascii_' + stamp, /tmp)
  FILE_MKDIR, dir
  file = dir + PATH_SEP() + 'input.txt'
  CATCH, error
  if error ne 0 then begin
    CATCH, /cancel
    ERRORS_ADD, errors, !ERROR_STATE.MSG
    FILE_DELETE, dir, /recursive
    return
  endif

  ; FILE_LINES reports the offending path for both failures.
  foreach name, [dir, file] do begin
    msg = TEST_READ_ASCII_ERROR(name)
    if STRPOS(msg, name) lt 0 then $
      ERRORS_ADD, errors, 'Expected an error naming ' + name + ', got ' + msg
  endforeach

  OPENW, unit, file, /get_lun
  FREE_LUN, unit
  count = -1L
  header = 'old header'
  data = READ_ASCII(file, count=count, header=header)
  if ~ARRAY_EQUAL(data, 0L) || count ne 0 || N_ELEMENTS(header) ne 0 then $
    ERRORS_ADD, errors, 'Expected no records or header for an empty file'
  msg = TEST_READ_ASCII_ERROR(file, data_start=1)
  if STRPOS(msg, 'DATA_START') lt 0 then $
    ERRORS_ADD, errors, 'Expected a DATA_START error for an empty file, got ' + msg

  ; Read a header and two records, the last without a newline.
  OPENW, unit, file, /get_lun
  WRITEU, unit, [BYTE('header'), 13b, 10b, BYTE('1 2'), 10b, BYTE('3 4')]
  FREE_LUN, unit
  data = READ_ASCII(file, data_start=1, count=count, header=header)
  CATCH, /cancel
  FILE_DELETE, dir, /recursive
  if count ne 2 || ~ARRAY_EQUAL(header, ['header']) || $
     ~ARRAY_EQUAL(data.field01, [[1, 2], [3, 4]]) then $
    ERRORS_ADD, errors, 'Incorrect header or records for an unterminated last line'
end

pro TEST_READ_ASCII, test=test, no_exit=no_exit
;
;; we need a way to know whether IDL or GDL is running...
DEFSYSV, '!gdl', exists=isGDL
errors = 0
if isGDL then TEST_READ_ASCII_FILES, errors
input = FILE_SEARCH_FOR_TESTSUITE('test-read_ascii.txt')
filename = (isGDL?'gdl':'idl'+strtrim(!version.release,1))+$
           '-test-read_ascii.txt'
JOURNAL, filename
;
;;------------------------------------------------------------------------------
;; IDL 6.0 hangs on this one
print
print, '1--'
goto, skip1
t = {version:1.0, fieldnames : strsplit('fa,fb,fc,fd,fe,ff',',', /extr), $
     fieldtypes : [7, 4, 7, 2, 1, 5], fieldgroups : [0, 1, 2, 3, 4, 5], $
     fieldcount: 6, fieldlocations:[0, 5, 9, 11, 14, 16], datastart:0, $
     delimiter:'', missingvalue:'NaN', commentsymbol:';'}
a = READ_ASCII(input, template=t, header=header, data_start=2, count=count)
help, header, count
help, a, /structure
print, a.fa, a.fb, a.fc, a.fd, a.fe, a.ff
skip1:

;;------------------------------------------------------------------------------

print
print, '2--'
t = {version:1.0, fieldnames : strsplit('fa,fb,fc,fd,fe,ff',',', /extr), $
     fieldtypes : [7, 4, 7, 2, 1, 5], fieldgroups : [0, 1, 2, 3, 4, 5], $
     fieldcount: 6, fieldlocations:[0, 5, 9, 11, 14, 16], datastart:0, $
     delimiter:'', missingvalue:!values.f_nan, commentsymbol:';'}
a = READ_ASCII(input, template=t, header=header, data_start=2, count=count)
help, count, header
for i=0, n_elements(header)-1 do print, header[i]

help, a, /structure
print, a.fa, a.fb, a.fc, a.fd, a.fe, a.ff

;;------------------------------------------------------------------------------

print
print, '3--'
t = {version:1.0, fieldnames : strsplit('fa,fb,fc,fd,fe,ff',',', /extr), $
     fieldtypes : [7, 4, 7, 2, 1, 5], fieldgroups : [0, 1, 2, 3, 4, 5], $
     fieldcount: 6, fieldlocations:[0, 5, 9, 11, 14, 16], datastart:0, $
     delimiter:'', missingvalue:-999, commentsymbol:';'}
a = READ_ASCII(input, template=t, header=header, data_start=2, count=count)
help, a, /structure
print, a.fa, a.fb, a.fc, a.fd, a.fe, a.ff

;;------------------------------------------------------------------------------

print
print, '4--'
;; IDL incorrectly prints 4.4000001 instead of 4.4000000
t = {version:1.0, fieldnames : strsplit('fa,fb,fc,fd,fe,ff',',', /extr), $
     fieldtypes : [7, 4, 7, 2, 1, 5], fieldgroups : [15, 1, 2, 1, 0, 1], $
     fieldcount: 6, fieldlocations:[0, 5, 9, 11, 14, 16], datastart:0, $
     delimiter:'', missingvalue:-999, commentsymbol:';'}
a = READ_ASCII(input, template=t, header=header, data_start=2, count=count)
help, a, /structure
print, a.fa, a.fb, a.fc, a.fe

;;------------------------------------------------------------------------------

print
print, '5--'
;; IDL bug: type of group "1" should be string
goto, skip2
t.fieldtypes  = [7 , 7, 7, 2, 1, 5]
a = READ_ASCII(input, template=t, header=header, data_start=2, count=count)
help, a, /structure
print, a.fa, a.fb, a.fc, a.fe
skip2:
;
;;------------------------------------------------------------------------------
;
if KEYWORD_SET(test) then STOP

JOURNAL
BANNER_FOR_TESTSUITE, 'TEST_READ_ASCII', errors
if errors gt 0 && ~KEYWORD_SET(no_exit) then EXIT, status=1
end
