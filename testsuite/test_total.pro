;
; Initial author : P. Chanial 2006.01.17
; Code under GNU GPL V2 or later
;
; NOTA BENE : AC, 9 Feb. 2018 : unfinished modifs and extensions
; Some changes need in source code (basic_fun.cpp)
;
; ---------------------------------------
; Modifications history :
;
; - 2018-FEB-04 : AC. Corrected "bug" when cumulating large number
;   of byte ... large rewriting, trying to automatic
;   and to have numerical cases at the limits ...
;
; - 2020-JUN-03 : AC. Add a test to trigged bug report #775
;
; ---------------------------------------
;
; AC 2018 March : this part of the test should be recycle ... TODO !!!
; 2026-12-09 : the "regression" procedure this marked is replaced by the
; TEST_TOTAL_* procedures below (TOTAL rewrite, issue #2255, PR #2315).
;
pro TEST_TOTAL_NAN_INF, cumul_errors, test=test, verbose=verbose
  compile_opt idl2
  errors = 0
  ; Issue #2255: one bad point in the first column, all finite in the second.
  z = reform([1., !values.f_nan, 3., 4., 5., 6.], 3, 2)
  modes = ['default', 'NAN=0']
  for mode = 0, 1 do begin
    if mode eq 0 then begin
      scalar = total(z)
      cols = total(z, 1)
      running = total(z, /cumulative)
      running_cols = total(z, 1, /cumulative)
    endif else begin
      scalar = total(z, nan=0)
      cols = total(z, 1, nan=0)
      running = total(z, /cumulative, nan=0)
      running_cols = total(z, 1, /cumulative, nan=0)
    endelse
    if ~finite(scalar, /nan) then errors_add, errors, 'scalar sum, ' + modes[mode]
    if ~finite(cols[0], /nan) || cols[1] ne 15 then $
      errors_add, errors, 'dimension sum, ' + modes[mode]
    if running[0] ne 1 || ~array_equal(finite(running[1:5], /nan), replicate(1b, 5)) then $
      errors_add, errors, 'cumulative sum, ' + modes[mode]
    if running_cols[0] ne 1 || ~array_equal(finite(running_cols[1:2], /nan), [1b, 1b]) || $
       ~array_equal(running_cols[*,1], [4., 9., 15.]) then $
      errors_add, errors, 'cumulative dimension sum, ' + modes[mode]
  endfor

  if total(z, /nan) ne 19 || ~array_equal(total(z, 1, /nan), [4., 15.]) then $
    errors_add, errors, 'filtered scalar or dimension sum'
  if ~array_equal(total(z, /cumulative, /nan), reform([1., 1., 4., 8., 13., 19.], 3, 2)) then $
    errors_add, errors, 'filtered cumulative sum'
  if ~array_equal(total(z, 1, /cumulative, /nan), reform([1., 1., 4., 4., 9., 15.], 3, 2)) then $
    errors_add, errors, 'filtered cumulative dimension sum'

  inf = !values.d_infinity
  for sign = -1, 1, 2 do begin
    if ~finite(total([1d, sign*inf]), /infinity, sign=sign) then $
      errors_add, errors, 'infinity propagation'
  endfor
  missing = [!values.d_nan, inf, -inf]
  if total([1d, missing, 2d], /double, /nan) ne 3d || total(missing, /nan) ne 0d then $
    errors_add, errors, 'filtered double sum'

  banner_for_testsuite, 'TEST_TOTAL_NAN_INF', errors, /short, verb=verbose
  errors_cumul, cumul_errors, errors
  if keyword_set(test) then stop
end
;
; -----------------------------------------------------------------
;
; related to bug report #775 on Github
pro TEST_TOTAL_DIM, cumul_errors, test=test, verbose=verbose, debug=debug
;
errors=0
;
GIVE_LIST_NUMERIC, liste_type
;
for ii=0, N_ELEMENTS(liste_type)-1 do begin
   ;;
   tab=MAKE_ARRAY(2, 3, 4, 5, type=liste_type[ii], /index)
   if KEYWORD_SET(verbose) then print, ' Running type :'+TYPENAME(tab)
   ;;
   res0=TOTAL(TOTAL(tab, 2, /int))
   if KEYWORD_SET(debug) then print, 'after res0'+TYPENAME(tab)
   res1=TOTAL(TOTAL(tab, 2))
   if KEYWORD_SET(debug) then print, 'after res1'+TYPENAME(tab)
   res2=TOTAL(TOTAL(tab, 2, /double))
   if KEYWORD_SET(debug) then print, 'after res2'+TYPENAME(tab)
   ;;
   txt='for type '+TYPENAME(tab)
   if res0 NE 7140 then ERRORS_ADD, errors, 'pb RES0 (/int) '+txt
   if res1 NE 7140 then ERRORS_ADD, errors, 'pb RES1 (default) '+txt
   if res2 NE 7140 then ERRORS_ADD, errors, 'pb RES2 (/double) '+txt
endfor
;
; --------------
;
BANNER_FOR_TESTSUITE, "TEST_TOTAL_DIM", errors, /short, verb=verbose
ERRORS_CUMUL, cumul_errors, errors
if KEYWORD_SET(test) then STOP
;
end
; -----------------------------------------------------------------
;
pro TEST_TOTAL_LARGE, cumul_errors, test=test, verbose=verbose
;
;BANNER_FOR_TESTSUITE, pref='TEST_TOTAL_LARGE', 'unfinished !', 1000
;return
;
errors=0

kk=1
for ii=0, 7 do begin
   ;;
   internal=0
   ;;
   kk=10L*kk
   a=LINDGEN(kk)
   res1=TOTAL([a,-a],/int)
   res2=TOTAL([a,-a])
   tmp=TOTAL([a,-a],/int,/cumul)
   res3=tmp[-1] ; last value
   tmp=TOTAL([a,-a],/cumul);,/dou)
   res4=tmp[-1] ; last value
   ;;
   if ~ARRAY_EQUAL(0ll, res1, /no_type) then $
      ERRORS_ADD, internal, 'res 1, kk='+string(kk)
   if ~ARRAY_EQUAL(0ll, res3, /no_type) then $
      ERRORS_ADD, internal, 'res 3, kk='+string(kk)
   if ~ARRAY_EQUAL(0., res2, /no_type) then $
      ERRORS_ADD, internal, 'res 2, kk='+string(kk)
   ;; we cannot test on "res4", just to show the problem
   if KEYWORD_SET(verbose) then print, kk, res1, res2, res3, res4
   ;;
   ERRORS_CUMUL, errors, internal
   ;;
