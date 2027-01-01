; READF and READS of structures from lines with commas. A comma separates
; two numbers, like a blank. A string after a number starts with the comma.
;
; Reads the structure with READF from a file and with READS, and compares its
; fields with those of EXPECTED. After READF the next line has to be NEXT.
;
pro CHECK_STRUCT, filename, lines, start, expected, next, errors
OPENW, unit, filename, /get_lun
for i=0, N_ELEMENTS(lines)-1 do PRINTF, unit, lines[i]
FREE_LUN, unit
;
for how=0, 1 do begin
   text=(['READF','READS'])[how]+' of '+lines[0]
   result=start
   if how EQ 0 then begin
      OPENR, unit, filename, /get_lun
      READF, unit, result
      line=''
      READF, unit, line
      FREE_LUN, unit
      if line NE next then ERRORS_ADD, errors, 'Wrong line after '+text+': '+line
   endif else READS, lines, result
   for i=0, N_TAGS(expected)-1 do $
      if ~ARRAY_EQUAL(result.(i), expected.(i)) then $
         ERRORS_ADD, errors, text+': wrong field '+STRTRIM(i,2)
endfor
end
;
; -----------------------------------------------
;
pro TEST_READF_STRUCT_NUMBERS, filename, cumul_errors
errors=0
ab={a:0, b:0}
expected={a:1, b:2}
;
CHECK_STRUCT, filename, ['1,2','3,4'], ab, expected, '3,4', errors
CHECK_STRUCT, filename, ['1, 2','3, 4'], ab, expected, '3, 4', errors
CHECK_STRUCT, filename, ['1 ,2','3 ,4'], ab, expected, '3 ,4', errors
CHECK_STRUCT, filename, ['1,2,3','4'], ab, expected, '4', errors
CHECK_STRUCT, filename, ['1,,2','3'], ab, expected, '3', errors
CHECK_STRUCT, filename, [',1,2','3'], ab, expected, '3', errors
CHECK_STRUCT, filename, ['1,','2,','end'], ab, expected, 'end', errors
CHECK_STRUCT, filename, ['1.5,2.5','3'], {a:0., b:0d}, {a:1.5, b:2.5d}, '3', errors
CHECK_STRUCT, filename, ['1,2,3','4'], {a:0, b:INTARR(2)}, {a:1, b:[2,3]}, '4', errors
CHECK_STRUCT, filename, ['1,2','3,4','end'], REPLICATE(ab,2), {a:[1,3], b:[2,4]}, 'end', errors
;
BANNER_FOR_TESTSUITE, 'TEST_READF_STRUCT_NUMBERS', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
;
pro TEST_READF_STRUCT_COMPLEX, filename, cumul_errors
errors=0
c=COMPLEX(1,2)
;
CHECK_STRUCT, filename, ['(1,2)','next'], {c:COMPLEX(0)}, {c:c}, 'next', errors
CHECK_STRUCT, filename, ['(1,2),3','next'], {c:COMPLEX(0), n:0}, {c:c, n:3}, 'next', errors
CHECK_STRUCT, filename, ['(1,2),(3,4)','next'], {c:COMPLEX(0), d:DCOMPLEX(0)}, $
              {c:c, d:DCOMPLEX(3,4)}, 'next', errors
CHECK_STRUCT, filename, ['(1 2) (3 4)','next'], {c:COMPLEX(0), d:COMPLEX(0)}, $
              {c:c, d:COMPLEX(3,4)}, 'next', errors
CHECK_STRUCT, filename, ['1,2','next'], {c:COMPLEX(0), d:COMPLEX(0)}, $
              {c:COMPLEX(1), d:COMPLEX(2)}, 'next', errors
;
BANNER_FOR_TESTSUITE, 'TEST_READF_STRUCT_COMPLEX', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
;
pro TEST_READF_STRUCT_STRING, filename, cumul_errors
errors=0
ns={n:0, s:''}
;
CHECK_STRUCT, filename, ['42,name','next'], ns, {n:42, s:',name'}, 'next', errors
CHECK_STRUCT, filename, ['42, name','next'], ns, {n:42, s:', name'}, 'next', errors
CHECK_STRUCT, filename, ['42,','next'], ns, {n:42, s:','}, 'next', errors
CHECK_STRUCT, filename, ['42 name','next'], ns, {n:42, s:' name'}, 'next', errors
CHECK_STRUCT, filename, ['1,2,name','next'], {a:0, b:0, s:''}, $
              {a:1, b:2, s:',name'}, 'next', errors
CHECK_STRUCT, filename, ['name,42','7','end'], {s:'', n:0}, $
              {s:'name,42', n:7}, 'end', errors
;
BANNER_FOR_TESTSUITE, 'TEST_READF_STRUCT_STRING', errors, /status
ERRORS_CUMUL, cumul_errors, errors
end
;
; -----------------------------------------------
;
pro TEST_READF_STRUCT, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_READF_STRUCT, help=help, test=test, no_exit=no_exit'
   return
endif
;
filename=FILEPATH('test_readf_struct_'+STRTRIM(RANDOMU(seed,/ulong),2), /tmp)
;
TEST_READF_STRUCT_NUMBERS, filename, cumul_errors
TEST_READF_STRUCT_COMPLEX, filename, cumul_errors
TEST_READF_STRUCT_STRING, filename, cumul_errors
;
FILE_DELETE, filename
;
BANNER_FOR_TESTSUITE, 'TEST_READF_STRUCT', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
if KEYWORD_SET(test) then STOP
;
end
