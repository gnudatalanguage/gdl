; Standalone GDL benchmark for comparing Eigen-enabled builds. From this directory:
;   gdl -quiet -e "if execute('bench_eigen') eq 0 then exit, status=1" > quick.csv
;   gdl -quiet -e "if execute('bench_eigen, /full') eq 0 then exit, status=1" > full.csv
; The default quick profile runs every operation. /FULL adds larger workloads,
; including several simultaneously live arrays of up to 2 GiB each. A full run
; used about 11 GiB of resident memory on arm64 macOS with one thread.
; THREADS defaults to 1 and SAMPLES to 5. To compare revisions, use the same
; machine, build flags, profile, thread count and sample count for both runs.
; Each CSV row reports the median wall time per call and the median absolute
; deviation, in seconds. One warm-up is discarded for each row. Input setup
; and validation are outside the timer. Shapes are in GDL dimension order.
; Lines starting with # are metadata. A complete run ends with # complete.

pro bench_eigen_row, name, variant, dtype, shape, times
  compile_opt idl2
  measured = times[1:*]
  mid = median(measured, /even)
  mad = median(abs(measured-mid), /even)
  print, format='(7A,",",F14.9,",",F14.9)', name, ',', variant, ',', dtype, ',', shape, mid, mad
end

function bench_eigen_shape, dims
  compile_opt idl2
  return, strjoin(strtrim(dims, 2), 'x')
end

pro bench_eigen_vectors, n, dtype, samples
  compile_opt idl2
  ; Matched operand types avoid implicit conversion. Length n-1 exercises
  ; reverse subtraction when GDL uses the shorter right operand for the result.
  a = make_array(n, type=dtype, value=3)
  b = make_array(n, type=dtype, value=2)
  scalar = b[0]
  dtype_name = size(a, /tname)
  shape = bench_eigen_shape(n)
  times = dblarr(samples+1)
  names = ['ADD','SUBTRACT','MULTIPLY','ADD','SUBTRACT','MULTIPLY','SUBTRACT','SUBTRACT']
  modes = ['array-array','array-array','array-array','array-scalar','array-scalar', $
           'array-scalar','scalar-array','longer-left']
  expected = [5,1,6,5,1,6,-1,1]
  for reuse=0,1 do begin
    for op=0,7 do begin
      if op eq 7 then b = make_array(n-1, type=dtype, value=2)
      dims = shape
      if op eq 7 then dims += ';' + bench_eigen_shape(n-1)
      if reuse then mode = modes[op] + '/temporary' else mode = modes[op] + '/new'
      for s=0,samples do begin
        out = 0
        if reuse then begin
          if op eq 7 then work = b else work = a
          start = systime(1)
          case op of
            0: out = temporary(work) + b
            1: out = temporary(work) - b
            2: out = temporary(work) * b
            3: out = temporary(work) + scalar
            4: out = temporary(work) - scalar
            5: out = temporary(work) * scalar
            6: out = scalar - temporary(work)
            7: out = a - temporary(work)
          endcase
        endif else begin
          start = systime(1)
          case op of
            0: out = a + b
            1: out = a - b
            2: out = a * b
            3: out = a + scalar
            4: out = a - scalar
            5: out = a * scalar
            6: out = scalar - a
            7: out = a - b
          endcase
        endelse
        times[s] = systime(1) - start
        if n_elements(out) ne n-(op eq 7) || out[-1] ne expected[op] then message, names[op]+' result mismatch'
      endfor
      bench_eigen_row, names[op], mode, dtype_name, dims, times
    endfor
    if reuse eq 0 then b = make_array(n, type=dtype, value=2)
  endfor
end