endfor
;
; https://sourceforge.net/p/gnudatalanguage/bugs/593/
; showing Float conversion tricks ...
; (computations are OK, print seems to be not OK if bad format)
;
res_f=17865335.
res_d=17865335d
res_l=17865335l
res_l64=17865335ll
;
a=[8926507,8938828,0]

if ~ARRAY_EQUAL(TOTAL(a), res_f, /no_type) then $
      ERRORS_ADD, errors, 'case 3 Long to Float'
if ~ARRAY_EQUAL(TOTAL(a,/double), res_d, /no_type) then $
      ERRORS_ADD, errors, 'case 3 Long to Double'
if ~ARRAY_EQUAL(TOTAL(a,/int), res_l64, /no_type) then $
      ERRORS_ADD, errors, 'case 3 Long to /int Long64'
if ~ARRAY_EQUAL(TOTAL(a,/preserve), res_l, /no_type) then $
      ERRORS_ADD, errors, 'case 3 Long to /pre Long'
;
; playing with big values in "special" type
;
grand=80000000ll
;
; res=grand*(grand-1)/2
;
res_f=3199999960000000.
res_d=3199999960000000.d
res_l64=3199999960000000
res_ul=216376832ul

if ~ARRAY_EQUAL(TOTAL(ULINDGEN(grand)), res_f, /no_type) then $
         ERRORS_ADD, errors, 'case default in ULong'
if ~ARRAY_EQUAL(TOTAL(ULINDGEN(grand), /double), res_d, /no_type) then $
         ERRORS_ADD, errors, 'case ULong Double'
if ~ARRAY_EQUAL(TOTAL(ULINDGEN(grand),/pres), res_ul, /no_type) then $
         ERRORS_ADD, errors, 'case ULong ULong'
if ~ARRAY_EQUAL(TOTAL(ULINDGEN(grand),/int), res_l64, /no_type) then $
         ERRORS_ADD, errors, 'case ULong Long64'
;
; cf mail @ Gilles
;
; --------------
;
BANNER_FOR_TESTSUITE, "TEST_TOTAL_LARGE", errors, /short, verb=verbose
ERRORS_CUMUL, cumul_errors, errors
if KEYWORD_SET(test) then STOP
;
end
;
pro TEST_TOTAL_INT, cumul_errors, test=test, verbose=verbose, debug=debug
;
offset=201b
nbps=0
;
dims=[3,4,5]
muldims=PRODUCT(dims, /integer)
in=BYTARR(dims)
in=in+offset
;
GIVE_LIST_NUMERIC, list_num_types, list_num_names, /integer
;
exp1f_ref=FLOAT(muldims)*FLOAT(offset)
exp1int_ref=muldims*LONG64(offset)
;
exp1intc = [$
        [ [201.,402.,603.], [804.,1005.,1206.], [1407.,1608.,1809.], [2010.,2211.,2412.] ], $
	    [ [2613.,2814.,3015.], [3216.,3417.,3618.], [3819.,4020.,4221.], [4422.,4623.,4824.] ], $
        [ [5025.,5226.,5427.], [5628.,5829.,6030.], [6231.,6432.,6633.], [6834.,7035.,7236.] ], $
        [ [7437.,7638.,7839.], [8040.,8241.,8442.], [8643.,8844.,9045.], [9246.,9447.,9648.] ], $
	    [ [9849.,10050.,10251.], [10452.,10653.,10854.], [11055,11256,11457.], [11658.,11859.,12060.] ]$
      ] 
;exp1intc = LON64ARR(dims)

exp1fc = FIX(exp1intc, type=FLOAT)
exp1intc = FIX(exp1intc, type=LONG64)

