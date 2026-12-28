; Median milliseconds to read or write two million structure tags.
; Run with bench_struct_tags, 7 for seven samples per operation.
pro bench_struct_tags, repeats
  compile_opt idl2
  if n_params() eq 0 then repeats = 7
  times = dblarr(repeats)
  print, 'Operation    Structures per array    Median ms'
  foreach count, [2000000L, 1000L] do begin
    loops = 2000000L / count
    s = replicate({x:0L, y:0L}, count)
    s.x = lindgen(count)
    ops = ['x=s.x', 's.x=x', 's.x=5L']
    if count eq 1000 then ops = [ops, 'x=s.d']
    foreach op, ops do begin
      if op eq 'x=s.d' then s = replicate({d:dindgen(64)}, count)
      ; Warm up and compile the timing loop outside the measured interval.
      if ~execute(op) then message, op
      body = 't = systime(1) & for k=1L,loops do ' + op + ' & dt = systime(1)-t'
      for j=0,repeats-1 do begin
        if ~execute(body) then message, op
        times[j] = 1000D * dt
      endfor
      print, op, count, median(times,/even), format='(A10, I22, F13.3)'
    endforeach
  endforeach
end
