; Standalone PRODUCT benchmark. Run in this directory:
;   gdl -quiet -e "if ~execute('bench_product') then exit, status=1" > quick.csv
;   gdl -quiet -e "if ~execute('bench_product, /full, threads=4') then exit, status=1" > full.csv
; Compare revisions with the same CPU affinity, thread settings and compiler flags.
; Default: /QUICK, THREADS=1, SAMPLES=5. Times are median wall seconds per call
; and median absolute deviation. Setup, warm-up and validation are untimed.
; Axis 'omitted' and axis 0 reduce the whole array. Positive axes are one-based.
; Rows report shape, type or value mismatches and continue. Look for # complete
; at EOF. max_abs_error compares sampled output components with an exact reference.

function bench_product_input, dims, dtype, data
  compile_opt idl2
  n = 1L
  foreach extent, dims do n *= extent > 1L
  if data eq 'overflow' || data eq 'underflow' then begin
    factor = data eq 'overflow' ? 2d : 0.5d
    return, reform(replicate(fix(factor, type=dtype), n), dims)
  endif
  if data eq 'wrap' then return, reform(fix(3L + 2L*(lindgen(n) mod 7), type=dtype), dims)
  ; Balanced powers of two and quarter turns keep the clean floating products
  ; exact across the benchmark shapes, even on long lines and in SIMD lanes.
  i = lindgen(61)
  magnitude = replicate(1d, 61)
  magnitude[where(i mod 4 eq 1)] = 2d
  magnitude[where(i mod 4 eq 3)] = 0.5d
  sign = 1d - 2d * ((17*i mod 61) lt 25)
  complex_input = dtype eq 6 || dtype eq 9
  if complex_input then begin
    quarter = (23*i mod 61) lt 33
    tile = dcomplex(magnitude*sign*(1-quarter), magnitude*sign*quarter)
  endif else if dtype eq 4 || dtype eq 5 then begin
    tile = magnitude*sign
  endif else if dtype eq 1 || dtype eq 12 || dtype eq 13 || dtype eq 15 then begin
    tile = 1L - (i eq 11)
  endif else begin
    tile = sign
  endelse
  tile = fix(tile, type=dtype)
  if dims[0] eq 0 then return, tile[0]
  x = reform(tile[lindgen(n) mod 61], dims)
  if data eq 'sparse' || data eq 'dense' || data eq 'scattered' then begin
    if data eq 'scattered' then begin
      seed = 1075L
      bad = where(randomu(seed, n, /double) lt 1d/7d, nbad)
      if nbad eq 0 then return, x
    endif else begin
      step = data eq 'sparse' ? 4099L : 7L
      bad = 13L + step*lindgen(1L+(n-14L)/step)
    endelse
    ; Use NaNs with a finite real partner in complex data. Real data alternate
    ; NaN and infinity so filtered and unfiltered results can both be checked.
    if complex_input then x[bad] = dcomplex(2d, !values.d_nan) else begin
      x[bad] = !values.d_nan
      x[bad[0:*:2]] = !values.d_infinity
    endelse
  endif
  return, x
end

