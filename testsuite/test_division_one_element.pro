;
; Division of arrays with one element : a/b returned an undefined value
; for floating point types, and changed a (2026-12-21)
;
; ---------------------------------------------------------------
; Modifications history :
;
; - 2026-12-21 : dasergatskov. initial version
;
; ---------------------------------------------------------------
;
pro TEST_DIVISION_ONE_ELEMENT, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_DIVISION_ONE_ELEMENT, help=help, test=test, no_exit=no_exit'
   return
endif
;
errors=0
foreach type, [1,2,3,4,5,6,9,12,13,14,15] do begin
   a=FIX([6], type=type)
   b=FIX([3], type=type)
   c=a/b
   name=TYPENAME(a)
   if ~ARRAY_EQUAL(c, [2]) then ERRORS_ADD, errors, 'result for '+name
   if ~ARRAY_EQUAL(a, [6]) then ERRORS_ADD, errors, 'numerator changed for '+name
   if ~ARRAY_EQUAL(b, [3]) then ERRORS_ADD, errors, 'denominator changed for '+name
   if ~ARRAY_EQUAL(SIZE(c), SIZE(a)) then ERRORS_ADD, errors, 'type or size for '+name
endforeach
;
BANNER_FOR_TESTSUITE, 'TEST_DIVISION_ONE_ELEMENT', errors
if (errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
if KEYWORD_SET(test) then STOP
end
