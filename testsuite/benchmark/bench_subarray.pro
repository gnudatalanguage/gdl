; Benchmark of subarray extraction speed (GDL vs IDL).
; Usage (from this folder):  gdl -quiet -e bench_subarray   (IDL: idl -e bench_subarray)
; Prints the median time (ms) of NREP runs for each case.

function bench_subarray_median, times
  s = times[sort(times)]
  return, s[n_elements(s)/2]
end

pro bench_subarray
  nx = 10000L & ny = 10000L        ; FLOAT, 400 MB
  nrep = 5
  a = randomu(seed, nx, ny)
  i = 2000L & j = 6999L            ; 5000 rows = 200 MB extracted
  print, 'Version: ', !version.release, '  ', !version.os, ' ', !version.arch
  print, 'Array FLOAT ', nx, ' x', ny, ', extract rows ', i, ':', j

  names = ['b = a  (full copy 400 MB)', $
           'b = a[*,i:j]  (contiguous 200 MB)', $
           'b = a[0:nx-1,i:j]  (explicit range)', $
           'b = a[i:j,*]  (strided 200 MB)', $
           'b = a[*,i]  x 5000 loop (1 row)', $
           'b = a[*,i:i+9]  x 500 loop (10 rows)', $
           'b = a[i0:i0+9999]  (1D 40 KB) x 5000 loop']
  for c = 0, n_elements(names)-1 do begin
    t = dblarr(nrep)
    for r = 0, nrep-1 do begin
      t0 = systime(1)
      case c of
        0: b = a
        1: b = a[*, i:j]
        2: b = a[0:nx-1, i:j]
        3: b = a[i:j, *]
        4: for k = i, j do b = a[*, k]
        5: for k = i, j, 10 do b = a[*, k:k+9]
        6: for k = 0L, 4999 do begin & i0 = k*nx & b = a[i0:i0+nx-1] & end
      endcase
      t[r] = systime(1) - t0
      b = 0
    endfor
    print, names[c], 1000*bench_subarray_median(t), format='(A-45, F10.1, " ms")'
  endfor
end
