; Median milliseconds per POLY_2D call after one warmup, for a FLOAT image.
; Example: bench_poly2d, 1024, 768, 4, 9
pro bench_poly2d, width, height, threads, repeats
  compile_opt idl2
  if n_params() lt 1 then width = 1024
  if n_params() lt 2 then height = 768
  if n_params() lt 3 then threads = 1
  if n_params() lt 4 then repeats = 9
  saved_cpu = !cpu
  catch, error
  if error ne 0 then begin
    catch, /cancel
    cpu, restore=saved_cpu
    message, /reissue_last
  endif
  cpu, tpool_nthreads=threads, tpool_min_elts=1, tpool_max_elts=0
  image = (findgen(width,height) mod 251) / 251.
  cases = ['axis-aligned affine','identity (4x4)','separable cubic map','dense cubic map','mixed affine']
  methods = ['nearest','bilinear','cubic(0)','cubic(-0.5)']
  print, 'Transform                   Interpolation    Median ms         Checksum'
  for kind = 0, n_elements(cases)-1 do begin
    terms = (kind eq 0 || kind eq 4) ? 2 : 4
    p = fltarr(terms,terms) & q = p
    p[0,1] = 1 & q[1,0] = 1
    if kind ne 1 then begin
      p[0,0] = 2.125 & q[0,0] = 2.25
      p[0,1] = 0.875 & q[1,0] = 0.875
    endif
    if kind eq 2 then p[0,3] = 0.04 / width^2.0
    if kind eq 3 then begin
      for u=0,3 do for v=0,3 do begin
        p[v,u] += 0.001 * width / (double(width)^u * double(height)^v)
        q[v,u] += 0.001 * height / (double(width)^u * double(height)^v)
      endfor
    endif
    if kind eq 4 then begin
      p[1,0] = 0.05 & q[0,1] = 0.04
    endif
    for method=0,3 do begin
      mode = method < 2
      cubic = (method eq 3) ? -0.5 : 0.
      result = poly_2d(image,p,q,mode,cubic=cubic)
      times = dblarr(repeats)
      for run=0,repeats-1 do begin
        t0 = systime(1)
        result = poly_2d(image,p,q,mode,cubic=cubic)
        times[run] = 1000d * (systime(1)-t0)
      endfor
      print, cases[kind], methods[method], median(times,/even), total(result,/double), $
             format='(A24,1X,A15,1X,F12.4,1X,F16.6)'
    endfor
  endfor
  cpu, restore=saved_cpu
end