for ii=0, N_ELEMENTS(list_num_types)-1 do begin
   ;;
   internal=nbps
   ;;
   type=list_num_types[ii]
   name=list_num_names[ii]
   input=FIX(in, type=type)
   exp1pres=FIX(exp1int_ref, type=type)
   exp1presc=FIX(exp1intc, type=type)
   res1f=TOTAL(input)
   res1int=TOTAL(input,/int)
   res1pres=TOTAL(input,/preserve)
   res1fc=TOTAL(input,/cumulative)
   res1intc=TOTAL(input,/int,/cumulative)
   res1presc=TOTAL(input,/preserve,/cumulative)

   exp1fc = FLOAT(exp1intc)
   exp1intc = LONG64(exp1intc)
   ;;
   ;; few special cases
   exp1f=exp1f_ref
   exp1int=exp1int_ref
   if type GE 14 then exp1f=DOUBLE(exp1f_ref)
   if type EQ 15 then exp1int=ULONG64(exp1int_ref)
   if type GE 14 then exp1fc=DOUBLE(exp1fc)
   if type EQ 15 then exp1intc=ULONG64(exp1intc)
   ;;
   if KEYWORD_SET(verbose) then begin
      print, 'Exp: ', name, exp1f, exp1int, exp1pres
      print, 'Res: ', name, res1f, res1int, res1pres
   endif
   if ~ARRAY_EQUAL(res1f, exp1f, /no_type) then $
      ERRORS_ADD, nbps, 'res 1 F Type='+name
   if ~ARRAY_EQUAL(res1int, exp1int, /no_type) then $
      ERRORS_ADD, nbps, 'res 1 /Int Type='+name
   if ~ARRAY_EQUAL(res1pres, exp1pres, /no_type) then $
      ERRORS_ADD, nbps, 'res 1 /Pres Type='+name
   if ~ARRAY_EQUAL(res1fc, exp1fc, /no_type) then $
      ERRORS_ADD, nbps, 'res 1 /cumulative Type='+name
   if ~ARRAY_EQUAL(res1intc, exp1intc, /no_type) then $
      ERRORS_ADD, nbps, 'res 1 /int /cumulative Type='+name
   if ~ARRAY_EQUAL(res1presc, exp1presc, /no_type) then $
      ERRORS_ADD, nbps, 'res 1 /preserve /cumulative Type='+name
   ;;
   if KEYWORD_SET(debug) then if nbps GT internal then stop  
endfor
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_TOTAL_INT', nbps, /short
ERRORS_CUMUL, cumul_errors, nbps
if KEYWORD_set(test) then STOP
;
end
;
pro TEST_TOTAL_PRECISION, cumul_errors, test=test, verbose=verbose
  compile_opt idl2
  errors = 0
  defsysv, '!GDL', exists=is_gdl
  saved_cpu = !cpu
  small = 2d^(-54)
  contributions = dblarr(4097)
  contributions[0] = 1d
  contributions[1024:*] = small
  if is_gdl then begin
    samples = sin(dindgen(12345) / 17d)
    samples[1024] = !values.d_nan
  endif
  for threads = 1, 4, 3 do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    if size(total(contributions, double=0), /type) ne 4 || $
       size(total(contributions, /preserve_type), /type) ne 5 then $
      errors_add, errors, 'floating result type'
    ; GDL sums blocks in a fixed order. IDL can lose contributions below
    ; half an ulp at 1 and can change the addition order with the thread count.
    if is_gdl then begin
      expected = 1d + 3073d * small
      if total(contributions) ne expected || total(contributions, /nan) ne expected then $
        errors_add, errors, 'small double contributions'
      if ~array_equal(total(reform([contributions, contributions], 4097, 2), 1), [expected, expected]) then $
        errors_add, errors, 'small double contributions along dimension one'
      if threads eq 1 then serial = total(samples, /nan) else $
        if total(samples, /nan) ne serial then errors_add, errors, 'thread-dependent real sum'
    endif
    for kind = 0, 1 do begin
      ; Each fractional term converts to 1. At 2^24 (FLOAT) or 2^53
      ; (DOUBLE), a floating accumulator cannot represent a unit increment.
      if kind eq 0 then begin
        machine = machar()
        exponent = 24
        terms = replicate(1.75, 10)
      endif else begin
        machine = machar(/double)
        exponent = 53
        terms = replicate(1.75d, 10)
      endelse
      terms[0] = 2LL^exponent
      expected_integer = 2LL^exponent + 9LL
      if total(terms, /integer) ne expected_integer || total(terms, 1, /integer) ne expected_integer then $
        errors_add, errors, 'integer sum of ' + size(terms, /tname)
      if total([terms[1], -terms[1] / 2], /integer) ne 1LL then $
        errors_add, errors, 'convert each fractional ' + size(terms, /tname) + ' before summing'
      m = machine.xmax
      ; GDL also uses a double accumulator for a FLOAT result.
      if kind eq 0 then begin
        x = [m, m, -m, 0*m, -m]
        if total(x, /double) ne 0d || total(x, /double, /nan) ne 0d then $
          errors_add, errors, 'intermediate overflow with /DOUBLE'
        if is_gdl && (total(x) ne 0 || total(x, /nan) ne 0) then $
          errors_add, errors, 'intermediate overflow in FLOAT'
      endif
      if ~finite(total([m, m], /nan), /infinity, sign=1) then $
        errors_add, errors, 'final overflow in ' + size(m, /tname)
      tiny = machine.xmin * machine.eps
      if tiny eq 0 || total([tiny, tiny, -tiny]) ne tiny then $
        errors_add, errors, 'subnormal sum in ' + size(m, /tname)
    endfor
    x = replicate(1., 4096)
    x[0] = 1.e8
    x[-1] = -1.e8
    c = complex(x, -x)
    if total(x, /double) ne 4094d then errors_add, errors, 'cancellation with /DOUBLE'
    if total(c, /double) ne dcomplex(4094, -4094) then errors_add, errors, 'complex cancellation with /DOUBLE'
    if is_gdl then begin
      if total(x) ne 4094 then errors_add, errors, 'single precision cancellation'
      if total(c) ne complex(4094, -4094) then errors_add, errors, 'complex cancellation'
    endif
    if size(total(c, /preserve_type), /type) ne 6 || size(total(c, /double), /type) ne 9 then $
      errors_add, errors, 'complex result type'
  endfor
  cpu, restore=saved_cpu
  banner_for_testsuite, 'TEST_TOTAL_PRECISION', errors, /short, verb=verbose
  errors_cumul, cumul_errors, errors
  if keyword_set(test) then stop