pro bench_eigen_product, rows, inner, cols, dtype, samples, skinny=skinny
  compile_opt idl2
  ; A[n,k] # B[k,m]. Pretranspose operands so every mode computes the
  ; same rectangular product. The large skinny case needs no transposed copy.
  if keyword_set(skinny) then begin
    a = make_array(rows, inner, type=dtype, value=3)
    b = make_array(inner, cols, type=dtype, value=2)
  endif else begin
    a = fix((lindgen(rows,inner) mod 19)-9, type=dtype)
    b = fix((lindgen(inner,cols) mod 13)-6, type=dtype)
    if dtype eq 6 || dtype eq 9 then begin
      a += complex(0,1)
      b -= complex(0,2)
    endif
    at = transpose(a)
    bt = transpose(b)
  endelse
  names = ['MATRIX_MULTIPLY','MATRIX_MULTIPLY','MATRIX_MULTIPLY','MATRIX_MULTIPLY','OPERATOR #','OPERATOR ##']
  modes = ['plain','ATRANSPOSE','BTRANSPOSE','ATRANSPOSE+BTRANSPOSE','plain','reversed-operands']
  shape_a = bench_eigen_shape([rows,inner])
  shape_b = bench_eigen_shape([inner,cols])
  shape_at = bench_eigen_shape([inner,rows])
  shape_bt = bench_eigen_shape([cols,inner])
  shapes = [shape_a+';'+shape_b, shape_at+';'+shape_b, shape_a+';'+shape_bt, $
            shape_at+';'+shape_bt, shape_a+';'+shape_b, shape_b+';'+shape_a]
  expect = total(a[rows-1,*] * b[*,cols-1], /double)
  times = dblarr(samples+1)
  last = keyword_set(skinny) ? 0 : 5
  for op=0,last do begin
    for s=0,samples do begin
      out = 0
      start = systime(1)
      case op of
        0: out = matrix_multiply(a,b)
        1: out = matrix_multiply(at,b,/atranspose)
        2: out = matrix_multiply(a,bt,/btranspose)
        3: out = matrix_multiply(at,bt,/atranspose,/btranspose)
        4: out = a # b
        5: out = b ## a
      endcase
      times[s] = systime(1) - start
      error = abs(out[-1]-expect)
      if ~array_equal(size(out,/dimensions), [rows,cols]) || ~finite(error) || error gt 0.01d then $
        message, names[op]+' result mismatch'
    endfor
    bench_eigen_row, names[op], modes[op], size(a,/tname), shapes[op], times
  endfor
end

pro bench_eigen_dense, n, samples
  compile_opt idl2
  ; Symmetric, strictly diagonally dominant, with a known solution e_0.
  a = dblarr(n,n)
  j = dindgen(n)
  for i=0,n-1 do a[*,i] = 1d / (1d + abs(j-i))^3
  rhs = reform(a[*,0])
  target = dblarr(n)
  target[0] = 1d
  shape = bench_eigen_shape([n,n])
  names = ['INVERT','LA_ELMHES','LA_TRIRED','CHOLDC','CHOLSOL','LA_CHOLDC','LA_CHOLSOL']
  variants = ['EIGEN','plain','plain','plain','factored','lower','factored']
  times = dblarr(samples+1)
  for op=0,n_elements(names)-1 do begin
    for s=0,samples do begin
      out = 0
      if op eq 2 || op eq 3 || op eq 5 then work = a
      start = systime(1)
      case op of
        0: out = invert(a, /eigen)
        1: out = la_elmhes(a)
        2: la_trired, work, diag, subdiag
        3: choldc, work, p
        4: out = cholsol(work, p, rhs)
        5: la_choldc, work
        6: out = la_cholsol(work, rhs)
      endcase
      times[s] = systime(1) - start
      case op of
        0: error = abs(total(out[*,0]*rhs,/double)-1d)
        1: error = abs(total(out[lindgen(n)*(n+1)],/double)-n)
        2: error = abs(total(diag,/double)-n)
        3: error = abs(p[0]-1d)
        4: error = max(abs(out-target))
        5: error = abs(work[0]-1d)
        6: error = max(abs(out-target))
      endcase
      if ~finite(error) || error gt 1d-7 then message, names[op]+' result mismatch'
    endfor
    bench_eigen_row, names[op], variants[op], 'DOUBLE', shape, times
  endfor
end

pro bench_eigen_least_squares, cols, rows, samples
  compile_opt idl2
  a = dblarr(cols,rows)
  x = (dindgen(rows)+0.5d) * !dpi / rows
  for i=0,cols-1 do a[i,*] = cos(i*x)
  ; Two right-hand sides with known solutions (two different unit vectors).
  b = dblarr(2,rows)
  b[0,*] = a[1,*]
  b[1,*] = a[cols-1,*]
  target = dblarr(2,cols)
  target[0,1] = 1d
  target[1,cols-1] = 1d
  times = dblarr(samples+1)
  shape = bench_eigen_shape([cols,rows])+';'+bench_eigen_shape([2,rows])
  ; Methods 2 and 3 select the same SVD implementation.
  foreach method, [0,1,3] do begin
    for s=0,samples do begin
      out = 0
      start = systime(1)
      out = la_least_squares(a, b, method=method)
      times[s] = systime(1) - start
      error = max(abs(out-target))
      if ~finite(error) || error gt 1d-7 then message, 'LA_LEAST_SQUARES result mismatch'
    endfor
    bench_eigen_row, 'LA_LEAST_SQUARES', 'METHOD='+strtrim(method,2), 'DOUBLE', shape, times
  endforeach
