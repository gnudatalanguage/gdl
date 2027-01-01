; READF and READS of texts that are not numbers.
; ON_IOERROR catches the error. Which complex numbers are accepted?
;
; Reads VALUE with READF from a file or with READS. Returns 1 if ON_IOERROR
; catches an error, and the line that follows after READF.
;
function CONVERSION_FAILS, how, filename, lines, value, next
fails=0
ON_IOERROR, failed
if how EQ 0 then begin
   OPENW, unit, filename, /get_lun
   for i=0, N_ELEMENTS(lines)-1 do PRINTF, unit, lines[i]
   FREE_LUN, unit
   OPENR, unit, filename, /get_lun
   READF, unit, value
endif else READS, lines, value
goto, done
failed: fails=1
done:
ON_IOERROR, null
if how EQ 0 then begin
   next=''
   READF, unit, next
   FREE_LUN, unit
endif
return, fails
end
;
; EXPECTED is not given if the conversion has to fail. The variable is 0 then.
;
pro CHECK_CONVERSION, filename, lines, start, next, errors, expected
for how=0, 1 do begin
   text=(['READF','READS'])[how]+' of '+STRJOIN(lines, '/')
   value=start
   fails=CONVERSION_FAILS(how, filename, lines, value, line)
   if fails NE (N_ELEMENTS(expected) EQ 0) then $
      ERRORS_ADD, errors, (fails ? 'Error, ' : 'No error, ')+text
   if N_ELEMENTS(expected) EQ 0 then wanted=0 else wanted=expected
   if ~ARRAY_EQUAL(value, wanted) then ERRORS_ADD, errors, 'Wrong value, '+text
   if how EQ 0 then if line NE next then $
      ERRORS_ADD, errors, 'Wrong line after '+text+': '+line
endfor
end
;
; -----------------------------------------------
;
pro TEST_READF_CONVERSION_NUMBER, filename, cumul_errors
errors=0
;
CHECK_CONVERSION, filename, ['x','next'], 9, 'next', errors
CHECK_CONVERSION, filename, ['x','next'], 9., 'next', errors
CHECK_CONVERSION, filename, ['x','next'], COMPLEX(9,9), 'next', errors
CHECK_CONVERSION, filename, ['42','next'], 9, 'next', errors, 42
;
; Structure
row={a:9}
fails=CONVERSION_FAILS(0, filename, ['x','next'], row, line)
if ~fails or row.a NE 0 or line NE 'next' then ERRORS_ADD, errors, 'Structure'
;
BANNER_FOR_TESTSUITE, 'TEST_READF_CONVERSION_NUMBER', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
;
pro TEST_READF_CONVERSION_COMPLEX, filename, cumul_errors
errors=0
c=COMPLEX(9,9)
;
; The first number is required. The second one can only be missing before ')'.
wrong=['(1,x)','(1 x)','(,2)','( ,2)','()','(1,,2)','((1,2))','(1,','(1','(']
for i=0, N_ELEMENTS(wrong)-1 do $
   CHECK_CONVERSION, filename, [wrong[i],'2)'], c, '2)', errors
;
right=['(1,2)','( 1 , 2 )','(1 2)','(1x,2)','(1,2x)','(1,2','(1,2,3)','(1,2)x']
for i=0, N_ELEMENTS(right)-1 do $
   CHECK_CONVERSION, filename, [right[i],'next'], c, 'next', errors, COMPLEX(1,2)
CHECK_CONVERSION, filename, ['(1-2)','next'], c, 'next', errors, COMPLEX(1,-2)
right=['(1,)','(1)','1','1x','1-2','1 2']
for i=0, N_ELEMENTS(right)-1 do $
   CHECK_CONVERSION, filename, [right[i],'next'], c, 'next', errors, COMPLEX(1)
;
; Arrays
expected=[COMPLEX(1,2),COMPLEX(3,4)]
CHECK_CONVERSION, filename, ['(1,2)(3,4)','next'], [c,c], 'next', errors, expected
CHECK_CONVERSION, filename, ['(1,2','(3,4)','next'], [c,c], 'next', errors, expected
CHECK_CONVERSION, filename, ['(1,x)','(3,4)'], [c,c], '(3,4)', errors
;
; A string after a complex number
row={c:c, s:'old'}
fails=CONVERSION_FAILS(0, filename, ['(1,2)','next','end'], row, line)
if fails or row.c NE COMPLEX(1,2) or row.s NE 'next' or line NE 'end' then $
   ERRORS_ADD, errors, 'Complex and string on the next line'
fails=CONVERSION_FAILS(0, filename, ['(1,2)x','next'], row, line)
if fails or row.c NE COMPLEX(1,2) or row.s NE 'x' or line NE 'next' then $
   ERRORS_ADD, errors, 'Complex and string on one line'
;
BANNER_FOR_TESTSUITE, 'TEST_READF_CONVERSION_COMPLEX', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
;
pro TEST_READF_CONVERSION, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_READF_CONVERSION, help=help, test=test, no_exit=no_exit'
   return
endif
;
filename=FILEPATH('test_readf_conversion_'+STRTRIM(RANDOMU(seed,/ulong),2), /tmp)
;
TEST_READF_CONVERSION_NUMBER, filename, cumul_errors
TEST_READF_CONVERSION_COMPLEX, filename, cumul_errors
;
FILE_DELETE, filename
;
BANNER_FOR_TESTSUITE, 'TEST_READF_CONVERSION', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
if KEYWORD_SET(test) then STOP
;
end
