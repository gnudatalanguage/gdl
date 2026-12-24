; Standalone TOTAL benchmark. Run from the directory containing this file:
;   gdl -quiet -e "if ~execute('bench_total_full') then exit, status=1" > quick.csv
;   gdl -quiet -e "if ~execute('bench_total_full, /full, threads=4') then exit, status=1" > full.csv
; Compare the same profile, sample count, CPU affinity, thread settings and
; compiler flags on each revision. The default is /QUICK, THREADS=1, SAMPLES=5.
; /FULL crosses every result mode with all three NAN settings for all 11
; numeric types. It also measures keyword precedence and larger working sets.
;
; Times are median wall seconds/call and median absolute deviation. One warm-up
; batch is discarded. Each batch reuses the same input. Setup, reference sums,
; validation and printing are outside the timer. Axis "omitted" and explicit
; axis 0 both sum across the whole array. Positive axes are one-based.
; NAN=omitted measures the public default, which changed in PR 2315. Compare
; NAN=0 or NAN=1 across revisions to select the same filtering policy.
;
; Every row checks result shape, type and selected values after each batch.
; max_abs_error is the largest component error at those positions, relative to
; the reference rounded to the requested result type. A nonfinite mismatch gives
; Inf. Shape/type mismatches leave the error field empty. Differences are
; reported without suppressing later rows. A complete CSV ends with # complete.

function bench_total_full_tile, dtype, data
  compile_opt idl2
  ; Dyadic fractions have exact references. Use a different permutation for
  ; each complex component and nonnegative integers for unsigned types.
  i = lindgen(61)
  re = ((17*i mod 61) - 28) * 0.25d
  im = (((23*i+5) mod 61) - 31) * 0.25d
  if dtype eq 1 || dtype eq 12 || dtype eq 13 || dtype eq 15 then re = (17*i mod 61) mod 8
  case data of
    'finite': ; use the ordinary mixed values above
    'nonfinite': begin
      re[13] = !values.d_nan
      if dtype eq 6 || dtype eq 9 then im[37] = !values.d_infinity else re[37] = !values.d_infinity
    end
    'cancellation': begin
      re[*] = 1d
      re[0] = 1d8
      re[-1] = -1d8
      im = -re
    end
  endcase
  if dtype eq 6 || dtype eq 9 then return, fix(dcomplex(re,im), type=dtype)
  return, fix(re, type=dtype)
end

function bench_total_full_type, dtype, mode
  compile_opt idl2
  cpx = dtype eq 6 || dtype eq 9
  if strpos(mode,'/PRESERVE_TYPE') ge 0 then return, dtype
  if strpos(mode,'/INTEGER') ge 0 then return, dtype eq 15 ? 15 : 14
  case mode of
    'native': begin
      wide = dtype eq 5 || dtype eq 9 || dtype eq 14 || dtype eq 15
      if cpx then return, wide ? 9 : 6
      return, wide ? 5 : 4
    end
    'DOUBLE=0': return, cpx ? 6 : 4
    'DOUBLE=1': return, cpx ? 9 : 5
  endcase
end