; Exact product of the selected factors. A finite floating factor has the
; form 2^e * i^q. Count exponents and quarter turns using integer sums.
; /INTEGER discards the imaginary part before filtering and truncation.
function bench_product_reference, factors, out_type, skip, scan
  compile_opt idl2
  re = double(factors)
  im = double(imaginary(dcomplex(factors)))
  cpx = out_type eq 6 || out_type eq 9
  integral = ~cpx && out_type ne 4 && out_type ne 5
  if integral then im[*] = 0d
  missing = where(~finite(re) or ~finite(im), nbad)
  if nbad gt 0 && skip then begin
    re[missing] = 1d
    im[missing] = 0d
  endif
  ; The first prefix is a copy, including the finite partner of a NaN.
  if scan && n_elements(re) eq 1 && cpx then return, fix(dcomplex(re,im), type=out_type)
  if integral then re = double(long64(re))
  if nbad gt 0 && ~skip then begin
    if cpx then return, dcomplex(!values.d_nan, !values.d_nan)
    if total(finite(re, /nan), /integer) gt 0 then return, !values.d_nan
    if total(re lt 0d, /integer) mod 2 then return, -!values.d_infinity
    return, !values.d_infinity
  endif
  if total((re eq 0d) and (im eq 0d), /integer) gt 0 then return, fix(0, type=out_type)
  magnitude = abs(re) + abs(im)
  exponent = total(magnitude eq 2d, /integer) - total(magnitude eq 0.5d, /integer)
  turns = (2*total(re lt 0d, /integer) + total(im gt 0d, /integer) + 3*total(im lt 0d, /integer)) mod 4
  unit_re = [1d, 0d, -1d, 0d]
  unit_im = [0d, 1d, 0d, -1d]
  scale = 2d ^ exponent
  if cpx then return, fix(dcomplex(scale*unit_re[turns], scale*unit_im[turns]), type=out_type)
  return, fix(scale*unit_re[turns], type=out_type)
end

pro bench_product_expected, x, axis, scan, mode, nan_mode, data, out_dims, out_type, probes, expected
  compile_opt idl2
  n = n_elements(x)
  dims = size(x, /dimensions)
  length = n
  stride = 1L
  if axis gt 0 then length = dims[axis-1]
  if axis gt 1 then for j=0,axis-2 do stride *= dims[j]
  nout = scan ? n : n/length
  out_dims = 0L
  if scan && n gt 1 then out_dims = dims
  if ~scan && axis gt 0 && n_elements(dims) gt 1 then begin
    out_dims = dims[where(lindgen(n_elements(dims)) ne axis-1)]
    while n_elements(out_dims) gt 1 && out_dims[-1] eq 1 do out_dims = out_dims[0:-2]
  endif
  dtype = size(x, /type)
  if strpos(mode,'/PRESERVE_TYPE') ge 0 then out_type = dtype $
  else if strpos(mode,'/INTEGER') ge 0 then out_type = dtype eq 15 ? 15 : 14 $
  else out_type = dtype eq 6 || dtype eq 9 ? 9 : 5

  probes = [0L, 1L, 13L, stride, stride*length-1, stride*length, nout/3, nout/2, nout-2, nout-1]
  probes = (probes > 0L) < (nout-1)
  probes = probes[uniq(probes, sort(probes))]
  expected = make_array(n_elements(probes), type=out_type)
  foreach p, probes, k do begin
    if scan then begin
      terms = 1L + ((p/stride) mod length)
      first = p - (terms-1)*stride
    endif else begin
      terms = length
      first = (p/stride)*stride*length + (p mod stride)
    endelse
    factors = x[first:first+(terms-1)*stride:stride]
    if data eq 'wrap' then begin
      ; Unsigned multiplication retains the low bits at all result widths.
      pbits = 1ull
      foreach factor, factors do pbits *= ulong64(factor)
      expected[k] = fix(pbits, type=out_type)
    endif else expected[k] = bench_product_reference(factors, out_type, nan_mode eq '1', scan)
  endforeach
end

function bench_product_error, got, expected
  compile_opt idl2
  dtype = size(expected, /type)
  if dtype ne 4 && dtype ne 5 && dtype ne 6 && dtype ne 9 then begin
    ; Take the integer difference before conversion so a one-bit error in
    ; a 64-bit product survives the comparison.
    distance = ulong64(got) - ulong64(expected)
    below = where(got lt expected, count)
    if count gt 0 then distance[below] = ulong64(expected[below]) - ulong64(got[below])
    return, double(max(distance))
  endif
  a = [double(got), double(imaginary(dcomplex(got)))]
  b = [double(expected), double(imaginary(dcomplex(expected)))]
  if ~array_equal(finite(a), finite(b)) then return, !values.d_infinity
  missing = where(~finite(b), nbad)
  if nbad gt 0 then begin
    if ~array_equal(finite(a[missing], /nan), finite(b[missing], /nan)) || $
       ~array_equal(finite(a[missing], /infinity, sign=1), finite(b[missing], /infinity, sign=1)) then $
      return, !values.d_infinity
    a[missing] = 0d
    b[missing] = 0d
  endif
  return, max(abs(a-b))
