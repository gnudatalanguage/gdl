;
; AC 04/02/2010 under GNU GPL v2/3
;
; Test of PRODUCT, some options are mandatory
; for READFITS routine in Astron package
;
pro TEST_PRODUCT_BASIC

a=[1,2,3,4,5]

print, 'input :', a
print, PRODUCT(a)
print, PRODUCT(a,/cumul)
print, PRODUCT(a,/int)
print, PRODUCT(a,/cumul,/int)
;
print, 'Same data but with NaN ...'
;
a=FINDGEN(5)+1     
a[2]=!values.f_nan
print, 'input :', a
print, PRODUCT(a,/nan)
print, PRODUCT(a,/cumul,/nan)
print, PRODUCT(a,/int,/nan)
print, PRODUCT(a,/cumul,/int,/nan)
;
end
;
; ---------------------------
;
pro TEST_PRODUCT_1D, help=help, nan=nan, no_format=no_format
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_PRODUCT_1D, help=help, nan=nan, no_format=no_format'
   return
endif

if NOT(KEYWORD_SET(no_format)) then begin
   f4='(A,4G12)' & i4='(A,4I12)'
   fi='(A,G12)'  & i1='(A,I12)'
endif else begin
   ;; not ready in GDL (AC 11/02/2010) 
   f4='' & f1=''
   i4='' & i1=''
endelse
;
txt0='input   '
txt1='cumul   '
txt2='product '
txtNaN='(with /Nan) :'
txtNon='(NONE /Nan) :'
  vide='            :'
txt0=txt0+vide
;
print, 'Reference WITHOUT Infinity nor NaN'
;
a=FINDGEN(4)+1
;
print, format=f1, txt0, a
print, format=i4, txt1+txtNon, PRODUCT(a,/int,/cum)
print, format=i4, txt1+txtNaN, PRODUCT(a,/int,/cum,/nan)
print, format=i1, txt2+txtNon, PRODUCT(a,/int)
print, format=i1, txt2+txtNaN, PRODUCT(a,/int,/nan)
;
print, 'Running WITH Infinity OR NaN (/nan)'
;
b=a
b[1]=!values.f_infinity
if KEYWORD_SET(nan) then b[1]=!values.f_nan
;
print, format=f1, txt0, b
print, format=i4, txt1+txtNon, PRODUCT(b,/int,/cum)
print, format=i4, txt1+txtNaN, PRODUCT(b,/int,/cum,/nan)
print, format=i1, txt2+txtNon, PRODUCT(b,/int)
print, format=i1, txt2+txtNaN, PRODUCT(b,/int,/nan)
;
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------
;
pro TEST_PRODUCT_2D, dim=dim, test=test

print, 'Reference WITHOUT dim and WITHOUT Infinity nor NaN'

a=FINDGEN(2,3)+1

print, PRODUCT(a,/int)
print, PRODUCT(a,/int,/nan)
print, PRODUCT(a,/int,/cum)
print, PRODUCT(a,/int,/cum,/nan)

print, 'data WITHOUT dim and WITH Infinity nor NaN'

b=a
b[1]=!values.f_infinity

print, PRODUCT(b,/int)
print, PRODUCT(b,/int,/nan)
print, PRODUCT(b,/int,/cum)
print, PRODUCT(b,/int,/cum,/nan)

dim=1

print, 'Reference WITHOUT dim and WITHOUT Infinity nor NaN'

a=FINDGEN(2,3)+1

print, PRODUCT(a,dim,/int)
print, PRODUCT(a,dim,/int,/nan)
print, PRODUCT(a,dim,/int,/cum)
print, PRODUCT(a,dim,/int,/cum,/nan)

print, 'data WITHOUT dim and WITH Infinity nor NaN'

b=a
b[1]=!values.f_infinity

print, PRODUCT(b,dim,/int)
print, PRODUCT(b,dim,/int,/nan)
print, PRODUCT(b,dim,/int,/cum)
print, PRODUCT(b,dim,/int,/cum,/nan)
;
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------------------
;
pro TEST_PRODUCT_ALL_TYPE, test=test, nan=nan, $
                           verbose=verbose, very_verbose=very_verbose, $
                           exit_on_error=exit_on_error
; list of TYPE
; http://idlastro.gsfc.nasa.gov/idl_html_help/SIZE.html
;
a=INDGEN(5)+1
;
; not ready now, pb with INT types ...
if KEYWORD_SET(nan) then begin
   print, 'Sorry, this option is not ready now'
                                ;a[2]=!value.f_nan
endif
;
ref1=PRODUCT(a)
ref2=PRODUCT(a,/int)
ref3=PRODUCT(a,/cumul)
ref4=PRODUCT(a,/cumul,/int)
tref3=TOTAL(ref3)
tref4=TOTAL(ref4)
;
for ii=1, 15 do begin
   if ii EQ 7 then CONTINUE   ;; String
   if ii EQ 8 then CONTINUE   ;; Struc
   if ii EQ 10 then CONTINUE  ;; Pointer
   if ii EQ 11 then CONTINUE  ;; Objref
   ;;
   a=1b+INDGEN(5, type=ii)
   ;;
   err=''
   if (ABS(ref1- PRODUCT(a)) GT 1e-6) then err=err+'Erreur 1, '
   if (ABS(tref3-TOTAL(PRODUCT(a,/cumul))) GT 1e-6) then err=err+'Erreur 2, '
   if (ABS(ref2- PRODUCT(a,/int)) GT 1e-6) then err=err+'Erreur 3, '
   if (ABS(tref4-TOTAL(PRODUCT(a,/int, /cumul))) GT 1e-6) then err=err+'Erreur 4, '
   ;;
   if STRLEN(err) EQ 0 then begin
      err='None'
   endif else begin
      if KEYWORD_SET(exit_on_error) then begin
         MESSAGE, err + '(type: ' + SIZE(A,/type) + ')', /conti
         EXIT, status=1
      endif
   endelse
   ;;
   if KEYWORD_SET(verbose) then begin
      print, 'current TYPE : ', SIZE(A,/type), ', Type of Errors: ', err
   endif
   if KEYWORD_SET(very_verbose) then begin
      print, 'raw :', PRODUCT(a)
      print, '/cumul :', PRODUCT(a,/cumul)
      print, '/int :', PRODUCT(a,/int)
      print, '/int, /cumul :', PRODUCT(a,/cumul,/int)
   endif