end

pro bench_eigen_sparse, n, samples
  compile_opt idl2
  ; A tridiagonal system with 3*n-2 nonzeros. Some GDL versions retain
  ; the native sparse matrices until the process exits.
  a = dblarr(n,n)
  diagonal = lindgen(n)*(n+1)
  a[diagonal] = 4d
  a[diagonal[0:n-2]+1] = -1d
  a[diagonal[1:*]-1] = -1d
  ones = replicate(1d,n)
  rhs = replicate(2d,n)
  rhs[0] = 3d
  rhs[-1] = 3d
  shape = bench_eigen_shape([n,n])
  band = 'nnz='+strtrim(3*n-2,2)
  names = ['SPRSIN','FULSTR','SPRSTP','SPRSAX','SPRSAB','LINBCG']
  times = dblarr(samples+1)
  for op=0,n_elements(names)-1 do begin
    for s=0,samples do begin
      out = 0
      if op eq 5 then guess = dblarr(n)
      start = systime(1)
      case op of
        0: sparse = sprsin(a)
        1: out = fulstr(sparse)
        2: transposed = sprstp(sparse)
        3: out = sprsax(sparse, ones)
        4: product = sprsab(sparse, transposed)
        5: out = linbcg(sparse, rhs, guess)
      endcase
      times[s] = systime(1) - start
      case op of
        0: error = max(abs(sprsax(sparse, ones)-rhs))
        1: error = max(abs(out[diagonal]-4d))
        2: error = max(abs(sprsax(transposed, ones)-rhs))
        3: error = max(abs(out-rhs))
        4: error = max(abs(sprsax(product,ones)-sprsax(sparse,rhs)))
        5: error = max(abs(out-ones))
      endcase
      if ~finite(error) || error gt 1d-7 then message, names[op]+' result mismatch'
    endfor
    bench_eigen_row, names[op], band, 'DOUBLE', shape, times
  endfor
end

pro bench_eigen_interpol, n, samples
  compile_opt idl2
  ; Keep the abscissas centered and use the public wrapper (including its sort).
  x = dindgen(n) / (n-1) - 0.5d
  y = 2d*x + 3d
  query = (dindgen(2*n)+0.5d)/(2*n)-0.5d
  times = dblarr(samples+1)
  foreach mode, ['LSQUADRATIC','SPLINE'] do begin
    for s=0,samples do begin
      out = 0
      start = systime(1)
      if mode eq 'SPLINE' then out = interpol(y,x,query,/spline) $
                           else out = interpol(y,x,query,/lsquadratic)
      times[s] = systime(1) - start
      error = max(abs(out-(2d*query+3d)))
      if ~finite(error) || error gt 1d-5 then message, 'INTERPOL '+mode+' result mismatch'
    endfor
    bench_eigen_row, 'INTERPOL', mode, 'DOUBLE', bench_eigen_shape(n)+';'+bench_eigen_shape(2*n), times
  endforeach
end

pro bench_eigen_where, n, samples
  compile_opt idl2
  times = dblarr(samples+1)
  foreach stride, [0,1,2,16] do begin
    mask = bytarr(n)
    expected = 0
    density = 'no-matches'
    if stride gt 0 then begin
      mask[0:*:stride] = 1b
      expected = (n-1)/stride + 1
      density = 'every'+strtrim(stride,2)
    endif
    last = expected gt 0 ? (expected-1)*stride : -1L
    for wide=0,1 do begin
      for comp=0,1 do begin
        mode = density + (wide ? '/L64' : '/LONG') + (comp ? '/COMPLEMENT' : '')
        for s=0,samples do begin
          out = 0
          rest = 0
          start = systime(1)
          if comp then out = where(mask,count,l64=wide,complement=rest,ncomplement=nr) $
                  else out = where(mask,count,l64=wide)
          times[s] = systime(1)-start
          if count ne expected || n_elements(out) ne (expected > 1) || out[-1] ne last then $
            message, 'WHERE result mismatch'
          if comp then begin
            if nr ne n-expected || n_elements(rest) ne ((n-expected) > 1) then $
              message, 'WHERE complement count mismatch'
            if nr eq 0 then begin
              if rest[0] ne -1 then message, 'WHERE empty complement mismatch'
            endif else if rest[0] ne (stride gt 0) then message, 'WHERE complement mismatch'
          endif
        endfor
        bench_eigen_row, 'WHERE', mode, 'BYTE', bench_eigen_shape(n), times
      endfor
    endfor
  endforeach