end

pro TEST_TOTAL_SINGLE, cumul_errors, test=test, verbose=verbose
  compile_opt idl2
  errors = 0
  defsysv, '!GDL', exists=is_gdl
  ; 2^24 + 1 rounds to 2^24 in FLOAT. A double accumulator retains the
  ; unit for the next prefix, even when the output is single precision.
  x = [16777216., 1., -16777216., 4., -4., 3., -3.]
  prefix = [x[0], x[0], 1., 5., 1., 4., 1.]
  for kind = 0, 1 do begin
    if kind eq 0 then begin
      input = x
      prefixes = prefix
    endif else begin
      input = complex(x, -x)
      prefixes = complex(prefix, -prefix)
    endelse
    m = reform([input, input], n_elements(x), 2)
    expected = reform([prefixes, prefixes], n_elements(x), 2)
    if size(total(m, 2, /cumulative), /type) ne size(input, /type) then $
      errors_add, errors, 'cumulative result type'
    if kind eq 0 then wide = double(m) else wide = dcomplex(m)
    if ~array_equal(total(wide, 1, /cumulative, double=0), expected) then $
      errors_add, errors, 'explicit single result from ' + size(wide, /tname)

    ; With single-precision inputs IDL can round after each addition.
    if ~is_gdl then continue
    totals = replicate(prefixes[-1], 2)
    if ~array_equal(total(input, /cumulative), prefixes) || $
       ~array_equal(total(m, 1, /cumulative, /preserve_type), expected) || $
       ~array_equal(total(transpose(m), 2, /cumulative, /nan), transpose(expected)) then $
      errors_add, errors, 'double accumulation of ' + size(input, /tname) + ' prefixes'
    if ~array_equal(total(m, 1), totals) || ~array_equal(total(transpose(m), 2), totals) then $
      errors_add, errors, 'double accumulation of ' + size(input, /tname) + ' slices'
  endfor

  m = (machar()).xmax
  y = total([m, m, -m], /cumulative)
  if ~finite(y[1], /infinity, sign=1) then errors_add, errors, 'single output overflow'
  if is_gdl && y[2] ne m then $
    errors_add, errors, 'single output overflow fed back into the next prefix'

  ; GDL converts LONG directly to the accumulator before rounding to FLOAT.
  i = [16777217L, -16777216L]
  m = reform([i, i], 2, 2)
  if ~array_equal(total(i, /cumulative, /double), [16777217d, 1d]) || $
     ~array_equal(total(transpose(m), 2, /double), [1d, 1d]) then $
    errors_add, errors, 'LONG input with /DOUBLE'
  if is_gdl then begin
    if ~array_equal(total(i, /cumulative), [16777216., 1.]) || $
       ~array_equal(total(transpose(m), 2), [1., 1.]) then $
      errors_add, errors, 'LONG input to a single precision result'
  endif

  banner_for_testsuite, 'TEST_TOTAL_SINGLE', errors, /short, verb=verbose
  errors_cumul, cumul_errors, errors
  if keyword_set(test) then stop
end

pro TEST_TOTAL_CUMULATIVE_SINGLETON, errors
  compile_opt idl2
  ; SIZE includes the rank and element type, so it distinguishes [5.] from 5.
  result = total([5], /cumulative)
  if ~array_equal(size(result), size(5.)) || result ne 5. then $
    errors_add, errors, 'single-element cumulative sum'

  result = total([5.75], 1, /cumulative, /integer)
  if ~array_equal(size(result), size(5LL)) || result ne 5LL then $
    errors_add, errors, 'single-element cumulative /INTEGER'

  input = reform([5u], 1, 1)
  result = total(input, 2, /cumulative, /preserve_type)
  if ~array_equal(size(result), size(5u)) || result ne 5u then $
    errors_add, errors, 'single-element cumulative /PRESERVE_TYPE'

  result = total([complex(!values.f_nan, 5)], /cumulative, /nan, /double)
  expected = dcomplex(0, 5)
  if ~array_equal(size(result), size(expected)) || result ne expected then $
    errors_add, errors, 'single-element cumulative /NAN /DOUBLE'

  input = reform([2., 3.], 1, 2)
  result = total(input, 1, /cumulative)
  if ~array_equal(size(result), size(input)) || ~array_equal(result, input) then $
    errors_add, errors, 'cumulative sum along a singleton dimension'
end