endfor
;
if KEYWORD_SET(exit_on_error) then MESSAGE, /continue, 'All tests OK'
;
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------------------
;
pro TEST_PRODUCT_NAN
  compile_opt idl2
  x = reform([2d, !values.d_nan, 3d, 4d, 5d, 6d], 3, 2)
  for mode = 0, 1 do begin
    if mode eq 0 then begin
      all = product(x)
      cols = product(x, 1)
      run = product(x, /cumulative)
      runs = product(x, 1, /cumulative)
    endif else begin
      all = product(x, nan=0)
      cols = product(x, 1, nan=0)
      run = product(x, /cumulative, nan=0)
      runs = product(x, 1, /cumulative, nan=0)
    endelse
    if ~finite(all, /nan) || ~finite(cols[0], /nan) || cols[1] ne 120 then $
      message, 'Unfiltered product must propagate NaN'
    if run[0] ne 2 || ~array_equal(finite(run[1:*], /nan), replicate(1b, 5)) then $
      message, 'Unfiltered cumulative product must propagate NaN'
    if runs[0] ne 2 || ~array_equal(finite(runs[1:2], /nan), [1b, 1b]) || $
       ~array_equal(runs[*,1], [4d, 20d, 120d]) then message, 'Cumulative product along dimension 1'
  endfor
  if product(x, /nan) ne 720 || ~array_equal(product(x, 1, /nan), [6d, 120d]) || $
     ~array_equal(product(x, 2, /nan), [8d, 5d, 18d]) then message, 'Filtered product'
  if ~array_equal(product(x, /nan, /cumulative), reform([2d, 2d, 6d, 24d, 120d, 720d], 3, 2)) || $
     ~array_equal(product(x, 1, /nan, /cumulative), reform([2d, 2d, 6d, 4d, 20d, 120d], 3, 2)) then $
    message, 'Filtered cumulative product'
  inf = !values.d_infinity
  if ~finite(product([-inf, 2d]), /infinity, sign=-1) || ~finite(product([2d, inf]), /infinity, sign=1) || $
     product([inf, !values.d_nan, -inf], /nan) ne 1 then message, 'Infinity handling'
end

pro TEST_PRODUCT_COMPLEX
  compile_opt idl2
  saved_cpu = !cpu
  failed = 0
  for threads = 1, 2 do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    for kind = 0, 1 do begin
      z = dcomplex([2d, !values.d_nan, 5d], [0d, 3d, !values.d_infinity])
      if kind eq 0 then z = complex(z)
      unit = replicate(dcomplex(0, 1), 2)
      if kind eq 0 then unit = complex(unit)
      if product(unit) ne -1 || product(unit, /preserve_type) ne -1 || $
         product(unit, /nan, /preserve_type) ne -1 then failed = 1

      ; IDL 9.0 skips the whole complex factor when either component is missing.
      ; /INTEGER first discards the imaginary part.
      m = reform([z, z], 3, 2)
      if product(z, /nan) ne 2 || product(z, /nan, /preserve_type) ne 2 || $
         ~array_equal(product(m, 1, /nan), [2, 2]) || $
         ~array_equal(product(m, 2, /nan), [4, 1, 1]) || $
         ~array_equal(product(z, /nan, /cumulative), [2, 2, 2]) || $
         ~array_equal(product(m, 2, /nan, /cumulative), reform([2, 1, 1, 4, 1, 1], 3, 2)) then failed = 1
      if product(z, /nan, /integer) ne 10 || $
         ~array_equal(product(z, /nan, /integer, /cumulative), [2ll, 2ll, 10ll]) then failed = 1
    endfor
  endfor
  cpu, restore=saved_cpu
  if failed then message, 'Complex PRODUCT arithmetic or missing-value handling'
end