end

pro bench_eigen_random, n, samples
  compile_opt idl2
  ; The dSFMT generator uses Eigen-aligned storage. Record the active backend.
  backend = dsfmt_exists() ? 'dSFMT' : 'GSL'
  times = dblarr(samples+1)
  foreach name, ['RANDOMU','RANDOMN'] do begin
    seed = 1234567L
    for s=0,samples do begin
      out = 0
      start = systime(1)
      if name eq 'RANDOMU' then out = randomu(seed,n,/double) else out = randomn(seed,n,/double)
      times[s] = systime(1)-start
      if n_elements(out) ne n || ~finite(out[-1]) then message, name+' result mismatch'
    endfor
    bench_eigen_row, name, backend, 'DOUBLE', bench_eigen_shape(n), times
  endforeach
end

pro bench_eigen, quick=quick, full=full, samples=samples, threads=threads
  compile_opt idl2
  if keyword_set(quick) && keyword_set(full) then message, 'Choose either /QUICK or /FULL.'
  if n_elements(samples) eq 0 then samples = 5L
  if n_elements(threads) eq 0 then threads = 1L
  if n_elements(samples) ne 1 || n_elements(threads) ne 1 then message, 'SAMPLES and THREADS must be scalars.'
  if samples lt 1 || samples ne long(samples) || threads lt 1 || threads ne long(threads) then $
    message, 'SAMPLES and THREADS must be positive integers.'
  if ~eigen_exists() then message, 'This benchmark requires a GDL build with Eigen enabled.'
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
  cpu, tpool_nthreads=threads
  !quiet = 1
  profile = keyword_set(full) ? 'full' : 'quick'
  print, '# bench_eigen=1.0  os='+!version.os+'  arch='+!version.arch+'  gdl='+!gdl.release
  print, '# profile='+profile+'  threads='+strtrim(!cpu.tpool_nthreads,2)+'  samples='+strtrim(samples,2)
  print, '# tpool_min_elts='+strtrim(!cpu.tpool_min_elts,2)+'  tpool_max_elts='+strtrim(!cpu.tpool_max_elts,2)
  print, 'function,variant,type,dimensions,median_seconds,mad_seconds'

  ; Even and odd lengths exercise exact SIMD packets and packet tails.
  foreach dtype, [3,4,5,6,9] do begin ; long, float, double, complex, double complex
    bench_eigen_vectors, 65536L, dtype, samples
    bench_eigen_vectors, 65537L, dtype, samples
    bench_eigen_product, 65L, 63L, 67L, dtype, samples
    if keyword_set(full) then begin
      bench_eigen_vectors, 1048577L, dtype, samples
      bench_eigen_product, 512L, 509L, 515L, dtype, samples
    endif
  endforeach
  bench_eigen_dense, 65L, samples
  bench_eigen_least_squares, 12L, 257L, samples
  bench_eigen_sparse, 257L, samples
  bench_eigen_interpol, 257L, samples
  bench_eigen_where, 65537L, samples
  bench_eigen_random, 65537L, samples
  if keyword_set(full) then begin
    foreach n, [256L,513L] do bench_eigen_dense, n, samples
    bench_eigen_least_squares, 64L, 4097L, samples
    bench_eigen_sparse, 2049L, samples
    bench_eigen_interpol, 8193L, samples
    bench_eigen_where, 8388609L, samples
    bench_eigen_random, 8388609L, samples
    bench_eigen_vectors, 16777217L, 5, samples
    bench_eigen_vectors, 268435456L, 5, samples
    bench_eigen_product, 67108864L, 4L, 2L, 5, samples, /skinny
  endif
  cpu, restore=saved_cpu
  !quiet = saved_quiet
  print, '# complete'
end
