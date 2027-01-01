; READF and READS at the end of the input, READF after a text that is not a
; number, and READF of a number and a string.
;
; Writes the lines to a file and opens it.
;
function OPEN_LINES, filename, lines, line_end=line_end
if N_ELEMENTS(line_end) EQ 0 then line_end=STRING(10B)
OPENW, unit, filename, /get_lun
for i=0, N_ELEMENTS(lines)-1 do WRITEU, unit, BYTE(lines[i]+line_end)
FREE_LUN, unit
OPENR, unit, filename, /get_lun
return, unit
end
;
; Reads one or two variables. Returns which error READF or READS gives:
; 'end' of the input, 'conversion', 'other', or '' for no error.
; A string INPUT is read with READS, otherwise it is a unit.
;
function READ_ERROR, input, a, b
CATCH, error
if error NE 0 then begin
   CATCH, /cancel
   if STRPOS(!ERROR_STATE.msg, 'End of') GE 0 then return, 'end'
   if STRPOS(!ERROR_STATE.msg, 'conversion error') GE 0 then return, 'conversion'
   return, 'other'
endif
if SIZE(input, /type) EQ 7 then begin
   if N_PARAMS() EQ 3 then READS, input, a, b else READS, input, a
endif else begin
   if N_PARAMS() EQ 3 then READF, input, a, b else READF, input, a