pro TEST_PRODUCT_TYPES
  compile_opt idl2
  ; Distinguish loss of DOUBLE precision from conversion to LONG64.
  x = reform([16777217d, !values.d_nan, -2.9d, 3.9d], 2, 2)
  expected = reform([16777217ll, 16777217ll, -2ll, -6ll], 2, 2)
  if ~array_equal(product(x, 1, /integer, /nan, /cumulative), expected, /no_typeconv) then $
    message, 'Dimensional integer product lost precision'

  for k = 0, 1 do begin
    u = reform([3ull, 5ull, 7ull, 11ull], 2, 2)
    if ~array_equal(product(u, /integer, nan=k), 1155ull, /no_typeconv) || $
       ~array_equal(product(u, 2, /integer, nan=k), [21ull, 55ull], /no_typeconv) || $
       ~array_equal(product(u, /integer, /cumulative, nan=k), reform([3ull, 15ull, 105ull, 1155ull], 2, 2), /no_typeconv) || $
       ~array_equal(product(u, 1, /integer, /cumulative, nan=k), reform([3ull, 15ull, 7ull, 77ull], 2, 2), /no_typeconv) then $
      message, 'ULONG64 result type with /INTEGER'
  endfor
  b = [3b, 5b, 7b]
  if ~array_equal(product(b, /preserve_type, /integer), 105b, /no_typeconv) then $
    message, 'PRESERVE_TYPE takes priority over INTEGER'
  ; IDL 9.0 returns a DOUBLE scalar in both forms.
  flat = product([3d], /cumulative)
  along = product(reform([3d], 1, 1), 2, /cumulative)
  if ~array_equal(size(flat), size(3d)) || ~array_equal(size(along), size(3d)) || $
     flat ne 3d || along ne 3d then message, 'Single-element cumulative product must be scalar'

  ; The middle prefix overflows FLOAT. Default DOUBLE arithmetic recovers
  ; the exact final power of two. PRESERVE_TYPE keeps the FLOAT overflow.
  big = 2.0^100
  x = [big, big, 1.0 / big]
  wide = product(x)
  narrow = product(x, /preserve_type)
  prefix = product(x, /preserve_type, /cumulative)
  ; The FLOAT overflows above are expected.
  void = check_math()
  if ~array_equal(wide, double(big), /no_typeconv) || ~finite(narrow, /infinity) || $
     prefix[0] ne big || ~array_equal(finite(prefix[1:2], /infinity), [1b, 1b]) then $
    message, 'Default and preserved floating-point arithmetic'

  ; Exercise the middle axis with multiple slabs and independent prefixes.
  x = reform(dindgen(12) + 1, 2, 3, 2)
  copy = x
  running = product(x, 2, /cumulative)
  expected = reform([1d, 2, 3, 8, 15, 48, 7, 8, 63, 80, 693, 960], 2, 3, 2)
  if ~array_equal(product(x, 2), reform([15d, 48, 693, 960], 2, 2)) || $
     ~array_equal(size(running, /dimensions), [2, 3, 2]) || $
     ~array_equal(running, expected) || ~array_equal(product(x + 0d, 2, /cumulative), expected) || $
     ~array_equal(x, copy) then message, 'Cumulative product of named and temporary arrays'
end

pro TEST_PRODUCT_SHMVAR
  compile_opt idl2
  if !version.os_family eq 'Windows' then return

  factors = [2d, 3d, 4d]
  prefix = [2d, 6d, 24d]
  shmmap, template=factors, get_name=name
  segment = shmvar(name)
  segment[*] = factors
  reduced = product(shmvar(name))
  reduction_ok = reduced eq 24d && array_equal(segment, factors)
  running = product(segment, /cumulative)
  named_ok = array_equal(running, prefix) && array_equal(segment, factors)
  running = product(shmvar(name), /cumulative, /integer)
  converted_ok = array_equal(running, long64(prefix), /no_typeconv) && array_equal(segment, factors)

  ; A same-type temporary becomes the result. A second view observes the
  ; prefixes and subsequent writes through either view.
  running = product(shmvar(name), /cumulative)
  plain_ok = array_equal(running, prefix) && array_equal(segment, prefix)
  segment[0] = 10d
  plain_alias = running[0] eq 10d

  segment[*] = [2d, !values.d_nan, 3d]
  running = product(shmvar(name), 1, /cumulative, /nan)
  prefix = [2d, 2d, 6d]
  nan_ok = array_equal(running, prefix) && array_equal(segment, prefix)
  running[2] = 11d
  nan_alias = segment[2] eq 11d
  running = 0
  segment = 0
  shmunmap, name
  if ~reduction_ok then message, 'Incorrect reduction of a temporary shared view'
  if ~named_ok then message, 'Incorrect cumulative PRODUCT of a named shared view'
  if ~converted_ok then message, 'Incorrect type-changing cumulative PRODUCT of a shared view'
  if ~plain_ok then message, 'Cumulative PRODUCT did not store the prefixes in the shared segment'
  if ~plain_alias then message, 'Cumulative PRODUCT lost the shared mapping'
  if ~nan_ok then message, 'Cumulative PRODUCT with /NAN did not store the prefixes in the shared segment'
  if ~nan_alias then message, 'Cumulative PRODUCT with /NAN lost the shared mapping'
end

pro TEST_PRODUCT_LANES
  compile_opt idl2
  ; Powers of two multiply exactly in any order. Counts on both sides of the
  ; switch to sixteen partial products, with every remainder after them, and
  ; of each thread's chunk check that every element is used exactly once.
  saved_cpu = !cpu
  failed = 0
  for threads = 1, 3, 2 do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    for n = 1, 82 do begin
      x = 2d ^ ((lindgen(n) mod 7) - 3)
      want = 1d
      for i = 0, n - 1 do want *= x[i]
      if product(x) ne want || product(float(x)) ne want || $
         product(float(x), /preserve_type) ne want || product(dcomplex(x, 0d)) ne want || $
         product([x, !values.d_nan], /nan) ne want || $
         ~array_equal(product(rebin(x, n, 3), 1), replicate(want, 3)) then failed = 1
    endfor
    ; A serial product overflows at the second factor. A lane tree can
    ; pair the large value with its reciprocal before that multiplication.
    foreach dtype, [4,5] do begin
      big = dtype eq 4 ? 2d^100 : 2d^1000
      length = dtype eq 4 ? 31 : 63
      x = replicate(fix(1, type=dtype), length)
      x[0:2] = [big, big, 1d/big]
      rows = rebin(x, length, 3)
      if ~finite(product(x, /preserve_type), /infinity) || $
         ~finite(product(x, /nan, /preserve_type), /infinity) || $
         ~array_equal(finite(product(rows, 1, /preserve_type), /infinity), replicate(1b, 3)) then failed = 1
    endforeach
    void = check_math()
  endfor
  cpu, restore=saved_cpu
  if failed then message, 'Product of every element around the vector width'