pro TEST_TOTAL_LANES, cumul_errors, test=test, verbose=verbose
  compile_opt idl2
  ; Small integers sum exactly in any order. Counts on both sides of the
  ; sixteen partial sums, of the switch to them (32 or 64 elements) and of
  ; the 1024-element blocks check that every element is added exactly once.
  ; 32 to 79 leave every remainder after the sixteen lanes. The missing
  ; values move through the lanes as the count changes. BYTE, INT and UINT
  ; lanes are integers: the extreme values check that they cannot overflow.
  errors = 0
  saved_cpu = !cpu
  counts = [lindgen(80) + 1, 1023, 1024, 1025, 1041, 2047, 2049, 4111]
  for threads = 1, 3, 2 do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    for ic = 0, n_elements(counts) - 1 do begin
      n = counts[ic]
      x = double((lindgen(n) mod 7) - 3)
      want = 0d
      for i = 0, n - 1 do want += x[i]
      y = shift([x, !values.d_nan, -!values.d_infinity], n / 3)
      if total(x) ne want || total(float(x)) ne want || total(long(x)) ne want || $
         total(fix(x)) ne want || total(byte(x + 3)) ne want + 3 * n || $
         total(uint(x + 3)) ne want + 3 * n || total(replicate(255b, n), /double) ne 255d * n || $
         total(replicate(65535us, n), /double) ne 65535d * n || $
         total(replicate(fix(-32768), n), /double) ne -32768d * n || $
         total(dcomplex(x, -x)) ne dcomplex(want, -want) || $
         total(complex(x, 2 * x)) ne complex(want, 2 * want) || $
         ~array_equal(total(rebin(x, n, 3), 1), replicate(want, 3)) then begin
        errors_add, errors, 'sum of ' + strtrim(n, 2) + ' elements, ' + strtrim(threads, 2) + ' threads'
        break
      endif
      if total(y, /nan) ne want || total(float(y), /nan) ne want || $
         total(dcomplex(y, 1d), /nan) ne dcomplex(want, n) || $
         total(complex(float(y), 1.), /nan) ne complex(want, n) || $
         ~array_equal(total(rebin(y, n + 2, 3), 1, /nan), replicate(want, 3)) then begin
        errors_add, errors, '/NAN sum of ' + strtrim(n, 2) + ' elements, ' + strtrim(threads, 2) + ' threads'
        break
      endif
    endfor
  endfor
  cpu, restore=saved_cpu

  banner_for_testsuite, 'TEST_TOTAL_LANES', errors, /short, verb=verbose
  errors_cumul, cumul_errors, errors
  if keyword_set(test) then stop
end

pro TEST_TOTAL_NAN_FLAGS, cumul_errors, test=test, verbose=verbose
  compile_opt idl2
  ; Check the user-visible diagnostics in a second session. The first group
  ; has only exceptions from discarded values. The second has real range
  ; errors and opposite overflowing partial sums, including on a worker.
  errors = 0
  ; The input redirection needs a Unix shell. On macOS GET_PATH_TO_EXE()
  ; reads GDL_BUILD_EXECUTABLE, which ctest sets: without it, skip.
  exe = !version.os_family ne 'Windows' ? get_path_to_exe() : ''
  if exe ne '' && file_test(exe, /executable) then begin
    file = 'total_nan_flags_commands.pro'
    lines = ['!except = 2', 'cpu, tpool_nthreads=3, tpool_min_elts=1, tpool_max_elts=0', $
             'a = replicate(1d, 4096) & a[[7, 99, 2000]] = !values.d_nan & a[3000] = !values.d_infinity', $
             'a[3001] = -!values.d_infinity', $
             'b = reform(a, 64, 64) & f = float(a) & c = dcomplex(a, 1d) & g = complex(f, 1.)', $
             'x = total(a, /nan) + total(total(b, 1, /nan)) + total(total(b, 2, /nan))', $
             'x = total(a, /nan, /cumulative) & x = total(b, 2, /nan, /cumulative)', $
             'x = total(f, /nan) + total(total(reform(f, 64, 64), 1, /nan))', $
             'x = total(c, /nan) + total(total(reform(c, 64, 64), 1, /nan)) + total(g, /nan)', $
             'x = total(c, /nan, /cumulative) & x = total(g, /nan, /cumulative)', $
             'c = dcomplex([1d308, 1d308], [!values.d_nan, !values.d_nan])', $
             'if total(c, /nan) ne dcomplex(0d) then exit, status=1', $
             'c = replicate(c[0], 2, 2048) & x = total(c, 1, /nan) & x = total(c, 2, /nan)', $
             'c = dcomplex([1d-100, 0d], [!values.d_nan, 1d])', $
             'x = total(reform(c[lindgen(4096) mod 2], 2, 2048), 1, /nan, double=0)', $
             "print, 'TOTAL_EXPECT_FLAGS' & flush, -1", $
             'a = [1d308, 1d308, -1d308, -1d308] & x = total(a, /nan)', $
             'b = dblarr(4, 1024) & b[*,1023] = a & b[0] = !values.d_nan', $
             'x = total(b, 1, /nan)', $
             'x = total([!values.d_nan, 1d-100], /nan, double=0)', $
             "print, 'TOTAL_NAN_FLAGS_OK'", 'exit, status=0']
    openw, lun, file, /get_lun
    printf, lun, lines, format='(A)'
    free_lun, lun
    ; IDL writes arithmetic diagnostics to stderr, GDL to stdout. Merge
    ; them in the shell so the marker still separates the two groups.
    spawn, '"' + exe + '" -quiet < ' + file + ' 2>&1', out, /sh, exit_status=status
    file_delete, file, /quiet
    first = where(strpos(out, 'TOTAL_EXPECT_FLAGS') ge 0, nfirst)
    last = where(strpos(out, 'TOTAL_NAN_FLAGS_OK') ge 0, nlast)
    if status ne 0 || nfirst ne 1 || nlast ne 1 || first[0] ge last[0] || $
       max(strpos(out, 'Execution halted')) ge 0 then begin
      errors_add, errors, '/NAN commands failed in a second session'
    endif else begin
      ; Include the marker so the first slice is valid even for a quiet run.
      ; IDL 9.0 on Linux can report one invalid operation before the marker.
      ; GDL must stay silent when discarding nonfinite values.
      discarded = out[0:first[0]]
      warnings = where(strpos(discarded, 'arithmetic error') ge 0, nwarnings)
      if nwarnings gt 0 then begin
        if gdl_idl_fl() ne 'IDL' || nwarnings ne 1 || $
           strpos(discarded[warnings[0]], 'Floating illegal operand') lt 0 then $
          errors_add, errors, '/NAN reported an exception from a discarded value'
      endif
      ; The two sums of opposite overflowing partials each raise both flags.
      ; The final conversion to FLOAT underflows after filtering the NaN.
      retained = out[first[0]:last[0]]
      if total(strpos(retained, 'arithmetic error') ge 0) ne 5 || $
         total(strpos(retained, 'Floating illegal operand') ge 0) ne 2 || $
         total(strpos(retained, 'Floating overflow') ge 0) ne 2 || $
         total(strpos(retained, 'Floating underflow') ge 0) ne 1 then $
        errors_add, errors, '/NAN reported the wrong exceptions from retained values'
    endelse
    if errors gt 0 then print, strjoin(out, string(10b))
  endif else if !version.os_family ne 'Windows' then begin
    message, /continue, 'Interpreter executable not found: skipped'
  endif

  banner_for_testsuite, 'TEST_TOTAL_NAN_FLAGS', errors, /short, verb=verbose
  errors_cumul, cumul_errors, errors
  if keyword_set(test) then stop