endelse
return, ''
end
;
; The next READF has to return this line.
;
pro CHECK_NEXT_LINE, unit, expected, errors, text
line=''
if READ_ERROR(unit, line) NE '' then ERRORS_ADD, errors, 'No line after '+text $
else if line NE expected then ERRORS_ADD, errors, 'Wrong line after '+text+': '+line
FREE_LUN, unit
end
;
; -----------------------------------------------
; A string after the last line is an error and keeps its value.
;
pro TEST_READF_END, filename, cumul_errors
errors=0
;
unit=OPEN_LINES(filename, ['one','two'])
lines=REPLICATE('old', 4)
if READ_ERROR(unit, lines) NE 'end' then ERRORS_ADD, errors, 'Wrong error, array'
if ~ARRAY_EQUAL(lines, ['one','two','old','old']) then ERRORS_ADD, errors, 'Wrong array'
; The unit is still at its end.
line='old'
if READ_ERROR(unit, line) NE 'end' then ERRORS_ADD, errors, 'Wrong error, second READF'
if line NE 'old' then ERRORS_ADD, errors, 'Changed string'
FREE_LUN, unit
;
unit=OPEN_LINES(filename, 'one')
a='old'
b='old'
if READ_ERROR(unit, a, b) NE 'end' then ERRORS_ADD, errors, 'Wrong error, two strings'
if a NE 'one' or b NE 'old' then ERRORS_ADD, errors, 'Wrong strings'
FREE_LUN, unit
;
unit=OPEN_LINES(filename, '42')
row={n:0, s:'old'}
if READ_ERROR(unit, row) NE 'end' then ERRORS_ADD, errors, 'Wrong error, structure'
if row.n NE 42 or row.s NE 'old' then ERRORS_ADD, errors, 'Wrong structure'
FREE_LUN, unit
;
; The line of the number has no more text.
unit=OPEN_LINES(filename, '42')
number=0
b='old'
if READ_ERROR(unit, number, b) NE 'end' then ERRORS_ADD, errors, 'Wrong error, number and string'
if number NE 42 or b NE 'old' then ERRORS_ADD, errors, 'Wrong number or string'
FREE_LUN, unit
;
; Reading all lines is no error, also if the last one is empty.
unit=OPEN_LINES(filename, ['one','two',''])
lines=REPLICATE('old', 3)
if READ_ERROR(unit, lines) NE '' then ERRORS_ADD, errors, 'Error, all lines'
if ~ARRAY_EQUAL(lines, ['one','two','']) then ERRORS_ADD, errors, 'Wrong lines'
FREE_LUN, unit
;
; A compressed file. The message has its name.
OPENW, unit, filename, /get_lun, /compress
PRINTF, unit, 'one'
FREE_LUN, unit
OPENR, unit, filename, /get_lun, /compress
lines=REPLICATE('old', 2)
if READ_ERROR(unit, lines) NE 'end' then ERRORS_ADD, errors, 'Wrong error, compressed file'
if STRPOS(!ERROR_STATE.msg, FILE_BASENAME(filename)) LT 0 then ERRORS_ADD, errors, 'No file name in the message'
if ~ARRAY_EQUAL(lines, ['one','old']) then ERRORS_ADD, errors, 'Wrong lines, compressed file'
FREE_LUN, unit
;
BANNER_FOR_TESTSUITE, 'TEST_READF_END', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
;
pro TEST_READS_END, cumul_errors
errors=0
;
a='old'
b='old'
if READ_ERROR('one', a, b) NE 'end' then ERRORS_ADD, errors, 'Wrong error, two strings'
if a NE 'one' or b NE 'old' then ERRORS_ADD, errors, 'Wrong strings'
;
lines=REPLICATE('old', 3)
if READ_ERROR(['one','two'], lines) NE 'end' then ERRORS_ADD, errors, 'Wrong error, array'
if ~ARRAY_EQUAL(lines, ['one','two','old']) then ERRORS_ADD, errors, 'Wrong array'
;
number=0
b='old'
if READ_ERROR('42', number, b) NE 'end' then ERRORS_ADD, errors, 'Wrong error, number and string'
if number NE 42 or b NE 'old' then ERRORS_ADD, errors, 'Wrong number or string'
;
; An empty string is not the end.
a='old'
if READ_ERROR('', a) NE '' then ERRORS_ADD, errors, 'Error, empty string'
if a NE '' then ERRORS_ADD, errors, 'Wrong empty string'
;
BANNER_FOR_TESTSUITE, 'TEST_READS_END', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
; After a text that is not a number READF continues on the next line.
;
pro TEST_READF_NOT_A_NUMBER, filename, cumul_errors
errors=0
;
unit=OPEN_LINES(filename, ['x rest','next','end'])
number=0
if READ_ERROR(unit, number) NE 'conversion' then ERRORS_ADD, errors, 'Wrong error, number'
CHECK_NEXT_LINE, unit, 'next', errors, 'number'
;
unit=OPEN_LINES(filename, ['1 x','3 4','next'])
numbers=INTARR(2,2)
if READ_ERROR(unit, numbers) NE 'conversion' then ERRORS_ADD, errors, 'Wrong error, array'
if numbers[0] NE 1 then ERRORS_ADD, errors, 'Wrong number before the error'
CHECK_NEXT_LINE, unit, '3 4', errors, 'first line of an array'
;
unit=OPEN_LINES(filename, ['1 2','x 4','next','end'])
numbers=INTARR(2,2)
if READ_ERROR(unit, numbers) NE 'conversion' then ERRORS_ADD, errors, 'Wrong error, second line'
CHECK_NEXT_LINE, unit, 'next', errors, 'second line of an array'
;
unit=OPEN_LINES(filename, ['x','2','next'])
a=0
b=0
if READ_ERROR(unit, a, b) NE 'conversion' then ERRORS_ADD, errors, 'Wrong error, two numbers'
CHECK_NEXT_LINE, unit, '2', errors, 'first of two numbers'
;
unit=OPEN_LINES(filename, ['x 2 rest','next','end'])
row={a:0, b:0}
if READ_ERROR(unit, row) NE 'conversion' then ERRORS_ADD, errors, 'Wrong error, structure'
CHECK_NEXT_LINE, unit, 'next', errors, 'structure'
;
unit=OPEN_LINES(filename, ['1 x','next','end'])
row={a:0, b:0}
if READ_ERROR(unit, row) NE 'conversion' then ERRORS_ADD, errors, 'Wrong error, last field'
CHECK_NEXT_LINE, unit, 'next', errors, 'last field of a structure'
;
BANNER_FOR_TESTSUITE, 'TEST_READF_NOT_A_NUMBER', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
; After an error the numbers of the variable or field that could not be read
; are 0. The next variables and fields keep their values.
;
pro CHECK_VALUES, filename, lines, start, error, expected, errors
for how=0, 1 do begin
   text=(['READF','READS'])[how]+' of '+STRJOIN(lines, '/')
   result=start
   if how EQ 0 then begin
      unit=OPEN_LINES(filename, lines)
      found=READ_ERROR(unit, result)
      FREE_LUN, unit
   endif else found=READ_ERROR(lines, result)
   if found NE error then ERRORS_ADD, errors, 'Wrong error, '+text+': '+found
   if SIZE(start, /type) EQ 8 then begin
      for i=0, N_TAGS(expected)-1 do $
         if ~ARRAY_EQUAL(result.(i), expected.(i)) then $
            ERRORS_ADD, errors, 'Wrong field '+STRTRIM(i,2)+', '+text
   endif else if ~ARRAY_EQUAL(result, expected) then $
      ERRORS_ADD, errors, 'Wrong value, '+text