end

function TEST_PRODUCT_SAME_BITS, a, b, ignore_nan_sign=ignore_nan_sign
  compile_opt idl2
  if ~array_equal(size(a), size(b)) then return, 0
  case size(a, /type) of
    4: width = 4
    5: width = 8
    6: width = 8
    9: width = 16
  endcase
  bytes = width * n_elements(a)
  if keyword_set(ignore_nan_sign) then begin
    ; Compare component by component, preserving NaN payloads and signed zero.
    if size(a, /type) eq 4 || size(a, /type) eq 6 then begin
      abits = ulong(a, 0, bytes / 4)
      bbits = ulong(b, 0, bytes / 4)
      sign = '80000000'XUL
      infinity = '7f800000'XUL
    endif else begin
      abits = ulong64(a, 0, bytes / 8)
      bbits = ulong64(b, 0, bytes / 8)
      sign = '8000000000000000'XULL
      infinity = '7ff0000000000000'XULL
    endelse
    nan = (abits and (sign - 1)) gt infinity
    return, min((abits eq bbits) or (nan and ((abits xor bbits) eq sign)))
  endif
  return, array_equal(byte(a, 0, bytes), byte(b, 0, bytes))
end

pro TEST_PRODUCT_LAZY_NAN
  compile_opt idl2
  ; /NAN multiplies each block, line or slab of real data as if nothing were
  ; missing, and again, skipping, only where that product is not finite.
  ; Either way the result must be the product with the missing values
  ; replaced by one, to the bit. Blocks hold 1024 values: x[2500] is missing
  ; in the third block, x[4100:4101] (Inf and -Inf) in the fifth, and x[5999]
  ; in the tail block.
  saved_cpu = !cpu
  failed = ''
  seed = 7
  n = 6000
  x = 1d + (randomu(seed, n, /double) - 0.5d) * 1d-3
  bad = [2500, 4100, 4101, 5999]
  x[bad] = [!values.d_nan, !values.d_infinity, -!values.d_infinity, !values.d_nan]
  ; Many missing values: whole slabs and many lines are multiplied again.
  many = x
  many[lindgen(n / 5) * 5] = !values.d_nan
  ; The plain and skipping kernels may round complex products differently
  ; where the compiler contracts them into fused multiply-adds. Here complex
  ; factors are powers of two times 1, i, -1 or -i: every product is exact,
  ; so the kernels agree to the bit with any compiler.
  ; The exponents repeat every 7 values and sum to zero: no stride used here
  ; is a multiple of 7, so every line stays near 1 in magnitude.
  i = lindgen(n)
  turn = (7 * i) mod 4
  scale = 2d ^ ([1, -1, 0, 1, -1, 0, 0])[i mod 7]
  z = dcomplex(scale * ([1, 0, -1, 0])[turn], scale * ([0, 1, 0, -1])[turn])
  for threads = 1, 3, 2 do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    for set = 0, 1 do begin
      data = set ? many : x
      miss = set ? [lindgen(n / 5) * 5, bad] : bad
      for kind = 0, 4 do begin
        ; Complex: a missing component makes the element missing.
        case kind of
          0: a = data
          1: a = float(data)
          2: a = float(data)
          3: begin
            a = z
            a[miss] = dcomplex(!values.d_nan, imaginary(z[miss]))
          end
          4: begin
            a = complex(z)
            a[miss] = complex(real_part(z[miss]), !values.f_infinity)
          end
        endcase
        preserve = kind eq 2 || kind eq 4
        b = a
        b[miss] = 1
        ; Along each dimension: contiguous lines (short, of a few blocks,
        ; longer than a block), and strided lines, narrow and wide, in one
        ; slab or two.
        for shape = 0, 6 do begin
          case shape of
            0: dims = [n]
            1: dims = [100, 60]
            2: dims = [3000, 2]
            3: dims = [60, 100]
            4: dims = [3, 2000]
            5: dims = [3, 1000, 2]
            6: dims = [60, 50, 2]
          endcase
          ra = reform(a, dims)
          rb = reform(b, dims)
          if ~test_product_same_bits(product(ra, /nan, preserve_type=preserve), product(rb, preserve_type=preserve)) then $
            failed = string(set, kind, shape, threads, format='("set ", I0, ", kind ", I0, ", shape ", I0, ", threads ", I0)')
          for along = 1, n_elements(dims) do begin
            if ~test_product_same_bits(product(ra, along, /nan, preserve_type=preserve), product(rb, along, preserve_type=preserve)) then $
              failed = string(set, kind, shape, along, threads, $
                              format='("set ", I0, ", kind ", I0, ", shape ", I0, ", dimension ", I0, ", threads ", I0)')
            copy = ra
            expected = product(rb, along, /cumulative, preserve_type=preserve)
            if ~test_product_same_bits(product(ra, along, /cumulative, /nan, preserve_type=preserve), expected) || $
               ~test_product_same_bits(product(temporary(copy), along, /cumulative, /nan, preserve_type=preserve), expected) then $
              failed = string(set, kind, shape, along, threads, $
                              format='("prefix set ", I0, ", kind ", I0, ", shape ", I0, ", axis ", I0, ", threads ", I0)')
          endfor
        endfor

      endfor
    endfor

    ; Check all short prefix kernels, including the sign of zero when an
    ; otherwise clean line shares a block with a missing value.
    foreach length, [2,3,4,5,6,7,8,9,64,65,1024] do begin
      rows = replicate(1d, length, 153)
      rows[0, 1] = double('8000000000000000'xull, 0)
      rows[length-1, 142] = !values.d_nan
      fixed = rows
      fixed[length-1, 142] = 1d
      expected = product(fixed, 1, /cumulative)
      if ~test_product_same_bits(product(rows, 1, /nan, /cumulative), expected) || $
         ~test_product_same_bits(product(temporary(rows), 1, /nan, /cumulative), expected) then $
        failed = 'Short cumulative line of length ' + strtrim(length, 2)
    endforeach

    ; A block that overflows is multiplied twice and gives the same infinity,
    ; its sign included. Lanes see every sixteenth value: big[0], big[16]
    ; and big[32] meet in one partial product.
    big = replicate(1d, 5000)
    big[[0, 16, 32]] = [1d200, 1d200, -1d200]
    big[3000] = !values.d_nan
    fixed = big
    fixed[3000] = 1d
    p = product(big, /nan)
    if ~finite(p, /infinity, sign=-1) || p ne product(fixed) || $
       ~array_equal(product(reform(big, 2500, 2), 1, /nan), product(reform(fixed, 2500, 2), 1)) then $
      failed = 'overflowing block'
    f = float(big)
    f[[0, 16, 32]] = [1e20, 1e20, -1e20]
    g = float(fixed)
    g[[0, 16, 32]] = [1e20, 1e20, -1e20]
    if ~finite(product(f, /nan, /preserve_type), /infinity, sign=-1) || $
       ~array_equal(product(f, /nan, /preserve_type), product(g, /preserve_type)) || $
       ~array_equal(product(f, /nan), product(g)) then failed = 'overflowing FLOAT block'
    ; The overflows above are expected.
    void = check_math()
  endfor
  cpu, restore=saved_cpu
  if failed ne '' then message, '/NAN product differs from the product without missing values: ' + failed
