;
; under GNU GPL v2 or later
; Alain C., Oct. 31 2019 @ JPL
;
; Basic test on SORT() after bug report #659
; https://github.com/gnudatalanguage/gdl/issues/659
; ---------------------------------
; 
; Modifications history :
;
; - 2019-10-31 : AC. Creation, from a suggestion of @maynardGK in #659
;                but the original WHERE() is remplace by a TOTAL()
;                (less side-effect expected TBC)
;
; - 2026-12-24 : signed integers and floating-point radix sort, issue #2380
;
; ---------------------------------
;
pro TEST_SORT_NELEMENTS, cumul_errors, nbps, test=test
;
nb_errors=0
;
array=RANDOMU(seed, nbps)
sort_array=array[SORT(array)]
;
nb_errors=TOTAL(sort_array[1:*] LT sort_array)
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_SORT_NELEMENTS', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_set(test) then STOP
;
end
;
; -------------------------------------------------
;
; The last radix pass must count negative values using the sign bit.
; On big-endian machines it used bit 7 of the low byte, which could
; move the start of the positive values too far left or right (#2380).
;
pro TEST_SORT_SIGNED, cumul_errors, test=test
;
nb_errors=0
types=[2, 3, 14]
;
for i=0, N_ELEMENTS(types)-1 do begin
  ; 3 negative values, 3 low bytes with the top bit set
  array=FIX([5, -3, 7, -1, 2, -9, 4, 1], type=types[i])
  if ~ARRAY_EQUAL(array[SORT(array)], [-9, -3, -1, 1, 2, 4, 5, 7]) then nb_errors++
  ; 3 and none
  array=FIX([5, -256, 7, -512, 2, -768, 4, 1], type=types[i])
  if ~ARRAY_EQUAL(array[SORT(array)], [-768, -512, -256, 1, 2, 4, 5, 7]) then nb_errors++
  ; 3 and 4
  array=FIX([5, -3, 200, 7, -1, 2, -9, 4], type=types[i])
  if ~ARRAY_EQUAL(array[SORT(array)], [-9, -3, -1, 2, 4, 5, 7, 200]) then nb_errors++
endfor
;
; SORT uses a different algorithm for FLOAT and DOUBLE. Force the radix
; path in GDL. Two values are negative and all four low bytes are zero.
if GDL_IDL_FL() EQ 'GDL' then begin
  array=[2.0, -1.0, 1.0, -2.0]
  expected=[3L, 1L, 2L, 0L]
  if ~ARRAY_EQUAL(CALL_FUNCTION('GDL_SORT', array, /RADIX), expected) then nb_errors++
  if ~ARRAY_EQUAL(CALL_FUNCTION('GDL_SORT', DOUBLE(array), /RADIX), expected) then nb_errors++
endif
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_SORT_SIGNED', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_set(test) then STOP
;
end
;
; -------------------------------------------------
;
pro TEST_SORT, no_exit=no_exit, test=test
;
TEST_SORT_NELEMENTS, cumul_errors, 50
TEST_SORT_NELEMENTS, cumul_errors, 90
TEST_SORT_NELEMENTS, cumul_errors, 110
TEST_SORT_NELEMENTS, cumul_errors, 180
TEST_SORT_NELEMENTS, cumul_errors, 280
TEST_SORT_NELEMENTS, cumul_errors, 990
TEST_SORT_NELEMENTS, cumul_errors, 1190
TEST_SORT_SIGNED, cumul_errors
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_SORT', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