pro bench_total_full_reference, tile, dims, axis, scan, mode, nan_mode, $
                               out_dims, out_type, probes, expected
  compile_opt idl2
  n = long(product(dims, /integer)) > 1L
  length = n
  stride = 1L
  if axis gt 0 then length = dims[axis-1]
  if axis gt 1 then stride = long(product(dims[0:axis-2], /integer))
  nout = scan ? n : n/length
  out_dims = 0L                        ; SIZE(scalar, /DIMENSIONS)
  if scan && n gt 1 then out_dims = dims
  if ~scan && axis gt 0 && n_elements(dims) gt 1 then begin
    out_dims = dims[where(lindgen(n_elements(dims)) ne axis-1)]
    ; A trailing singleton left by removing an axis is dropped.
    while n_elements(out_dims) gt 1 && out_dims[-1] eq 1 do out_dims = out_dims[0:-2]
  endif

  probes = [0L, 1L, stride, stride*length-1, stride*length, nout/3, nout/2, nout-2, nout-1]
  probes = (probes > 0L) < (nout-1)
  probes = probes[uniq(probes, sort(probes))]
  dtype = size(tile, /type)
  out_type = bench_total_full_type(dtype, mode)
  re = double(tile)
  im = double(imaginary(dcomplex(tile)))
  if nan_mode eq '1' then begin
    ; Reductions omit whole complex observations. Prefix sums omit individual
    ; nonfinite components, retaining their finite partners.
    if ~scan then begin
      missing = where(~finite(re) or ~finite(im), count)
      if count gt 0 then begin
        re[missing] = 0d
        im[missing] = 0d
      endif
    endif else begin
      missing = where(~finite(re), count)
      if count gt 0 then re[missing] = 0d
      missing = where(~finite(im), count)
      if count gt 0 then im[missing] = 0d
    endelse
  endif
  if out_type eq 14 || out_type eq 15 then begin
    re = double(long64(re))
    im[*] = 0d
  endif

  ; Along any axis the input repeats after at most one tile. Count each
  ; term's multiplicity to get an independent sum for a slice or a prefix.
  period = n_elements(tile)
  real_sums = dblarr(n_elements(probes))
  imag_sums = dblarr(n_elements(probes))
  for k = 0, n_elements(probes)-1 do begin
    p = probes[k]
    if scan then begin
      terms = 1 + ((p/stride) mod length)
      first = p - (terms-1)*stride
    endif else begin
      terms = length
      first = (p/stride)*stride*length + (p mod stride)
    endelse
    for j = 0, (terms < period)-1 do begin
      copies = terms/period + (j lt (terms mod period))
      idx = (first+j*stride) mod period
      real_sums[k] += copies*re[idx]
      imag_sums[k] += copies*im[idx]
    endfor
  endfor
  if out_type eq 6 || out_type eq 9 then expected = fix(dcomplex(real_sums,imag_sums), type=out_type) $
  else if out_type eq 4 || out_type eq 5 then expected = fix(real_sums, type=out_type) $
  else expected = fix(long64(real_sums), type=out_type)
end

function bench_total_full_error, got, expected
  compile_opt idl2
  a = [double(got), double(imaginary(dcomplex(got)))]
  b = [double(expected), double(imaginary(dcomplex(expected)))]
  if ~array_equal(finite(a), finite(b)) then return, !values.d_infinity
  missing = where(~finite(b), count)
  if count gt 0 then begin
    if ~array_equal(finite(a[missing], /nan), finite(b[missing], /nan)) || $
       ~array_equal(finite(a[missing], /infinity, sign=1), finite(b[missing], /infinity, sign=1)) then $
      return, !values.d_infinity
    a[missing] = 0d
    b[missing] = 0d
  endif
  return, max(abs(a-b))
end

pro bench_total_full_row, x, tile, dims, axis, scan, mode, nan_mode, data, samples
  compile_opt idl2
  bench_total_full_reference, tile, dims, axis, scan, mode, nan_mode, out_dims, out_type, probes, expected
  ; Compile the direct TOTAL call (including only the selected keywords)
  ; outside the timer. Amortize the clock over a fixed batch on small inputs.
  expr = 'total(x'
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
    else max_error = max_error > bench_total_full_error(out[probes], expected)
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
  fields = [size(x,/tname), shape, axis_name, $
            scan ? 'cumulative' : 'sum', mode, nan_mode, data, strtrim(calls,2)]
  print, format='(A,",",F0.9,",",F0.9,",",A,",",A)', strjoin(fields,','), mid, mad, status, err_text
end

pro bench_total_full_sweep, dims, types, axes, modes, nan_modes, data, samples
  compile_opt idl2
  n = long(product(dims, /integer)) > 1L
  foreach dtype, types do begin
    tile = bench_total_full_tile(dtype, data)
    if dims[0] eq 0 then x = tile[0] else x = reform(tile[lindgen(n) mod n_elements(tile)], dims)
    foreach axis, axes do begin
      for scan = 0, 1 do begin
        foreach mode, modes do begin
          foreach nan_mode, nan_modes do $
            bench_total_full_row, x, tile, dims, axis, scan, mode, nan_mode, data, samples
        endforeach
      endfor
    endforeach
  endforeach