end

pro TEST_PRODUCT_SHORT_LINES
  compile_opt idl2
  ; Short contiguous lines start from their first factor, four lines at a
  ; time. Apart from the sign of a NaN, the results must match those of
  ; strided lines that start from 1, including cases where a factor is
  ; infinite, NaN or a negative zero, which a complex product by 1 + 0i may
  ; change (and recover where both parts become NaN).
  saved_cpu = !cpu
  failed = ''
  seed = 13
  inf = !values.d_infinity
  nan = !values.d_nan
  re = [1d, -0d, 0d, -0d, inf, inf, nan, -inf, 2d, 0d, -inf, -3d, 0.5d]
  im = [0d, -1d, -0d, -0d, 0d, inf, 1d, nan, -0d, inf, -inf, -0d, 2d]
  lines = 4001L
  foreach threads, [1, 3] do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    foreach length, [2, 3, 5, 9] do begin
      pick = long(randomu(seed, length, lines) * n_elements(re))
      z = dcomplex(re[pick], im[pick])
      for kind = 0, 2 do begin
        case kind of
          0: a = z
          1: a = complex(z)
          2: a = re[pick]
        endcase
        b = transpose(a)
        for nan_kw = 0, 1 do $
          if ~test_product_same_bits(product(a, 1, nan=nan_kw), product(b, 2, nan=nan_kw), /ignore_nan_sign) then $
            failed = string(kind, length, nan_kw, threads, format='("kind ", I0, ", length ", I0, ", nan ", I0, ", threads ", I0)')
      endfor
    endforeach
  endforeach
  cpu, restore=saved_cpu
  if failed ne '' then message, 'Product of short contiguous lines differs from strided lines: ' + failed
end

pro TEST_PRODUCT_LAZY_LINES
  compile_opt idl2
  ; /NAN along contiguous lines multiplies a block of lines (about 1024
  ; values) at a time, the prefixes of cumulative lines too. After 8 blocks
  ; in a row with missing values (2 for complex data) the rest skips them at
  ; once: lines to the end of their chunk of 16 blocks, which share the
  ; threads; prefixes to the end. Dense missing values, then none, must give
  ; the product with the missing values replaced by one, to the bit, on any
  ; number of threads.
  saved_cpu = !cpu
  failed = ''
  seed = 5
  n = 200000L
  x = 1d + (randomu(seed, n, /double) - 0.5d) * 1d-3
  miss = lindgen(n / 14) * 7 + 3
  i = lindgen(n)
  turn = (7 * i) mod 4
  scale = 2d ^ ([1, -1, 0, 1, -1, 0, 0])[i mod 7]
  z = dcomplex(scale * ([1, 0, -1, 0])[turn], scale * ([0, 1, 0, -1])[turn])
  foreach threads, [1, 3] do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    for kind = 0, 2 do begin
      case kind of
        0: a = x
        1: a = float(x)
        2: a = z
      endcase
      preserve = kind eq 1
      a[miss] = kind eq 2 ? dcomplex(!values.d_nan, 1d) : !values.d_nan
      b = a
      b[miss] = 1
      foreach length, [3, 9, 65, 1000] do begin
        m = n / length * length
        ra = reform(a[0:m-1], length, m / length)
        rb = reform(b[0:m-1], length, m / length)
        for cumulative = 0, 1 do $
          if ~test_product_same_bits(product(ra, 1, /nan, cumulative=cumulative, preserve_type=preserve), $
                                     product(rb, 1, cumulative=cumulative, preserve_type=preserve)) then $
            failed = string(kind, length, cumulative, threads, format='("kind ", I0, ", length ", I0, ", cumulative ", I0, ", threads ", I0)')
      endforeach
    endfor
  endforeach
  cpu, restore=saved_cpu
  if failed ne '' then message, '/NAN product along contiguous lines differs: ' + failed