endfor
end
;
pro TEST_READF_VALUES, filename, cumul_errors
errors=0
nine=REPLICATE(9, 4)
;
; Not a number
CHECK_VALUES, filename, ['x','2'], 9, 'conversion', 0, errors
CHECK_VALUES, filename, ['x','2'], 9B, 'conversion', 0, errors
CHECK_VALUES, filename, ['x','2'], 9ULL, 'conversion', 0, errors
CHECK_VALUES, filename, ['x','2'], 9., 'conversion', 0, errors
CHECK_VALUES, filename, ['x','2'], 9D, 'conversion', 0, errors
CHECK_VALUES, filename, ['x','2'], COMPLEX(9,9), 'conversion', 0, errors
CHECK_VALUES, filename, ['1 x 3 4','5'], nine, 'conversion', [1,0,0,0], errors
CHECK_VALUES, filename, ['1 x 3 4','5'], FLOAT(nine), 'conversion', [1,0,0,0], errors
CHECK_VALUES, filename, ['1 x 3','4'], {a:9,b:9,c:9}, 'conversion', {a:1,b:0,c:9}, errors
CHECK_VALUES, filename, ['1 2 x 4','5'], {a:9,b:nine}, 'conversion', {a:1,b:[2,0,0,0]}, errors
CHECK_VALUES, filename, ['1 2 x 4','5'], REPLICATE({a:9,b:9},3), 'conversion', $
              {a:[1,0,9],b:[2,9,9]}, errors
;
; Not enough numbers
CHECK_VALUES, filename, '', 9, 'end', 0, errors
CHECK_VALUES, filename, '', 9., 'end', 0, errors
CHECK_VALUES, filename, '', COMPLEX(9,9), 'end', 0, errors
CHECK_VALUES, filename, ['1','2'], nine, 'end', [1,2,0,0], errors
CHECK_VALUES, filename, '1', {a:9,b:9}, 'end', {a:1,b:0}, errors
CHECK_VALUES, filename, '1 2', {a:9,b:nine}, 'end', {a:1,b:[2,0,0,0]}, errors
CHECK_VALUES, filename, '1 2 3', REPLICATE({a:9,b:9},3), 'end', {a:[1,3,9],b:[2,0,9]}, errors
CHECK_VALUES, filename, '(42)', {x:COMPLEX(9,9),s:'old'}, 'end', {x:COMPLEX(42),s:'old'}, errors
;
; The first of two variables
a=9
b=9
if READ_ERROR('x 2', a, b) NE 'conversion' then ERRORS_ADD, errors, 'Wrong error, first variable'
if a NE 0 or b NE 9 then ERRORS_ADD, errors, 'Wrong value, first variable'
;
BANNER_FOR_TESTSUITE, 'TEST_READF_VALUES', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
; A pointer or an object cannot be read. It must keep its value.
;
pro TEST_READF_REFERENCES, filename, cumul_errors
errors=0
;
p=PTR_NEW(42)
o=OBJ_NEW('IDL_Container')
type=['pointer','object','structure']
for how=0, 1 do for k=0, 2 do begin
   text=(['READF','READS'])[how]+' of a '+type[k]
   case k of
      0: value=p
      1: value=o
      2: value={n:9, p:p, o:o}
   endcase
   if how EQ 0 then input=OPEN_LINES(filename, '98765 4') else input='98765 4'
   if READ_ERROR(input, value) EQ '' then ERRORS_ADD, errors, 'No error, '+text
   if how EQ 0 then FREE_LUN, input
   case k of
      0: kept=value EQ p
      1: kept=value EQ o
      2: kept=value.n EQ 9 and value.p EQ p and value.o EQ o
   endcase
   if ~kept then ERRORS_ADD, errors, 'Wrong value, '+text