end

pro TEST_TOTAL_LAZY_NAN, cumul_errors, test=test, verbose=verbose
  compile_opt idl2
  ; /NAN sums each block or line as if nothing were missing, and again,
  ; skipping, only where that sum is not finite. Either way the result must
  ; be the plain sum with the missing values replaced by zero, to the bit.
  ; Blocks hold 1024 elements: x[2500] is missing in the third, x[4100:4101]
  ; (Inf and -Inf) in the fifth, the other blocks are clean.
  errors = 0
  saved_cpu = !cpu
  n = 64L * 80
  for threads = 1, 3, 2 do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    for it = 0, 3 do begin
      re = sin(dindgen(n) * 0.37d) * 1d3
      im = cos(dindgen(n) * 0.61d)
      case it of
        0: x = float(re)
        1: x = re
        2: x = complex(re, im)
        3: x = dcomplex(re, im)
      endcase
      ; Complex: a missing component makes the element missing in sums, but
      ; only the component in cumulative sums.
      y = x
      yc = x
      if it lt 2 then begin
        x[2500] = !values.f_nan & x[4100] = !values.f_infinity & x[4101] = -!values.f_infinity
        y[[2500, 4100, 4101]] = 0
        yc = y
      endif else begin
        make = it eq 2 ? 'complex' : 'dcomplex'
        x[2500] = call_function(make, !values.d_nan, im[2500])
        x[4100] = call_function(make, re[4100], !values.d_infinity)
        x[4101] = call_function(make, -!values.d_infinity, im[4101])
        y[[2500, 4100, 4101]] = 0
        yc[2500] = call_function(make, 0, im[2500])
        yc[4100] = call_function(make, re[4100], 0)
        yc[4101] = call_function(make, 0, im[4101])
      endelse
      m = reform(x, 64, 80) & my = reform(y, 64, 80) & mc = reform(yc, 64, 80)
      s = reform(x, 4, n / 4) & sy = reform(y, 4, n / 4)
      what = size(x, /tname) + ', ' + strtrim(threads, 2) + ' threads: '
      if ~array_equal(total(x, /nan), total(y)) || ~array_equal(total(x, /nan, /double), total(y, /double)) then $
        errors_add, errors, what + 'sum'
      if ~array_equal(total(m, 1, /nan), total(my, 1)) || ~array_equal(total(s, 1, /nan), total(sy, 1)) then $
        errors_add, errors, what + 'line sums'
      if ~array_equal(total(m, 2, /nan), total(my, 2)) then errors_add, errors, what + 'strided sums'
      if ~array_equal(total(x, /nan, /cumulative), total(yc, /cumulative)) || $
         ~array_equal(total(m, 1, /nan, /cumulative), total(mc, 1, /cumulative)) || $
         ~array_equal(total(m, 2, /nan, /cumulative), total(mc, 2, /cumulative)) then $
        errors_add, errors, what + 'cumulative sums'
      ; Many missing values: whole slabs are summed again.
      d = lindgen(n / 7) * 7 + 3
      xd = x & yd = y & ycd = yc
      if it lt 2 then begin
        xd[d] = !values.f_nan & yd[d] = 0 & ycd[d] = 0
      endif else begin
        xd[d] = call_function(make, !values.d_nan, imaginary(x[d]))
        yd[d] = 0
        ycd[d] = call_function(make, 0, imaginary(x[d]))
      endelse
      md = reform(xd, 64, 80) & myd = reform(yd, 64, 80) & mcd = reform(ycd, 64, 80)
      if ~array_equal(total(xd, /nan), total(yd)) || ~array_equal(total(md, 1, /nan), total(myd, 1)) || $
         ~array_equal(total(md, 2, /nan), total(myd, 2)) || $
         ~array_equal(total(xd, /nan, /cumulative), total(ycd, /cumulative)) || $
         ~array_equal(total(md, 2, /nan, /cumulative), total(mcd, 2, /cumulative)) then $
        errors_add, errors, what + 'many missing values'
    endfor
  endfor
  cpu, restore=saved_cpu
  ; A block that overflows is summed twice and gives the same infinity. A
  ; single-precision prefix that overflows makes a line look missing.
  big = replicate(1d308, 4) & big[1] = !values.d_nan
  if ~array_equal(total(big, /nan), total([1d308, 0, 1d308, 1d308])) then errors_add, errors, 'overflowing sum'
  big = [3e38, 3e38, !values.f_nan]
  if ~array_equal(total(big, /nan, /cumulative), total([3e38, 3e38, 0], /cumulative)) then $
    errors_add, errors, 'overflowing single-precision prefix'
  re = [1d308, 1d308, 1d]
  c = dcomplex(re, [!values.d_nan, 2d, 3d])
  clean = dcomplex(re, [0d, 2d, 3d])
  if ~array_equal(total(c, /nan, /cumulative), total(clean, /cumulative)) then $
    errors_add, errors, 'finite complex components after prefix overflow'
  ; A cumulative line starts with its first value: a first -0 stays -0.
  first = [-0d, 1d]
  firstc = complex([-0., 1.], [-0., 2.])
  first = total(first, /cumulative, /nan)
  firstc = total(firstc, /cumulative, /nan)
  if string(first[0], format='(f4.1)') ne '-0.0' || string(real_part(firstc[0]), format='(f4.1)') ne '-0.0' || $
     string(imaginary(firstc[0]), format='(f4.1)') ne '-0.0' then errors_add, errors, 'first -0 of a cumulative sum'

  for length = 1, 9 do begin
    lines = 4 + 2048 / length
    n = length * lines
    re = dindgen(n) / 7d & im = 3d - re
    re[[1024, n-1]] = !values.d_nan & im[[1023, n-2]] = !values.d_infinity
    x = reform(dcomplex(re, im), length, lines)
    re[[1024, n-1]] = 0d & im[[1023, n-2]] = 0d
    y = reform(dcomplex(re, im), length, lines)
    if ~array_equal(total(x, 1, /nan, /cumulative, double=0), total(y, 1, /cumulative, double=0)) then $
      errors_add, errors, 'short cumulative line of length ' + strtrim(length, 2)
  endfor

  banner_for_testsuite, 'TEST_TOTAL_LAZY_NAN', errors, /short, verb=verbose
  errors_cumul, cumul_errors, errors
  if keyword_set(test) then stop