end

pro TEST_PRODUCT_LAZY_ROWS
  compile_opt idl2
  ; /NAN along strided lines multiplies a span at a time as if nothing were
  ; missing: rows of a slab adding up to about 1024 values (16384 for
  ; cumulative lines), at least 64 rows, or whole slabs adding up to that.
  ; Then, skipping missing values, it multiplies again the lines of the span
  ; whose running product is not finite: one by one if they are few, else
  ; all. After 8 spans in a row with missing values (2 for complex data), or
  ; an overflow, the rest skips missing values at once. Every way must give
  ; the product with the missing values replaced by one, to the bit.
  failed = ''
  seed = 3
  for c = 0, 9 do begin
    along = 0
    case c of
      0: begin
        ; Stride 4 (rows in registers), spans of 256 rows (4096 cumulative):
        ; the first row, both sides of both span edges, one later span.
        dims = [4, 9000]
        miss = [1, 4 * 255 + 2, 4 * 256 + 2, 4 * 4095 + 3, 4 * 4096 + 3, 4 * 7000]
      end
      1: begin
        ; Dense: a missing value in each of the first 12 spans, then none.
        dims = [4, 6000]
        miss = lindgen(12) * 1024 + 5
      end
      2: begin
        ; Dense cumulative lines: a missing value in each of the first 9
        ; spans of 4096 rows, then none.
        dims = [4, 40000]
        miss = lindgen(9) * 16384 + 6
      end
      3: begin
        ; Stride 6, spans of 170 rows (2730 cumulative): every line of a row
        ; in the first span, then of a row within the slab (again from the
        ; products before it), and one line later.
        dims = [6, 6000]
        miss = [6 * 200 + lindgen(6), 6 * 3000 + lindgen(6), 6 * 5500 + 4]
      end
      4: begin
        ; Stride 16, spans of 64 rows: dense for 10 spans from the second.
        dims = [16, 1000]
        miss = 16 * 64 * (lindgen(10) + 1) + 16 * 5 + 3
      end
      5: begin
        ; Stride 200, spans of 64 rows (81 cumulative): few lines, one by
        ; one, in the first row, both sides of both span edges, the last row.
        dims = [200, 300]
        miss = [7, 200 * 63 + 9, 200 * 64 + 9, 200 * 80 + 11, 200 * 81 + 11, 200 * 299 + 199]
      end
      6: begin
        ; Dimension 2: 30 slabs of 100 rows of 16, two spans a slab (cumulative lines:
        ; ten slabs a span). The first row of the second slab, then both
        ; spans of slabs 10 to 19.
        dims = [16, 100, 30]
        along = 2
        slabs = lindgen(10) + 10
        miss = [1600 + 5, slabs * 1600 + 3 * 16 + 1, slabs * 1600 + 70 * 16 + 2]
      end
      7: begin
        ; Dimension 2: 500 slabs of 10 rows of 16, six slabs a span (cumulative lines:
        ; 102). The first row of slab 3, then slabs 100 to 199.
        dims = [16, 10, 500]
        along = 2
        slabs = lindgen(100) + 100
        miss = [3 * 160 + 2, slabs * 160 + 37]
      end
      8: begin
        ; Dimension 3 of [5, 4, 3000]: stride 20, spans of 64 rows (819
        ; cumulative).
        dims = [5, 4, 3000]
        miss = [3, 20 * 64 + 19, 20 * 818 + 5, 20 * 819 + 5, 20 * 1000 + lindgen(20), 20 * 2999 + 1]
      end
      9: begin
        ; A reduction span covers 64 rows. The first and third have
        ; missing inputs in both halves of the probe. The second has one
        ; beyond the probe. Prefix products use longer spans on these data.
        dims = [65, 550]
        miss = [1, 34, 65 * 64 + 70, 65 * 128 + 3, 65 * 128 + 36, 65 * 549 + 60]
      end
    endcase
    if along eq 0 then along = n_elements(dims)
    n = product(dims, /integer)
    x = 1d + (randomu(seed, n, /double) - 0.5d) * 1d-3
    ; Exact complex factors, as in TEST_PRODUCT_LAZY_NAN: no stride used here
    ; is a multiple of 7.
    i = lindgen(n)
    turn = (7 * i) mod 4
    scale = 2d ^ ([1, -1, 0, 1, -1, 0, 0])[i mod 7]
    z = dcomplex(scale * ([1, 0, -1, 0])[turn], scale * ([0, 1, 0, -1])[turn])
    for kind = 0, 3 do begin
      case kind of
        0: begin
          a = x
          a[miss] = !values.d_nan
          a[miss[0]] = -!values.d_infinity
        end
        1: begin
          a = float(x)
          a[miss] = !values.f_nan
        end
        2: begin
          a = z
          a[miss] = dcomplex(!values.d_nan, imaginary(z[miss]))
        end
        3: begin
          a = complex(z)
          a[miss] = complex(real_part(z[miss]), !values.f_infinity)
        end
      endcase
      preserve = kind eq 1 || kind eq 3
      b = a
      b[miss] = 1
      ra = reform(a, dims)
      rb = reform(b, dims)
      for cumulative = 0, 1 do $
        if ~test_product_same_bits(product(ra, along, /nan, cumulative=cumulative, preserve_type=preserve), $
                                   product(rb, along, cumulative=cumulative, preserve_type=preserve)) then $
          failed = string(c, kind, cumulative, format='("case ", I0, ", kind ", I0, ", cumulative ", I0)')
    endfor
  endfor
  ; A line that overflows makes the rest skip missing values at once, and
  ; keeps its infinity, sign included.
  foreach dims, list([4, 3000], [16, 1000], [200, 300]) do begin
    big = replicate(1d, product(dims, /integer))
    big[[1, 1 + dims[0], 1 + 2 * dims[0]]] = [1d200, 1d200, -1d200]
    big[dims[0] * 250 + 2] = !values.d_nan
    fixed = big
    fixed[dims[0] * 250 + 2] = 1d
    for cumulative = 0, 1 do begin
      p = product(reform(big, dims), 2, /nan, cumulative=cumulative)
      if ~test_product_same_bits(p, product(reform(fixed, dims), 2, cumulative=cumulative)) || $
         ~finite(p[cumulative ? n_elements(p) - dims[0] + 1 : 1], /infinity, sign=-1) then $
        failed = 'overflowing line, stride ' + strtrim(dims[0], 2) + ', cumulative ' + strtrim(cumulative, 2)
    endfor
  endforeach
  ; The overflows above are expected.
  void = check_math()
  if failed ne '' then message, '/NAN product along strided lines differs: ' + failed