endfor
PTR_FREE, p
OBJ_DESTROY, o
;
BANNER_FOR_TESTSUITE, 'TEST_READF_REFERENCES', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
; A string after a number is the rest of its line, or the next line if there
; is no rest.
;
pro TEST_READF_NUMBER_STRING, filename, cumul_errors
errors=0
;
line_ends=[STRING(10B), STRING([13B,10B]), STRING(13B)]
name=['LF','CRLF','CR']
for i=0, 2 do begin
   unit=OPEN_LINES(filename, ['42','next','end'], line_end=line_ends[i])
   number=0
   text='old'
   if READ_ERROR(unit, number, text) NE '' then ERRORS_ADD, errors, 'Error, '+name[i]
   if number NE 42 or text NE 'next' then ERRORS_ADD, errors, 'Wrong string, '+name[i]
   CHECK_NEXT_LINE, unit, 'end', errors, 'number and string, '+name[i]
endfor
;
unit=OPEN_LINES(filename, ['42 rest','next'])
number=0
text='old'
if READ_ERROR(unit, number, text) NE '' then ERRORS_ADD, errors, 'Error, rest of the line'
if number NE 42 or text NE ' rest' then ERRORS_ADD, errors, 'Wrong rest of the line'
CHECK_NEXT_LINE, unit, 'next', errors, 'rest of the line'
;
; A blank is a rest too.
unit=OPEN_LINES(filename, ['42 ','next'])
number=0
text='old'
if READ_ERROR(unit, number, text) NE '' then ERRORS_ADD, errors, 'Error, blank'
if number NE 42 or text NE ' ' then ERRORS_ADD, errors, 'Wrong blank'
CHECK_NEXT_LINE, unit, 'next', errors, 'blank'
;
unit=OPEN_LINES(filename, ['1','2','next','end'])
numbers=INTARR(2)
text={s:'old'}
if READ_ERROR(unit, numbers, text) NE '' then ERRORS_ADD, errors, 'Error, array and structure'
if ~ARRAY_EQUAL(numbers, [1,2]) or text.s NE 'next' then ERRORS_ADD, errors, 'Wrong array or structure'
CHECK_NEXT_LINE, unit, 'end', errors, 'array and structure'
;
; The same with READS
number=0
text='old'
if READ_ERROR(['42','next'], number, text) NE '' then ERRORS_ADD, errors, 'Error, READS'
if number NE 42 or text NE 'next' then ERRORS_ADD, errors, 'Wrong string, READS'
if READ_ERROR(['42 rest','next'], number, text) NE '' then ERRORS_ADD, errors, 'Error, READS, rest'
if number NE 42 or text NE ' rest' then ERRORS_ADD, errors, 'Wrong rest, READS'
a=0
b=0
if READ_ERROR(['1','2'], a, b) NE '' then ERRORS_ADD, errors, 'Error, READS, two numbers'
if a NE 1 or b NE 2 then ERRORS_ADD, errors, 'Wrong numbers, READS'
;
BANNER_FOR_TESTSUITE, 'TEST_READF_NUMBER_STRING', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
;
pro TEST_READF_ERRORS, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_READF_ERRORS, help=help, test=test, no_exit=no_exit'
   return
endif
;
filename=FILEPATH('test_readf_errors_'+STRTRIM(RANDOMU(seed,/ulong),2), /tmp)
;
TEST_READF_END, filename, cumul_errors
TEST_READS_END, cumul_errors
TEST_READF_NOT_A_NUMBER, filename, cumul_errors
TEST_READF_VALUES, filename, cumul_errors
TEST_READF_REFERENCES, filename, cumul_errors
TEST_READF_NUMBER_STRING, filename, cumul_errors
;
FILE_DELETE, filename
;
BANNER_FOR_TESTSUITE, 'TEST_READF_ERRORS', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
if KEYWORD_SET(test) then STOP
;
end