end

pro bench_product_row, x, dims, axis, scan, mode, nan_mode, data, samples
  compile_opt idl2
  bench_product_expected, x, axis, scan, mode, nan_mode, data, out_dims, out_type, probes, expected
  expr = 'product(x'
  if axis ge 0 then expr += ',' + strtrim(axis,2)
  if scan then expr += ',/cumulative'
  if mode ne 'native' then expr += ',' + strjoin(strsplit(mode,'+',/extract),',')
  if nan_mode ne 'omitted' then expr += ',nan=' + nan_mode
  expr += ')'
  calls = (262144L / n_elements(x) > 1L) < 1024L
  batch = 'start=systime(1) & for call=1L,calls do out='+expr+' & elapsed=systime(1)-start'
  times = dblarr(samples)
  max_error = 0d
  status = 'ok'
  for s = 0L, samples do begin
    out = 0
    if ~execute(batch) then message, 'Failed to time '+expr
    if s gt 0 then times[s-1] = elapsed / calls
    if ~array_equal(size(out,/dimensions), out_dims) then status = 'shape' $
    else if size(out,/type) ne out_type then status = 'type' $
    else max_error = max_error > bench_product_error(out[probes], expected)
  endfor
  err_text = ''
  if status eq 'ok' then begin
    err_text = strtrim(string(max_error,format='(G16.9)'),2)
    if max_error ne 0 then status = 'value'
  endif
  mid = median(times, /even)
  mad = median(abs(times-mid), /even)
  shape = dims[0] eq 0 ? 'scalar' : strjoin(strtrim(dims,2),'x')
  axis_name = axis lt 0 ? 'omitted' : strtrim(axis,2)
  fields = [size(x,/tname), shape, axis_name, scan ? 'cumulative' : 'product', mode, nan_mode, data, strtrim(calls,2)]
  print, format='(A,",",F0.9,",",F0.9,",",A,",",A)', strjoin(fields,','), mid, mad, status, err_text
end

pro bench_product_sweep, dims, types, axes, modes, filters, data, samples
  compile_opt idl2
  foreach dtype, types do begin
    x = bench_product_input(dims, dtype, data)
    foreach axis, axes do begin
      for scan = 0, 1 do begin
        foreach mode, modes do begin
          foreach filter, filters do bench_product_row, x, dims, axis, scan, mode, filter, data, samples
        endforeach
      endfor
    endforeach
  endforeach
end