end

pro TEST_PRODUCT_STRIDES
  compile_opt idl2
  ; Products along a strided dimension multiply each line in storage order,
  ; whatever the stride (strides 2-8 have their own code) and however many
  ; rows are left after groups of four: the result is that of a plain loop,
  ; to the bit. Complex data are small Gaussian integers: their products are
  ; exact, so only the elements used are checked, not the order.
  seed = 11
  failed = ''
  for stride = 1, 10 do begin
    for length = 2, 9 do begin
      x = 1d + (randomu(seed, stride, length, 2, /double) - 0.5d) * 0.1d
      z = dcomplex(round(randomu(seed, stride, length, 2) * 4 - 2), round(randomu(seed, stride, length, 2) * 2 - 1))
      want = dblarr(stride, 2)
      zwant = dcomplexarr(stride, 2)
      run = x
      zrun = z
      for s = 0, 1 do begin
        for j = 0, stride - 1 do begin
          p = x[j, 0, s]
          q = z[j, 0, s]
          for k = 1, length - 1 do begin
            p *= x[j, k, s]
            q *= z[j, k, s]
            run[j, k, s] = p
            zrun[j, k, s] = q
          endfor
          want[j, s] = p
          zwant[j, s] = q
        endfor
      endfor
      if ~array_equal(product(x, 2), want) || ~array_equal(product(x, 2, /cumulative), run) || $
         ~array_equal(product(x + 0d, 2, /cumulative), run) || $
         ~array_equal(product(z, 2), zwant) || ~array_equal(product(z, 2, /cumulative), zrun) || $
         ~array_equal(product(z, 2, /nan), zwant) || $
         ~array_equal(product(long64(x * 3), 2, /integer), product(long64(x * 3), 2)) then $
        failed = string(stride, length, format='("stride ", I0, ", length ", I0)')
    endfor
  endfor
  if failed ne '' then message, 'Strided product differs from a plain loop: ' + failed
end

pro TEST_PRODUCT_THREADS
  compile_opt idl2
  ; The product of a whole array is the same, to the bit, on any number of
  ; threads: chunks have a fixed size (16384 values) and are combined in
  ; order. Products that overflow part way must not turn into NaN or a finite
  ; value depending on where a thread's chunk ends.
  saved_cpu = !cpu
  seed = 13
  n = 70001
  x = 1d + (randomu(seed, n, /double) - 0.5d) * 1d-3
  y = x
  y[[5, 20000, 20001, 50000]] = [!values.d_nan, !values.d_infinity, !values.d_nan, -!values.d_infinity]
  z = dcomplex(x, (randomu(seed, n, /double) - 0.5d) * 1d-3)
  zy = z
  zy[[7, 33000]] = dcomplex(!values.d_nan, 0d)
  big = replicate(1d, n)
  big[0:1] = 1d300
  big[n-2:n-1] = 1d-300
  w = 3ll + lindgen(n) mod 5
  results = list()
  foreach threads, [1, 2, 3, 4, 7] do begin
    cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
    results.add, list(product(x), product(float(x), /preserve_type), product(y, /nan), $
                      product(float(y), /nan, /preserve_type), product(z), product(zy, /nan), $
                      product(big), product(w, /integer))
  endforeach
  cpu, restore=saved_cpu
  void = check_math()
  failed = ''
  for t = 1, n_elements(results) - 1 do $
    for k = 0, n_elements(results[0]) - 1 do begin
      a = (results[0])[k]
      b = (results[t])[k]
      if size(a, /type) eq 14 then same = a eq b else same = test_product_same_bits(a, b)
      if ~same then failed = 'case ' + strtrim(k, 2) + ', run ' + strtrim(t, 2)
    endfor
  if failed ne '' then message, 'Whole-array product depends on the number of threads: ' + failed
end