end

pro TEST_TOTAL_STRIDE_CASE, errors, x, label
  compile_opt idl2
  ; Accumulate each line in storage order. Round the prefixes only when
  ; converting them to the result type. The last prefix is the line sum.
  dims = size(x, /dimensions)
  type = size(x, /type)
  cum = (type eq 6 || type eq 9) ? dcomplex(x) : double(x)
  for i = 1, dims[1] - 1 do cum[*,i,*] = cum[*,i-1,*] + cum[*,i,*]
  cum = fix(cum, type=type)
  sum = reform(cum[*,dims[1]-1,*], dims[0], dims[2])
  what = label + ' ' + size(x, /tname) + ' [' + strjoin(strtrim(dims, 2), ', ') + ']'
  if ~array_equal(total(x, 2), sum) || ~array_equal(total(x, 2, /nan), sum) then $
    errors_add, errors, what + ' sum'
  if ~array_equal(total(x, 2, /cumulative), cum) || ~array_equal(total(x, 2, /cumulative, /nan), cum) then $
    errors_add, errors, what + ' cumulative sum'
end

pro TEST_TOTAL_STRIDES, cumul_errors, test=test, verbose=verbose
  compile_opt idl2
  ; Strides 2-8 have dedicated code. Include longer strides and every
  ; possible remainder after processing groups of four rows.
  errors = 0
  defsysv, '!GDL', exists=is_gdl
  for stride = 2, 10 do begin
    foreach length, [1, 2, 3, 4, 5, 6, 7, 9, 13] do begin
      t = dindgen(stride, length, 2)
      ; Every partial sum is exact in both single and double precision.
      re = (t mod 13) - 6
      im = (t mod 7) - 3
      test_total_stride_case, errors, float(re), 'exact'
      test_total_stride_case, errors, re, 'exact'
      test_total_stride_case, errors, complex(re, im), 'exact'
      test_total_stride_case, errors, dcomplex(re, im), 'exact'

      ; GDL accumulates FLOAT and COMPLEX lines in double precision too.
      re = sin(t * 0.37d) * 1d3
      im = cos(t * 0.61d) * 1d2
      test_total_stride_case, errors, re, 'precision'
      test_total_stride_case, errors, dcomplex(re, im), 'precision'
      if is_gdl then begin
        test_total_stride_case, errors, float(re), 'precision'
        test_total_stride_case, errors, complex(re, im), 'precision'
      endif
    endforeach
  endfor

  banner_for_testsuite, 'TEST_TOTAL_STRIDES', errors, /short, verb=verbose
  errors_cumul, cumul_errors, errors
  if keyword_set(test) then stop