end

pro bench_total_full, quick=quick, full=full, threads=threads, samples=samples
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
  catch, err
  if err ne 0 then begin
    reason = !error_state.msg
    catch, /cancel
    cpu, restore=saved_cpu
    !quiet = saved_quiet
    message, reason
  endif
  !quiet = 1
  cpu, tpool_nthreads=threads
  profile = keyword_set(full) ? 'full' : 'quick'
  defsysv, '!gdl', exists=is_gdl
  if is_gdl then runtime = 'gdl='+!gdl.release else runtime = 'idl='+!version.release
  print, '# bench_total_full=1  '+runtime+'  os='+!version.os+'  arch='+!version.arch
  print, '# profile='+profile+'  threads='+strtrim(!cpu.tpool_nthreads,2)+'  samples='+strtrim(samples,2)
  print, '# tpool_min_elts='+strtrim(!cpu.tpool_min_elts,2)+'  tpool_max_elts='+strtrim(!cpu.tpool_max_elts,2)
  print, 'input_type,dimensions,axis,operation,result_mode,nan,data,calls,median_seconds,mad_seconds,status,max_abs_error'

  types = [1,2,3,4,5,6,9,12,13,14,15]
  floating = [4,5,6,9]
  axes = [-1,1,2,3]
  modes = ['DOUBLE=0','DOUBLE=1','/INTEGER','/PRESERVE_TYPE']
  filters = ['omitted','0','1']
  ; The same cube covers whole, contiguous, middle and last axes, for both
  ; reductions and scans. Include native integer arithmetic and conversions.
  dims = [257,33,17]
  bench_total_full_sweep, dims, types, axes, 'native', filters, 'finite', samples
  bench_total_full_sweep, dims, types, axes, modes, '0', 'finite', samples
  if keyword_set(full) then $
    bench_total_full_sweep, dims, types, axes, modes, ['omitted','1'], 'finite', samples

  ; Matched filtering workloads, above the usual thread-pool threshold.
  foreach data, ['finite','nonfinite'] do $
    bench_total_full_sweep, [4097,33], floating, [-1,1,2], 'native', filters, data, samples
  ; Small inputs, exact blocks, and tails; plus a separate precision workload.
  bench_total_full_sweep, 0, [3,4,6], -1, 'native', '0', 'finite', samples
  foreach n, [1,31,1023,1024,1025] do $
    bench_total_full_sweep, n, [4,5], [-1,1], 'native', '0', 'finite', samples
  bench_total_full_sweep, [4097,33], [4,6], [-1,1,2], 'native', '0', 'cancellation', samples

  if keyword_set(full) then begin
    ; Exercise every legal axis of a rank-eight input, including explicit 0.
    bench_total_full_sweep, [3,4,5,6,3,4,5,2], [3,5], lindgen(10)-1, 'native', '0', 'finite', samples
    ; INTEGER takes priority over DOUBLE. PRESERVE_TYPE takes priority over
    ; both. The middle axis here has length one, even though the array does not.
    combined = ['/INTEGER+/DOUBLE','/PRESERVE_TYPE+/DOUBLE','/PRESERVE_TYPE+/INTEGER+/DOUBLE']
    bench_total_full_sweep, [129,1,17], types, axes, combined, '0', 'finite', samples
    ; Equal element counts with long and short leading axes. Both layouts run
    ; both axes, including the geometry of bench_total.pro.
    bench_total_full_sweep, [16384,256], [3,4,5,6], [1,2], 'native', '0', 'finite', samples
    bench_total_full_sweep, [256,16384], [3,4,5,6], [1,2], 'native', '0', 'finite', samples
    bench_total_full_sweep, 8388609L, [3,4,5,9], -1, 'native', ['0','1'], 'finite', samples
  endif
  cpu, restore=saved_cpu
  !quiet = saved_quiet
  print, '# complete'
end
