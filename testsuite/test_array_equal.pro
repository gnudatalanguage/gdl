
; --------------------------------------------
; Tests for DIFFERENT_LENGTHS keyword
;
pro TEST_ARRAY_EQUAL_DIFFERENT_LENGTHS, cumul_errors, $
                                      verbose=verbose, test=test, help=help
;
case_name='TEST_ARRAY_EQUAL_DIFFERENT_LENGTHS'
;
if KEYWORD_SET(help) then begin
   print, 'pro '+case_name+', cumul_errors, verbose=verbose, test=test, help=help'
   return
endif
;
nb_pbs=0
;
a=[1,2,3]
b=[1,2]
c=[1,9]
;
; Equal elements in the common part should return 1
;
if ARRAY_EQUAL(a,b,/DIFFERENT_LENGTHS) NE 1 then $
   ERRORS_ADD, nb_pbs, 'DIFFERENT_LENGTHS: equal common elements'
;
; Different elements in the common part should return 0
;
if ARRAY_EQUAL(a,c,/DIFFERENT_LENGTHS) NE 0 then $
   ERRORS_ADD, nb_pbs, 'DIFFERENT_LENGTHS: unequal common elements'
;
; Without the keyword, different lengths should return 0
;
if ARRAY_EQUAL(a,b) NE 0 then $
   ERRORS_ADD, nb_pbs, 'DIFFERENT_LENGTHS: default behaviour'
;
; Check when the second array is longer
;
if ARRAY_EQUAL(b,a,/DIFFERENT_LENGTHS) NE 1 then $
   ERRORS_ADD, nb_pbs, 'DIFFERENT_LENGTHS: reverse order'
;
; NOT_EQUAL with a matching element should return 0
;
if ARRAY_EQUAL(a,[4,2],/DIFFERENT_LENGTHS,/NOT_EQUAL) NE 0 then $
   ERRORS_ADD, nb_pbs, 'DIFFERENT_LENGTHS with NOT_EQUAL: matching element'
;
; NOT_EQUAL when no common elements match should return 1
;
if ARRAY_EQUAL(a,[4,5],/DIFFERENT_LENGTHS,/NOT_EQUAL) NE 1 then $
   ERRORS_ADD, nb_pbs, 'DIFFERENT_LENGTHS with NOT_EQUAL: no matching elements'
;
; Scalar versus longer array should preserve existing behaviour
;
if ARRAY_EQUAL(1,[1,1,1],/DIFFERENT_LENGTHS) NE 1 then $
   ERRORS_ADD, nb_pbs, 'DIFFERENT_LENGTHS: scalar versus array'
;
; Scalar versus longer array with different values
;
if ARRAY_EQUAL(1,[2,2,2],/DIFFERENT_LENGTHS) NE 0 then $
   ERRORS_ADD, nb_pbs, 'DIFFERENT_LENGTHS: scalar versus array mismatch'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, case_name, nb_pbs, /status
ERRORS_CUMUL, cumul_errors, nb_pbs
if KEYWORD_SET(test) then STOP
;
end