pro TEST_PRODUCT_NAN_FLAGS
  compile_opt idl2
  ; Check the user-visible diagnostics in a second session. The first group
  ; has only exceptions from missing values (Inf * 0, a small or a large
  ; component of a missing complex value, a finiteness test on a NaN), in
  ; products of lines, slabs and the whole array.
  ; The second has real range errors and an invalid operation after an
  ; overflow. The input redirection needs a Unix shell. On macOS
  ; GET_PATH_TO_EXE() reads GDL_BUILD_EXECUTABLE, which ctest sets: without
  ; it, skip.
  if !version.os_family eq 'Windows' then return
  exe = getenv('GDL_BUILD_EXECUTABLE')
  if exe eq '' then exe = get_path_to_exe()
  if exe eq '' || ~file_test(exe, /executable) then begin
    message, /continue, 'GDL executable not found: skipped'
    return
  endif
  file = filepath('product_nan_flags_' + strtrim(randomu(seed, /ulong), 2) + '.pro', /tmp)
  lines = ['!except = 2', 'cpu, tpool_nthreads=3, tpool_min_elts=1, tpool_max_elts=0', $
           'b = replicate(1d, 64, 64) & b[3, 5] = !values.d_infinity & b[19, 5] = 0d & b[3, 6] = 0d', $
           'b[40, 40] = !values.d_nan & f = float(b) & c = dcomplex(b, 0d)', $
           'x = product(b, /nan) & x = product(b, 1, /nan) & x = product(b, 2, /nan)', $
           'x = product([!values.d_infinity, 0d], /nan) & x = product([0d, !values.d_infinity, 1d300, 1d300], /nan)', $
           'x = product(b, 2, /nan, /cumulative) & x = product(f, 2, /nan, /cumulative, /preserve_type)', $
           'x = product(b, /integer, /nan) & x = product(f, 1, /integer, /nan)', $
           'x = product(f, /nan, /preserve_type) & x = product(f, 1, /nan) & x = product(f, 2, /nan, /preserve_type)', $
           'x = product(c, /nan) & x = product(c, 1, /nan) & x = product(c, 2, /nan)', $
           'c = dcomplex(replicate(1d, 3000, 2), 0d) & c[5] = dcomplex(!values.d_nan, 0d)', $
           'x = product(c, 2, /nan, /cumulative) & x = product(c, 1, /nan, /cumulative)', $
           'g = replicate(complex(1., 0.), 2, 64) & g[1, 0] = 1e-30 & g[1, 1] = complex(1e-30, !values.f_nan)', $
           'x = product(g, 2, /nan, /preserve_type)', $
           'g = complex([1e30, 1e30], [0., !values.f_nan])', $
           'if product(g, /nan, /preserve_type) ne complex(1e30, 0.) then exit, status=1', $
           'g = replicate(complex(1., 0.), 2, 64) & g[1, 0] = 1e30 & g[1, 1] = complex(1e30, !values.f_nan)', $
           'x = product(g, 2, /nan, /preserve_type) & x = product(transpose(g), 1, /nan, /preserve_type)', $
           "print, 'PRODUCT_EXPECT_FLAGS'", $
           'x = product([1d-200, 1d-200, !values.d_nan], /nan)', $
           'x = product(reform([1d, 1d, 1d-200, 1d-200], 2, 2), 1, /nan)', $
           'x = product([1d300, 1d300, 0d, !values.d_nan], /nan)', $
           'x = product(reform([1d300, 1d300, 1d, 1d, !values.d_infinity, 0d, 1d, 1d], 4, 2), 1, /nan)', $
           "print, 'PRODUCT_NAN_FLAGS_OK'", 'exit, status=0']
  openw, lun, file, /get_lun
  printf, lun, lines, format='(A)'
  free_lun, lun
  spawn, ['/bin/sh', '-c', 'exec "$1" -quiet < "$2" 2>&1', 'sh', exe, file], out, /noshell, exit_status=status
  file_delete, file, /quiet
  log = strjoin(out, string(10b))
  split = strpos(log, 'PRODUCT_EXPECT_FLAGS')
  failed = ''
  if status ne 0 || split lt 0 || strpos(log, 'PRODUCT_NAN_FLAGS_OK') lt 0 || strpos(log, 'Execution halted') ge 0 then begin
    failed = '/NAN commands failed in a second session'
  endif else if strpos(strmid(log, 0, split), 'arithmetic error') ge 0 then begin
    failed = '/NAN reported an exception from a missing value'
  endif else if total(strpos(out, 'Floating illegal operand') ge 0) ne 1 || $
                total(strpos(out, 'Floating overflow') ge 0) ne 2 || $
                total(strpos(out, 'Floating underflow') ge 0) ne 2 then begin
    ; Underflows in a whole array and a worker line. Overflows with and without Inf * 0.
    failed = '/NAN reported the wrong exceptions from retained values'
  endif
  if failed ne '' then begin
    print, log
    message, failed
  endif
end

; SA: for inclusion in the "make check" rule
pro TEST_PRODUCT
  TEST_PRODUCT_BASIC
  TEST_PRODUCT_ALL_TYPE, /exit_on_error
  TEST_PRODUCT_NAN
  TEST_PRODUCT_COMPLEX
  TEST_PRODUCT_TYPES
  TEST_PRODUCT_SHMVAR
  TEST_PRODUCT_LANES
  TEST_PRODUCT_LAZY_NAN
  TEST_PRODUCT_LAZY_ROWS
  TEST_PRODUCT_LAZY_LINES
  TEST_PRODUCT_SHORT_LINES
  TEST_PRODUCT_STRIDES
  TEST_PRODUCT_THREADS
  TEST_PRODUCT_NAN_FLAGS
end
