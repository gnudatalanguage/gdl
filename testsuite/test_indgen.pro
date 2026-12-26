;
; Testing *INDGEN family with keywords
;
; Note by AC 2026 : Yes, some tests seems to be "trivial" but
; experience shows even very basic/stupid test may help
; to trigger and locate a regression
;
; ----------------------------------------------------
; Modifications history :
;
; 2018-Jun-15 : AC: some rewriting
; 2026-Dec-07 : AC:
;   1. was not working when not in testsuite dir.
;   2. RANDOM was not the good one ... test was KO on IDL and in FL
;
; ----------------------------------------------------
;
pro TEST_INDGEN_BY_NAME, cumul_errors, test=test
;
nerr=0
;
;; Type specialised functions 
;
if TYPENAME(BINDGEN(5)) ne "BYTE" then ERRORS_ADD, nerr, 'BINDGEN does not yield a BYTE array'
if TYPENAME(CINDGEN(5)) ne "COMPLEX" then ERRORS_ADD, nerr, 'CINDGEN does not yield a COMPLEX array'
if TYPENAME(DCINDGEN(5)) ne "DCOMPLEX" then ERRORS_ADD, nerr, 'DCINDGEN does not yield a DCOMPLEX array'
if TYPENAME(DINDGEN(5)) ne "DOUBLE" then ERRORS_ADD, nerr, 'DINDGEN does not yield a DOUBLE array'
if TYPENAME(FINDGEN(5)) ne "FLOAT" then ERRORS_ADD, nerr, 'FINDGEN does not yield a FLOAT array'
if TYPENAME(INDGEN(5)) ne "INT" then ERRORS_ADD, nerr, 'INDGEN does not yield an INT array'
if TYPENAME(LINDGEN(5)) ne "LONG" then ERRORS_ADD, nerr, 'LINDGEN does not yield a LONG array'
if TYPENAME(L64INDGEN(5)) ne "LONG64" then ERRORS_ADD, nerr, 'L64INDGEN does not yield a LONG64 array'
if TYPENAME(SINDGEN(5)) ne "STRING" then ERRORS_ADD, nerr, 'SINDGEN does not yield a STRING array'
if TYPENAME(UINDGEN(5)) ne "UINT" then ERRORS_ADD, nerr, 'UINDGEN does not yield an UINT array'
if TYPENAME(ULINDGEN(5)) ne "ULONG" then ERRORS_ADD, nerr, 'ULINDGEN does not yield an ULONG array'
if TYPENAME(UL64INDGEN(5)) ne "ULONG64" then ERRORS_ADD, nerr, 'UL64INDGEN does not yield an ULONG64 array'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_BY_NAME', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_BY_KEYWORD, cumul_errors, test=test
;
nerr=0
;
;; INDGEN with explicit type keywords
;;
if TYPENAME(INDGEN(5, /BYTE)) ne "BYTE" then ERRORS_ADD, nerr, 'INDGEN(/BYTE) does not yield a BYTE array'
if TYPENAME(INDGEN(5, /COMPLEX)) ne "COMPLEX" then ERRORS_ADD, nerr, 'INDGEN(/COMPLEX) does not yield a COMPLEX array'
if TYPENAME(INDGEN(5, /DCOMPLEX)) ne "DCOMPLEX" then ERRORS_ADD, nerr, 'INDGEN(/DCOMPLEX) does not yield a DCOMPLEX array'
if TYPENAME(INDGEN(5, /DOUBLE)) ne "DOUBLE" then ERRORS_ADD, nerr, 'INDGEN(/DOUBLE) does not yield a DOUBLE array'
if TYPENAME(INDGEN(5, /FLOAT)) ne "FLOAT" then ERRORS_ADD, nerr, 'INDGEN(/FLOAT) does not yield a FLOAT array'
if TYPENAME(INDGEN(5, /L64)) ne "LONG64" then ERRORS_ADD, nerr, 'INDGEN(/L64) does not yield a LONG64 array'
if TYPENAME(INDGEN(5, /LONG)) ne "LONG" then ERRORS_ADD, nerr, 'INDGEN(/LONG) does not yield a LONG array'
if TYPENAME(INDGEN(5, /STRING)) ne "STRING" then ERRORS_ADD, nerr, 'INDGEN(/STRING) does not yield a STRING array'
if TYPENAME(INDGEN(5, /UINT)) ne "UINT" then ERRORS_ADD, nerr, 'INDGEN(/UINT) does not yield an UINT array'
if TYPENAME(INDGEN(5, /UL64)) ne "ULONG64" then ERRORS_ADD, nerr, 'INDGEN(/UL64) does not yield an ULONG64 array'
if TYPENAME(INDGEN(5, /ULONG)) ne "ULONG" then ERRORS_ADD, nerr, 'INDGEN(/ULONG) does not yield an ULONG array'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_BY_KEYWORD', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_N_ELEMENTS, cumul_errors, test=test
;;
nerr=0
;
;; Check correct number of elements in 1-dimensional arrays
;;
if SIZE(BINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'BINDGEN(5) does not yield a 5-element array'
if SIZE(CINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'CINDGEN(5) does not yield a 5-element array'
if SIZE(DCINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'DCINDGEN(5) does not yield a 5-element array'
if SIZE(DINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'DINDGEN(5) does not yield a 5-element array'
if SIZE(FINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'FINDGEN(5) does not yield a 5-element array'
if SIZE(INDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'INDGEN(5) does not yield a 5-element array'
if SIZE(LINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'LINDGEN(5) does not yield a 5-element array'
if SIZE(L64INDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'L64INDGEN(5) does not yield a 5-element array'
if SIZE(SINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'SINDGEN(5) does not yield a 5-element array'
if SIZE(UINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'UINDGEN(5) does not yield a 5-element array'
if SIZE(ULINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'ULINDGEN(5) does not yield a 5-element array'
if SIZE(UL64INDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'UL64INDGEN(5) does not yield a 5-element array'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_N_ELEMENTS', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_INCREMENT, cumul_errors, test=test
;
nerr=0
;
;; Various IDL 8.2.1 START and IDL 8.3 INCREMENT tests
;;
if not ARRAY_EQUAL(INDGEN(6, start=5, increment=0.5), [5,5,6,6,7,7]) then ERRORS_ADD, nerr, 'INDGEN(START=5, INCREMENT=0.5) yields wrong result' 
if not ARRAY_EQUAL(FINDGEN(6, start=5, increment=0.5), [5.0,5.5,6.0,6.5,7.0,7.5]) then ERRORS_ADD, nerr, 'FINDGEN(START=5, INCREMENT=0.5) yields wrong result'
if not ARRAY_EQUAL(BINDGEN(6, start=5, increment=4), [5,9,13,17,21,25]) then ERRORS_ADD, nerr, 'BINDGEN(START=5, INCREMENT=4) yields wrong result'
if not ARRAY_EQUAL(UINDGEN(2, start=2018), [2018, 2019]) then ERRORS_ADD, nerr, 'UINDGEN(START=2018) yields wrong result'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_INCREMENT', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end

; Positive LONG64 overflow in SINDGEN produced LONG64_MIN on x86_64 IDL
; and LONG64_MAX on arm64 IDL. GDL always uses LONG64_MIN.
function TEST_INDGEN_OVERFLOW_FIELD, field, is_gdl
return, field eq STRING(-9223372036854775807LL-1LL) || $
        (~is_gdl && field eq STRING(9223372036854775807LL))
end

pro TEST_INDGEN_PRECISION, cumul_errors
nerr = 0
is_gdl = GDL_IDL_FL() eq 'GDL'
saved_cpu = !CPU
saved_except = !EXCEPT
!EXCEPT = 0
foreach threads, [1, 4] do begin
   CPU, TPOOL_NTHREADS=threads, TPOOL_MIN_ELTS=1, TPOOL_MAX_ELTS=0

   ; The IDL result matches rounding the sum to DOUBLE before integer conversion.
   flags = CHECK_MATH()
   a = INDGEN(2, start=0.3d, increment=0.7d)
   flags = CHECK_MATH()
   if ~ARRAY_EQUAL(a, [0,1]) || flags ne 0 then ERRORS_ADD, nerr, 'INDGEN(2, 0.3d + i*0.7d)'
   top = 18446744073709551615ULL
   min64 = -9223372036854775807LL-1LL
   a = L64INDGEN(2, start=-18446744073709551616d, increment=top)
   flags = CHECK_MATH()
   if ~ARRAY_EQUAL(a, [min64,0LL]) || flags ne 128 then $
      ERRORS_ADD, nerr, 'L64INDGEN must report -2^64 as invalid and then cancel to zero'
   a = SINDGEN(1, start=top)
   flags = CHECK_MATH()
   if ~TEST_INDGEN_OVERFLOW_FIELD(a[0], is_gdl) || flags ne 128 then $
      ERRORS_ADD, nerr, 'SINDGEN field and invalid flag at 2^64'

   ; With infinite INCREMENT, IDL returned NaN and set the invalid flag even for one element.
   inf = !VALUES.D_INFINITY
   a = DINDGEN(1, start=7d, increment=inf)
   flags = CHECK_MATH()
   if ~FINITE(a[0], /NAN) || flags ne 128 then ERRORS_ADD, nerr, 'DINDGEN singleton ignored infinite INCREMENT'
   a = DINDGEN(2, start=7d, increment=inf)
   flags = CHECK_MATH()
   if ~FINITE(a[0], /NAN) || a[1] ne inf || flags ne 128 then ERRORS_ADD, nerr, 'DINDGEN infinite INCREMENT'
   negzero = DOUBLE(min64, 0)
   a = DINDGEN(1, start=negzero, increment=-1d)
   if LONG64(a, 0) ne min64 then ERRORS_ADD, nerr, 'DINDGEN singleton lost negative zero'
   a = [7d:7d:inf]
   flags = CHECK_MATH()
   if N_ELEMENTS(a) ne 1 || ~FINITE(a[0], /NAN) || flags ne 128 then ERRORS_ADD, nerr, 'Inline infinite stride'
   x = 4294967296d
   a = BINDGEN(2, start=x)
   flags = CHECK_MATH()
   if ~ARRAY_EQUAL(a, [0B,1B]) || flags ne 0 then ERRORS_ADD, nerr, 'BINDGEN whole stride at 2^32'
   a = BINDGEN(3, start=x, increment=0.5d)
   flags = CHECK_MATH()
   ; IDL on arm64 returned 255 for each overflowing BYTE.
   if flags ne 128 || (~ARRAY_EQUAL(a, [0B,0B,0B]) && (is_gdl || ~ARRAY_EQUAL(a, [255B,255B,255B]))) then $
      ERRORS_ADD, nerr, 'BINDGEN fractional stride at 2^32'
   a = BINDGEN(2, start=x+0.5d)
   flags = CHECK_MATH()
   if ~ARRAY_EQUAL(a, [0B,1B]) || flags ne 0 then ERRORS_ADD, nerr, 'BINDGEN fractional START and whole stride'
   ; With START=-0.5 and INCREMENT=1, IDL returned 1 for the second LINDGEN
   ; element and formatted 0 for the second SINDGEN element.
   if ~ARRAY_EQUAL(LINDGEN(4, start=-0.5d, increment=1d), [0L,1L,2L,3L]) then $
      ERRORS_ADD, nerr, 'LINDGEN fractional START crossing zero'
   if ~ARRAY_EQUAL(SINDGEN(4, start=-0.5d, increment=1d), STRING([0L,0L,1L,2L])) then $
      ERRORS_ADD, nerr, 'SINDGEN fractional START crossing zero'
   if ~ARRAY_EQUAL(SINDGEN(2, start=-0.5d, increment=2147483648d), STRING([0LL,2147483647LL])) || $
      ~ARRAY_EQUAL(SINDGEN(2, start=0.5d, increment=-2147483649d), STRING([0LL,-2147483648LL])) then $
      ERRORS_ADD, nerr, 'SINDGEN fractional START at the LONG limits'
   base = 9007199254740992LL
   if ~ARRAY_EQUAL(SINDGEN(3, start=DOUBLE(base)), STRING(base + [0LL,0LL,2LL])) then $
      ERRORS_ADD, nerr, 'SINDGEN rounds each DOUBLE coordinate above 2^53'
   if ~ARRAY_EQUAL(SINDGEN(2, start=2147483646d), STRING([2147483646LL,2147483647LL])) || $
      ~ARRAY_EQUAL(SINDGEN(1, increment=2147483648d), STRING([0LL])) || $
      ~ARRAY_EQUAL(SINDGEN(1, start=2147483647.5d, increment=0d), STRING([2147483647L])) || $
      ~ARRAY_EQUAL(SINDGEN(1, start=-2147483648.5d, increment=0d), STRING([-2147483648LL])) then $
      ERRORS_ADD, nerr, 'SINDGEN field width at the LONG limits'
   ; IDL returned a 22-column string here. The one-past sum
   ; rounds to exactly -2^31.
   first = 2147483648d - 2d^(-22)
   a = SINDGEN(1, start=first, increment=-4294967296d)
   if ~ARRAY_EQUAL(a, STRING([2147483647LL])) then $
      ERRORS_ADD, nerr, 'SINDGEN field width at the rounded lower endpoint'
   ; IDL reported INVALID for the singleton and both INVALID and OVERFLOW for two elements.
   flags = CHECK_MATH()
   a = SINDGEN(1, start=0d, increment=1d308)
   flags = CHECK_MATH()
   if ~ARRAY_EQUAL(a, STRING([0LL])) || flags ne 128 then $
      ERRORS_ADD, nerr, 'SINDGEN singleton width probe did not raise invalid'
   a = SINDGEN(2, start=0d, increment=1d308)
   flags = CHECK_MATH()
   if a[0] ne STRING(0LL) || ~TEST_INDGEN_OVERFLOW_FIELD(a[1], is_gdl) || flags ne 192 then $
      ERRORS_ADD, nerr, 'SINDGEN one-past overflow missing from CHECK_MATH'
   ; The widths and flags observed in IDL are consistent with using operand
   ; magnitudes even for opposite signs. Check the 32-bit and 64-bit boundaries.
   origins = [0.75d,-0.75d,0.5d,-1d,-1d,0.75d,-0.75d,0.5d,0d]
   strides = [-0.5d,0.5d,-0.375d,0d,0.25d,0.125d,-0.125d,-1.25d,0.5d]
   counts = [1,1,3,1,1,2,2,1,1]
   foreach bits, [31,63] do begin
      lim = 2d^bits
      for j=0,N_ELEMENTS(counts)-1 do begin
         first = lim * origins[j]
         stride = lim * strides[j]
         flags = CHECK_MATH()
         a = SINDGEN(counts[j], start=first, increment=stride)
         flags = CHECK_MATH()
         inside = j eq N_ELEMENTS(counts)-1
         width = (bits eq 31 && inside) ? 12 : 22
         expected_flags = (bits eq 63 && ~inside) ? 128 : 0
         if STRLEN(a[0]) ne width || flags ne expected_flags then $
            ERRORS_ADD, nerr, 'SINDGEN width or flags at 2^'+STRTRIM(bits,2)+', case '+STRTRIM(j,2)
      endfor
   endforeach
   if ~ARRAY_EQUAL(L64INDGEN(2, start=-0.5d, increment=2147483648d), [0LL,2147483648LL]) then $
      ERRORS_ADD, nerr, 'L64INDGEN fractional START and stride of 2^31'
   flags = CHECK_MATH()
   a = SINDGEN(2, start=9223372036854773760d, increment=4096d)
   flags = CHECK_MATH()
   if a[0] ne STRING(9223372036854773760LL) || ~TEST_INDGEN_OVERFLOW_FIELD(a[1], is_gdl) || flags ne 128 then $
      ERRORS_ADD, nerr, 'SINDGEN must format the LONG64 invalid sentinel'
   a = L64INDGEN(3, start=9223372036854773760d, increment=2048d)
   flags = CHECK_MATH()
   if ~ARRAY_EQUAL(a, [9223372036854773760LL,min64,min64+2048LL]) || flags ne 0 then $
      ERRORS_ADD, nerr, 'L64INDGEN whole stride across 2^63'

   ; Distinguish three operations: rounding the keywords, multiplying, and adding.
   mid = 1.0d0 + 2.0d0^(-24)
   tiny = 2.0d0^(-60)
   if ~ARRAY_EQUAL(FINDGEN(2, start=mid, increment=tiny), [1.,1.]) then $
      ERRORS_ADD, nerr, 'FINDGEN must round its operands to FLOAT'
   foreach kind, [4,6] do begin
      a = INDGEN(11, type=kind, start=-1., increment=0.1)
      if a[10] ne 0 then ERRORS_ADD, nerr, 'FLOAT product was fused with START'
   endforeach
   foreach kind, [5,9] do begin
      a = INDGEN(4, type=kind, start=-3.000000000000001d, increment=1.0000000000000002d)
      if a[3] ne 0 then ERRORS_ADD, nerr, 'DOUBLE product was fused with START'
   endforeach
   flags = CHECK_MATH()
   a = FINDGEN(5, increment=2e38)
   flags = CHECK_MATH()
   if a[-1] ne !VALUES.F_INFINITY || flags ne 64 then $
      ERRORS_ADD, nerr, 'FINDGEN overflow must be visible on the calling thread'
   ; The rounded DOUBLE product leaves 1 after addition. Fusing truncates to 0.
   a = LINDGEN(4, start=-2.000000000000001d, increment=1.0000000000000002d)
   if a[3] ne 1 then ERRORS_ADD, nerr, 'LINDGEN product was fused with START'
endforeach
!EXCEPT = saved_except
CPU, RESTORE=saved_cpu
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_PRECISION', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
end

pro TEST_INDGEN_GRID, nerr, first, step, types
values = DINDGEN(4097, start=first, increment=step)
foreach type, types do begin
   flags = CHECK_MATH()
   expected = FIX(values, type=type)
   expected_flags = CHECK_MATH() and 128
   actual = INDGEN(4097, type=type, start=first, increment=step)
   flags = CHECK_MATH() and 128
   if ~ARRAY_EQUAL(actual, expected) || flags ne expected_flags then $
      ERRORS_ADD, nerr, 'INDGEN values or invalid flag differ from FIX for '+TYPENAME(actual)
endforeach
end

pro TEST_INDGEN_CONVERSIONS, cumul_errors
nerr = 0
is_gdl = GDL_IDL_FL() eq 'GDL'
types = [1,2,12,3,13,14,15]
saved_cpu = !CPU
saved_except = !EXCEPT
!EXCEPT = 0
foreach threads, [1, 4] do begin
   CPU, TPOOL_NTHREADS=threads, TPOOL_MIN_ELTS=1, TPOOL_MAX_ELTS=0
   ; An integer stride narrows integer values to the output type and can wrap.
   base = 4294967296LL
   grid = base - 2048LL + 2LL * L64INDGEN(4097)
   foreach type, types do begin
      flags = CHECK_MATH()
      actual = INDGEN(4097, start=base-2048LL, increment=2d, type=type)
      flags = CHECK_MATH()
      if ~ARRAY_EQUAL(actual, FIX(grid, type=type)) || flags ne 0 then $
         ERRORS_ADD, nerr, 'Whole stride at 2^32 for '+TYPENAME(actual)
   endforeach
   ; Exercise both halves of the unsigned word, including a grid that straddles
   ; the signed limit. An unused SIMD conversion can still set CHECK_MATH.
   foreach type, [13,15] do begin
      half = type eq 13 ? 2d^31 : 2d^63
      foreach origin, [half-1024d, half*1.125d] do begin
         foreach direction, [-1d,1d] do begin
            step = direction * 0.75d
            expected = FIX(DINDGEN(8193, start=origin, increment=step), type=type)
            flags = CHECK_MATH()
            actual = INDGEN(8193, start=origin, increment=step, type=type)
            flags = CHECK_MATH()
            ; IDL 8.8 sets INVALID for ULONG64 above the signed limit
            ; even when all values agree. GDL must report no flags.
            flags_ok = flags eq 0 || (~is_gdl && type eq 15 && flags eq 128)
            if ~ARRAY_EQUAL(actual, expected) || ~flags_ok then $
               ERRORS_ADD, nerr, 'Unsigned fractional stride at the signed limit for '+TYPENAME(actual)
         endforeach
      endforeach
   endforeach
   ; IDL on arm64 disagrees with FIX on the ULONG flag at 2^31, on
   ; narrowing via LONG near 2^32, and on negative ULONG/ULONG64 values.
   ; Exercise the full set of output types in GDL.
   TEST_INDGEN_GRID, nerr, 2d^31-2048d, 0.5d, (is_gdl ? types : [1,2,12,3,14,15])
   TEST_INDGEN_GRID, nerr, 2d^32-2048d, 0.5d, (is_gdl ? types : [13,14,15])
   if is_gdl then begin
      ; IDL can generate different integers from FIX(DINDGEN(...))
      ; when START is outside LONG64 or non-finite.
      TEST_INDGEN_GRID, nerr, 1d20, -1d20, types
      TEST_INDGEN_GRID, nerr, 2d^64, -2048d, types
   endif
   TEST_INDGEN_GRID, nerr, -1.75d, 0.5d, (is_gdl ? types : [1,2,12,3,14])
   if is_gdl then begin
      TEST_INDGEN_GRID, nerr, !VALUES.D_NAN, 1d, types
      TEST_INDGEN_GRID, nerr, !VALUES.D_INFINITY, 1d, types
   endif
endforeach
!EXCEPT = saved_except
CPU, RESTORE=saved_cpu
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_CONVERSIONS', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
end

; IDL on x86_64 and arm64 agrees on the length and INVALID flag but
; returns different integers after a LONG64 overflow. Check GDL's values.
function TEST_INDGEN_OVERFLOW_RANGE, actual, expected, flags, is_gdl
if flags ne 128 || N_ELEMENTS(actual) ne N_ELEMENTS(expected) then return, 0
return, ~is_gdl || ARRAY_EQUAL(actual, expected)
end

function TEST_INDGEN_WRONG_STRIDE, first, last, step
CATCH, error
if error ne 0 then begin
   CATCH, /cancel
   return, 1
endif
unused = [first:last:step]
return, 0
end

;
; --------------------------------------------------
;
pro TEST_INDGEN_INLINE, cumul_errors, test=test
;
nerr=0
is_gdl = GDL_IDL_FL() eq 'GDL'
CATCH, error
if error ne 0 then begin
   CATCH, /cancel
   ERRORS_ADD, nerr, !ERROR_STATE.MSG
   ERRORS_CUMUL, cumul_errors, nerr
   return
endif
; Both endpoints were checked in IDL for GDL issue #290.
if ~ARRAY_EQUAL([0:0.4:0.1], FINDGEN(5, increment=0.1)) || $
   ~ARRAY_EQUAL([0:0.5:0.1], FINDGEN(6, increment=0.1)) then $
   ERRORS_ADD, nerr, 'FLOAT decimal endpoints at 0.4 and 0.5'
; These IDL counts match trunc((last - first)/step + 1e-6) + 1 in FLOAT arithmetic.
if ~ARRAY_EQUAL([N_ELEMENTS([0.:6.7:0.1]), N_ELEMENTS([0.:10.:0.1]), N_ELEMENTS([0.:100.:0.1]), $
                 N_ELEMENTS([0.:1000.:0.1])], [68, 101, 1001, 10001]) then $
   ERRORS_ADD, nerr, 'IDL FLOAT range counts with step 0.1'
; With a nonzero origin, promoting the subtraction and division to DOUBLE
; before rounding the quotient to FLOAT would give 41 and 15.
if N_ELEMENTS([0.1:4.2:0.1]) ne 42 || N_ELEMENTS([0.7:2.1:0.1]) ne 14 then $
   ERRORS_ADD, nerr, 'IDL  FLOAT range counts from a nonzero origin'
; IDL output for [0.:k*s:s], k = 1..1000: number of ranges without the
; decimal endpoint and the first six such k.
foreach s, ['0.1', '0.3'] do begin
   nmiss = 0L
   ks = LONARR(6)
   for k = 1L, 1000 do begin
      e = FLOAT(STRING(k * DOUBLE(s), format='(F0.6)'))
      if N_ELEMENTS([0.:e:FLOAT(s)]) ne k + 1 then begin
         if nmiss lt 6 then ks[nmiss] = k
         nmiss++
      endif
   endfor
   expected = s eq '0.1' ? [144, 42, 47, 52, 57, 62, 84] : [482, 33, 34, 38, 39, 43, 44]
   if ~ARRAY_EQUAL([nmiss, ks], expected) then ERRORS_ADD, nerr, 'IDL FLOAT range sweep, step ' + s
endforeach
; IDL included the final point in these cases even though it exceeds the DOUBLE bound.
last = 0.99999999d
step = 0.1
a = [0d:last:step]
if N_ELEMENTS(a) ne 11 || a[-1] ne 1.0000000149011612d then $
   ERRORS_ADD, nerr, 'IDL mixed FLOAT/DOUBLE range count and final value'
if ~ARRAY_EQUAL(a, DINDGEN(11, increment=step)) then ERRORS_ADD, nerr, 'Inline values differ from DINDGEN'
foreach last, [0.99999999d,0.9999999d] do begin
   a = [0d:last:0.1d]
   if N_ELEMENTS(a) ne 11 || a[-1] ne 1d then ERRORS_ADD, nerr, 'IDL all-DOUBLE range near the endpoint'
endforeach
last = 16777216.
a = [0.:last:1.]
if N_ELEMENTS(a) ne 16777217L || a[-1] ne last then ERRORS_ADD, nerr, 'FLOAT range at 2^24'
a = [-1.:1.:0.1]
if a[10] ne 0. then ERRORS_ADD, nerr, 'Inline FLOAT range used a fused multiply-add'
if is_gdl then begin
   ; IDL 8.8 through 9.1 reject this range. GDL must count both finite elements
   ; without overflowing the DOUBLE span.
   first = -1d308
   last = 1d308
   step = 1.5d308
   flags = CHECK_MATH()
   a = [first:last:step]
   flags = CHECK_MATH()
   if N_ELEMENTS(a) ne 2 || TOTAL(FINITE(a)) ne 2 || (flags and 64) ne 0 then $
      ERRORS_ADD, nerr, 'Overflow while counting a finite DOUBLE range'
endif
; Halving the smallest subnormal while sizing either range would raise underflow.
lo = -DOUBLE(1ULL,0)
hi = (MACHAR(/DOUBLE)).XMAX
flags = CHECK_MATH()
a = [lo:hi:hi]
b = [hi:lo:-hi]
flags = CHECK_MATH()
if ~ARRAY_EQUAL(a, [lo,hi]) || ~ARRAY_EQUAL(b, [hi,0d]) || flags ne 0 then $
   ERRORS_ADD, nerr, 'Spurious flag while counting a range from a subnormal to DOUBLE maximum'
; For these wrong-sign strides longer than the span, IDL returned only the first element.
if ~ARRAY_EQUAL([0:10:-20], [0]) || ~ARRAY_EQUAL([10:0:20], [10]) || ~ARRAY_EQUAL([0.:10.:-20.], [0.]) then $
   ERRORS_ADD, nerr, 'Wrong-sign stride longer than the span'
if ~TEST_INDGEN_WRONG_STRIDE(0,10,-10) || ~TEST_INDGEN_WRONG_STRIDE(0,10,-5) || $
   ~TEST_INDGEN_WRONG_STRIDE(10.,0.,5.) || $
   ~TEST_INDGEN_WRONG_STRIDE(2,2,0) then $
   ERRORS_ADD, nerr, 'Wrong-sign and zero strides must signal an error'
; A NaN endpoint throws on x86_64 IDL but returns [0.] on arm64 IDL.
if is_gdl && ~TEST_INDGEN_WRONG_STRIDE(0.,!VALUES.F_NAN,0.1) then $
   ERRORS_ADD, nerr, 'A NaN endpoint must signal an error'
; An invalid literal range raises its error only when execution reaches it.
if ~EXECUTE('if 0 then unused = [2:2:0]', 1) then $
   ERRORS_ADD, nerr, 'Dead branch evaluated a constant zero stride'
MESSAGE, /RESET
ok = EXECUTE('unused = [2:2:0]', 1)
if ok || !ERROR_STATE.MSG eq '' then ERRORS_ADD, nerr, 'Missing runtime error for a constant zero stride'
MESSAGE, /RESET
p = PTR_NEW(1)
o = OBJ_NEW()
ok = EXECUTE('unused = [p:p]', 1)
PTR_FREE, p
if ok || !ERROR_STATE.MSG eq '' then ERRORS_ADD, nerr, 'Range accepted two pointer operands'
MESSAGE, /RESET
ok = EXECUTE('unused = [o:o]', 1)
if ok || !ERROR_STATE.MSG eq '' then ERRORS_ADD, nerr, 'Range accepted two object reference operands'
MESSAGE, /RESET
null_end = !NULL
if N_ELEMENTS([1:null_end:2]) ne 0 then ERRORS_ADD, nerr, 'Range with !NULL endpoint'
step = 4611686018427387904LL
if ~ARRAY_EQUAL([-step:step:step], [-step, 0LL, step]) then $
   ERRORS_ADD, nerr, 'LONG64 range lost an endpoint across zero'
a = [9223372036854773760ULL:9223372036854777856ULL:2048ULL]
if ~ARRAY_EQUAL(a, [9223372036854773760ULL,9223372036854775808ULL,9223372036854777856ULL]) then $
   ERRORS_ADD, nerr, 'ULONG64 range crossing the signed boundary'
; These IDL results match rounding bounds and strides to DOUBLE before an integer fill.
k = 9007199254740993LL
base = 9007199254740992LL
if ~ARRAY_EQUAL([k:k+2LL], base + [0LL,1LL,2LL,3LL,4LL]) || $
   ~ARRAY_EQUAL([k:k+8LL:3LL], base + [0LL,3LL,6LL]) then $
   ERRORS_ADD, nerr, 'IDL LONG64 range count or stride above 2^53'
step = 9007199254740993ULL
top = 18446744073709551615ULL
if ~ARRAY_EQUAL([-1LL:step:step], [top,9007199254740991ULL]) then $
   ERRORS_ADD, nerr, 'IDL mixed range with rounded ULONG64 stride'
first = -1
if ~ARRAY_EQUAL([first:3ULL], [18446744073709551615ULL,0ULL,1ULL,2ULL,3ULL]) || $
   ~ARRAY_EQUAL([first:3UL], [4294967295UL,0UL,1UL,2UL,3UL]) then $
   ERRORS_ADD, nerr, 'Unsigned range misinterpreted a signed bound'
; GDL uses 2^63 as the first element when START overflows LONG64.
half = 9223372036854775808ULL
v = half + 2048ULL
flags = CHECK_MATH()
a = [top:top-2ULL]
flags = CHECK_MATH()
if ~TEST_INDGEN_OVERFLOW_RANGE(a, [half], flags, is_gdl) then ERRORS_ADD, nerr, 'Rounded ULONG64 singleton at 2^64'
flags = CHECK_MATH()
a = [v:v]
flags = CHECK_MATH()
if ~TEST_INDGEN_OVERFLOW_RANGE(a, [half], flags, is_gdl) then ERRORS_ADD, nerr, 'ULONG64 singleton above 2^63'
a = [v:v+2048ULL:2048ULL]
flags = CHECK_MATH()
if ~TEST_INDGEN_OVERFLOW_RANGE(a, [half,v], flags, is_gdl) then ERRORS_ADD, nerr, 'ULONG64 progression from an overflowing start'
; A folded expression must raise CHECK_MATH flags when the caller evaluates it.
if 0 then a = [9223372036854775808ULL:9223372036854775808ULL]
flags = CHECK_MATH()
if flags ne 0 then ERRORS_ADD, nerr, 'Dead ULONG64 range set a floating-point flag'
a = [9223372036854775808ULL:9223372036854775808ULL]
flags = CHECK_MATH()
if ~TEST_INDGEN_OVERFLOW_RANGE(a, [half], flags, is_gdl) then ERRORS_ADD, nerr, 'Literal ULONG64 range lost the invalid flag'
; The signed stride of 2^62 is representable. Larger unsigned strides raise INVALID.
step = 4611686018427387904LL
a = [-1LL:step:step]
flags = CHECK_MATH()
if ~ARRAY_EQUAL(a, [-1LL,step-1LL]) || flags ne 0 then ERRORS_ADD, nerr, 'Representable LONG64 stride'
a = [-1LL:half:half]
flags = CHECK_MATH()
if ~TEST_INDGEN_OVERFLOW_RANGE(a, [top,half], flags, is_gdl) then ERRORS_ADD, nerr, 'ULONG64 stride of 2^63'
foreach first, [0LL,-2LL,-1LL] do begin
   a = [first:top:top]
   flags = CHECK_MATH()
   if ~TEST_INDGEN_OVERFLOW_RANGE(a, [ULONG64(first),0ULL], flags, is_gdl) then ERRORS_ADD, nerr, 'ULONG64 stride rounded to 2^64'
endforeach
a=[22:22:0.1]
if not ARRAY_EQUAL(a, [22]) then $
   ERRORS_ADD, nerr, 'a=[22:22:0.1] yields wrong result' 
;
a=[22:32.3:0.2]
if not ARRAY_EQUAL(a, FINDGEN(52,start=22,increment=0.2)) then $
   ERRORS_ADD, nerr, "a=[22:32.3:0.2] yields wrong result" 
;
a=[22:32]
if not ARRAY_EQUAL(a, FINDGEN(11,start=22,increment=1)) then $
   ERRORS_ADD, nerr, "a=[22:32] yields wrong result" 
;
a=[32:22]
if not ARRAY_EQUAL(a, FINDGEN(11,start=32,increment=-1)) then $
   ERRORS_ADD, nerr, "a=[32:22] yields wrong result" 
;
a=['22':32.3:0.2]
if not ARRAY_EQUAL(a, SINDGEN(52,start=22,increment=0.2)) then $
   ERRORS_ADD, nerr, "a=['22':32.3:0.2] yields wrong result" 
if ~ARRAY_EQUAL(['-3':'0'], SINDGEN(4, start=-3)) then ERRORS_ADD, nerr, 'Negative STRING range'
if ~ARRAY_EQUAL(['2147483648':'2147483646'], SINDGEN(3, start=2147483648LL, increment=-1)) then $
   ERRORS_ADD, nerr, 'STRING range crossing the signed LONG boundary'
if ~ARRAY_EQUAL(['2147483647':'2147483648.5':3], STRING([2147483647LL])) || $
   ~ARRAY_EQUAL(['2147483646':'2147483647'], STRING([2147483646LL,2147483647LL])) then $
   ERRORS_ADD, nerr, 'Inline STRING field width at LONG_MAX'
;
a=[22:32.3:complex(0.2,0)]
if not ARRAY_EQUAL(a, CINDGEN(52,start=22,increment=0.2)) then $
   ERRORS_ADD, nerr, "a=[22:32.3:complex(0.2,0)] yields wrong result"
;
a=[(3 gt 2) ? 10:20 :100:1] 
if not ARRAY_EQUAL(a, INDGEN(91,start=10,increment=1)) then $
   ERRORS_ADD, nerr, "a=[(3 gt 2) ? 10:20 :100:1] yields wrong result"
CATCH, /cancel
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_INLINE', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
function TEST_INDGEN_SAMPLE_AT, values, indices, full, keep_full
sample = values[indices]
if keep_full then full = TEMPORARY(values)
return, sample
end

; --------------------------------------------------
;
pro TEST_INDGEN_SAMPLE_CHECK, cumul_errors, test=test
;
nerr=0
;
; Is our parallel indgen generation robust? Compare all sampled values with IDL 8.4.
CATCH, error
if error ne 0 then begin
   CATCH, /cancel
   ERRORS_ADD, cumul_errors, !ERROR_STATE.MSG
   return
endif
fixture = FILE_SEARCH_FOR_TESTSUITE('indgen_sample.sav', /quiet)
if ~FILE_TEST(fixture) then MESSAGE, 'Cannot find indgen_sample.sav'
RESTORE, fixture
if ISA(made_by) then print, 'File made by : ', made_by
if N_ELEMENTS(sampleSIZE) ne 1 || N_ELEMENTS(b) ne 1000 then MESSAGE, 'Incomplete indgen_sample.sav'
if GDL_IDL_FL() eq 'GDL' then begin
   b_gdl = RANDOMU(33, 1000, /RAN1) * sampleSIZE
endif else begin
   b_gdl = RANDOMU(33, 1000) * sampleSIZE
endelse
if ~ARRAY_EQUAL(b_gdl, b) then ERRORS_ADD, nerr, 'RANDOMU sample indices differ from the saved coordinates'

; At STOP, keep the full arrays so e.g. PLOT, f_gdl[b]-f plots the residuals.
keep_full = KEYWORD_SET(test)
byt_sample = TEST_INDGEN_SAMPLE_AT(BINDGEN(sampleSIZE, start=33.122, incr=0.017), b, byt_gdl, keep_full)
i_sample = TEST_INDGEN_SAMPLE_AT(INDGEN(sampleSIZE, start=33.122, incr=0.017), b, i_gdl, keep_full)
u_sample = TEST_INDGEN_SAMPLE_AT(UINDGEN(sampleSIZE, start=33.122, incr=0.017), b, u_gdl, keep_full)
if ~ARRAY_EQUAL(byt_sample, byt) then ERRORS_ADD, nerr, 'large BINDGEN differs from the IDL 8.4 sample'
if ~ARRAY_EQUAL(i_sample, i) then ERRORS_ADD, nerr, 'large INDGEN differs from the IDL 8.4 sample'
if ~ARRAY_EQUAL(u_sample, u) then ERRORS_ADD, nerr, 'large UINDGEN differs from the IDL 8.4 sample'

; Compare every sampled value and both components of each complex element.
f_sample = TEST_INDGEN_SAMPLE_AT(FINDGEN(sampleSIZE, start=33.122, incr=0.017), b, f_gdl, keep_full)
d_sample = TEST_INDGEN_SAMPLE_AT(DINDGEN(sampleSIZE, start=33.122, incr=0.017), b, d_gdl, keep_full)
c_sample = TEST_INDGEN_SAMPLE_AT(CINDGEN(sampleSIZE, start=33.122, incr=0.017), b, c_gdl, keep_full)
dc_sample = TEST_INDGEN_SAMPLE_AT(DCINDGEN(sampleSIZE, start=33.122, incr=0.017), b, dc_gdl, keep_full)
if ~ARRAY_EQUAL(f_sample, f) then ERRORS_ADD, nerr, 'large FINDGEN differs from the IDL 8.4 sample'
if ~ARRAY_EQUAL(d_sample, d) then ERRORS_ADD, nerr, 'large DINDGEN differs from the IDL 8.4 sample'
if ~ARRAY_EQUAL(c_sample, c) then ERRORS_ADD, nerr, 'large CINDGEN differs from the IDL 8.4 sample'
if ~ARRAY_EQUAL(dc_sample, dc) then ERRORS_ADD, nerr, 'large DCINDGEN differs from the IDL 8.4 sample'
CATCH, /cancel
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_SAMPLE_CHECK', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_SAMPLE_GENERATE, test=test
;
; for the record: how the sample is made:
;
sampleSIZE=10000000LL
;
; with and without dSFMT, /ran1 in GDL gives same value that default
; in IDL and FL (as tested by AC, 2026-12-07)
if (GDL_IDL_FL() EQ 'GDL') then begin
   b=RANDOMU(33,1000,/RAN1)*sampleSIZE
endif else begin
   b=RANDOMU(33,1000)*sampleSIZE
endelse
;
b_idl=BINDGEN(sampleSIZE,start=33.122,incr=0.017)
f_idl=FINDGEN(sampleSIZE,start=33.122,incr=0.017)
i_idl=INDGEN(sampleSIZE,start=33.122,incr=0.017)
d_idl=DINDGEN(sampleSIZE,start=33.122,incr=0.017)
u_idl=UINDGEN(sampleSIZE,start=33.122,incr=0.017)
c_idl=CINDGEN(sampleSIZE,start=33.122,incr=0.017)
dc_idl=DCINDGEN(sampleSIZE,start=33.122,incr=0.017)
;
byt=b_idl[b]
i=i_idl[b]
d=d_idl[b]
f=f_idl[b]
u=u_idl[b]
c=c_idl[b]
dc=dc_idl[b]
;
made_by=GDL_IDL_FL()
;
SAVE, sampleSIZE, byt,f,d,i,u,c,dc,b, made_by, file="indgen_sample.sav"
;
if KEYWORD_SET(test) then stop
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN, help=help, test=test, no_exit=no_exit
;
cumul_errors=0
CATCH, error
if error ne 0 then begin
   CATCH, /cancel
   ERRORS_ADD, cumul_errors, !ERROR_STATE.MSG
   BANNER_FOR_TESTSUITE, 'TEST_INDGEN', cumul_errors
   if ~KEYWORD_SET(no_exit) then EXIT, status=1
   return
endif
;
TEST_INDGEN_BY_KEYWORD, cumul_errors
TEST_INDGEN_BY_NAME, cumul_errors
TEST_INDGEN_N_ELEMENTS, cumul_errors
TEST_INDGEN_INCREMENT, cumul_errors
TEST_INDGEN_PRECISION, cumul_errors
TEST_INDGEN_CONVERSIONS, cumul_errors
TEST_INDGEN_INLINE, cumul_errors
TEST_INDGEN_SAMPLE_CHECK, cumul_errors
;
; ----------------- final message ----------
;
CATCH, /cancel
BANNER_FOR_TESTSUITE, 'TEST_INDGEN', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