pro bench_product, quick=quick, full=full, threads=threads, samples=samples
  compile_opt idl2
  on_error, 2
  if keyword_set(full) && keyword_set(quick) then message, 'Choose either /QUICK or /FULL.'
  if n_elements(threads) eq 0 then threads = 1L
  if n_elements(samples) eq 0 then samples = 5L
  if n_elements(samples) ne 1 || n_elements(threads) ne 1 then message, 'SAMPLES and THREADS must be scalars.'
  if samples lt 1 || samples ne long(samples) || threads lt 1 || threads ne long(threads) then $
    message, 'SAMPLES and THREADS must be positive integers.'
  saved_cpu = !cpu
  saved_quiet = !quiet
  saved_except = !except
  catch, err
  if err ne 0 then begin
    reason = !error_state.msg
    catch, /cancel
    cpu, restore=saved_cpu
    !quiet = saved_quiet
    !except = saved_except
    message, reason
  endif
  !quiet = 1
  !except = 0
  cpu, tpool_nthreads=threads
  profile = keyword_set(full) ? 'full' : 'quick'
  defsysv, '!gdl', exists=is_gdl
  if is_gdl then runtime = 'gdl='+!gdl.release else runtime = 'idl='+!version.release
  print, '# bench_product=1  '+runtime+'  os='+!version.os+'  arch='+!version.arch
  print, '# profile='+profile+'  threads='+strtrim(!cpu.tpool_nthreads,2)+'  samples='+strtrim(samples,2)
  print, '# tpool_min_elts='+strtrim(!cpu.tpool_min_elts,2)+'  tpool_max_elts='+strtrim(!cpu.tpool_max_elts,2)
  print, 'input_type,dimensions,axis,operation,result_mode,nan,data,calls,median_seconds,mad_seconds,status,max_abs_error'

  types = [1,2,3,4,5,6,9,12,13,14,15]
  floating = [4,5,6,9]
  filters = ['omitted','0','1']
  axes = [-1,1,2,3]
  bench_product_sweep, [257,33,17], types, axes, 'native', filters, 'finite', samples
  modes = ['/INTEGER','/PRESERVE_TYPE']
  more_filters = keyword_set(full) ? filters : ['0']
  bench_product_sweep, [257,33,17], types, axes, modes, more_filters, 'finite', samples
  ; Same geometry across filter densities, with four blocks per contiguous line.
  foreach data, ['finite','sparse','dense'] do $
    bench_product_sweep, [4097,33], floating, [-1,1,2], 'native', ['0','1'], data, samples
  bench_product_sweep, 0L, [3,4,6], -1, 'native', '0', 'finite', samples
  ; Positive factors give an exact exponent at every prefix. The long axes
  ; force genuine range errors even when the input has no missing values.
  foreach data, ['overflow','underflow'] do $
    bench_product_sweep, [4097,4], [4,5], [-1,1], '/PRESERVE_TYPE', ['0','1'], data, samples
  foreach n, [1,1023,1024,1025] do $
    bench_product_sweep, n, [4,5], [-1,1], 'native', '1', 'finite', samples
  ; Axis 1 reduces short contiguous lines; axis 2 uses the same size as a stride.
  foreach n, [2,3,4,5,6,7,8,9,31,32,33,63,64,65] do $
    bench_product_sweep, [n,2048], [4,5,6], [1,2], '/PRESERVE_TYPE', ['0','1'], 'finite', samples

  if keyword_set(full) then begin
    ; Reduce many independent slabs at stride 3, then wide complex rows
    ; with scattered missing factors in both reductions and prefix products.
    foreach length, [4,17,64] do $
      bench_product_sweep, [3,length,2048], [3,9], 2, 'native', '0', 'finite', samples
    ; Complex rows up to stride 31 keep their prefix products in registers.
    foreach n, [5,8,16,24,32] do $
      bench_product_sweep, [n,16384], [6,9], 2, 'native', ['0','1'], 'finite', samples
    bench_product_sweep, [8191,33], [6,9], 2, 'native', '1', 'scattered', samples
    bench_product_sweep, [3,4,5,6,3,4,5,2], [3,9], lindgen(10)-1, 'native', '0', 'finite', samples
    bench_product_sweep, [129,1,17], types, axes, '/PRESERVE_TYPE+/INTEGER', '1', 'finite', samples
    bench_product_sweep, [4097,33], floating, [-1,1,2], modes, '1', 'sparse', samples
    bench_product_sweep, [65,23], [1,2,3,12,13,14,15], [-1,1,2], modes, '0', 'wrap', samples
    bench_product_sweep, [16384,256], [4,5,9], [1,2], 'native', '0', 'finite', samples
    bench_product_sweep, [256,16384], [4,5,9], [1,2], 'native', '0', 'finite', samples
    bench_product_sweep, 4194305L, [4,5,9], -1, 'native', ['0','1'], 'finite', samples
  endif
  cpu, restore=saved_cpu
  !quiet = saved_quiet
  !except = saved_except
  print, '# complete'
end