end

pro TEST_TOTAL_COMPLEX, cumul_errors, test=test, verbose=verbose

  compile_opt idl2
  errors = 0
  n = 4096L
  saved_cpu = !cpu
  cpu, tpool_nthreads=(4 < !cpu.hw_ncpu), tpool_min_elts=1, tpool_max_elts=0
  for kind = 0, 1 do begin
    re = [1d, !values.d_nan, 5d, !values.d_infinity]
    im = [2d, 3d, -!values.d_infinity, 7d]
    if kind eq 0 then c = complex(re, im) else c = dcomplex(re, im)
    m = reform(c, 2, 2)
    raw = total(c)
    if ~finite(real_part(raw), /nan) || ~finite(imaginary(raw), /infinity, sign=-1) then $
      errors_add, errors, 'unfiltered ' + size(c, /tname)
    if total(c, /nan) ne dcomplex(1, 2) || $
       ~array_equal(total(m, 1, /nan), [dcomplex(1, 2), 0]) || $
       ~array_equal(total(m, 2, /nan), [dcomplex(1, 2), 0]) then $
      errors_add, errors, 'missing complex observations in ' + size(c, /tname)
    running = dcomplex([1, 1, 6, 6], [2, 5, 5, 12])
    running_cols = reform(dcomplex([1, 1, 5, 5], [2, 5, 0, 7]), 2, 2)
    if ~array_equal(total(c, /nan, /cumulative), running) || $
       ~array_equal(total(m, 1, /nan, /cumulative), running_cols) then $
      errors_add, errors, 'missing complex components in cumulative ' + size(c, /tname)

    if kind eq 0 then x = replicate(complex(1, 2), n) else x = replicate(dcomplex(1, 2), n)
    x[0] = dcomplex(!values.d_nan, !values.d_infinity)
    expected = dcomplex(n-1, 2*(n-1))
    ; Both components sum exactly, regardless of how the work is divided.
    for run = 1, 64 do begin
      if total(x, /nan) ne expected then begin
        errors_add, errors, 'parallel /NAN sum of ' + size(x, /tname)
        break
      endif
    endfor
  endfor
  cpu, restore=saved_cpu

  banner_for_testsuite, 'TEST_TOTAL_COMPLEX', errors, /short, verb=verbose
  errors_cumul, cumul_errors, errors
  if keyword_set(test) then stop
end
; -----------------------------------------------------------------
;
pro TEST_TOTAL, help=help, test=test, verbose=verbose, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_TOTAL, help=help, test=test, verbose=verbose, no_exit=no_exit'
   return
endif 
;
cumul_errors=0
;
TEST_TOTAL_NAN_INF, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_PRECISION, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_SINGLE, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_CUMULATIVE_SINGLETON, cumul_errors
;
TEST_TOTAL_COMPLEX, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_STRIDES, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_LANES, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_NAN_FLAGS, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_LAZY_NAN, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_LARGE, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_INT, cumul_errors, test=test, verbose=verbose
;
TEST_TOTAL_DIM, cumul_errors, test=test, verbose=verbose
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_TOTAL', cumul_errors, short=short
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end

; some tests:
;code=[1,2,3,4,5,12,13,14,15] & list_type = ["UNDEFINED","BYTE","INT","LONG","FLOAT","DOUBLE","COMPLEX","STRING","STRUCT","DCOMPLEX","POINTER","OBJREF","UINT","ULONG","LONG64","ULONG64"] & for i=0,n_elements(code)-1 do begin a=fix(lindgen(10LL^8),type=code[i]) & c=[a,-a] & tic & b=total(c,/pres) & toc & print,list_type[code[i]] & help,b[-1] & end 
;% Time elapsed: 0.016649008 seconds.
;BYTE
;<Expression>    BYTE      =    0
;% Time elapsed: 0.019578934 seconds.
;INT
;<Expression>    INT       =        0
;% Time elapsed: 0.044885874 seconds.
;LONG
;<Expression>    LONG      =            0
;% Time elapsed: 0.037983894 seconds.
;FLOAT
;<Expression>    FLOAT     =       0.00000
;% Time elapsed: 0.074567080 seconds.
;DOUBLE
;<Expression>    DOUBLE    =        0.0000000
;% Time elapsed: 0.020087957 seconds.
;UINT
;<Expression>    UINT      =        0
;% Time elapsed: 0.039674997 seconds.
;ULONG
;<Expression>    ULONG     =            0
;% Time elapsed: 0.079846144 seconds.
;LONG64
;<Expression>    LONG64    =                      0
;% Time elapsed: 0.074343920 seconds.
;ULONG64
;<Expression>    ULONG64   =                      0
;IDL> 

