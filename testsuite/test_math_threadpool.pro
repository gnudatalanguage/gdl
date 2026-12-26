pro test_math_threadpool
  compile_opt idl2
  saved_cpu = !cpu
  saved_except = !except
  !except = 0
  errors = 0
  threads = !cpu.hw_ncpu < 4
  cpu, tpool_min_elts=1, tpool_max_elts=0

  ; Use a partial final chunk and exercise both argument ownership paths.
  values = dindgen(257, 129) / 40000d
  foreach type, [3, 4, 5, 6, 9] do begin
    case type of
      3: x = long(2 * values)
      6: x = complex(values, 0.25d - values)
      9: x = dcomplex(values, 0.25d - values)
      else: x = fix(values, type=type)
    endcase
    original = x
    foreach fn, ['sin','cos','tan','sinh','cosh','tanh','asin','acos','atan','exp'] do begin
      cpu, tpool_nthreads=1
      if ~execute('expected = '+fn+'(x)') then message, fn
      cpu, tpool_nthreads=threads
      tmp = x
      if ~execute('a = '+fn+'(x) & b = '+fn+'(temporary(tmp))') then message, fn
      if ~array_equal(x, original) || ~array_equal(size(a), size(expected)) || $
         ~array_equal(size(b), size(expected)) || ~array_equal(a, expected) || $
         ~array_equal(b, expected) then errors_add, errors, fn+' on '+typename(x)
    endforeach
  endforeach

  ; A single exceptional value must be visible regardless of its owner.
  n = n_elements(values)
  foreach pos, [0L, n/2, n-1] do begin
    x = dblarr(n)
    x[pos] = 1000d
    flags = check_math()
    a = exp(x)
    if (check_math() and 64) eq 0 then errors_add, errors, 'EXP overflow at '+strtrim(pos,2)
    b = exp(temporary(x))
    if (check_math() and 64) eq 0 then errors_add, errors, 'Temporary EXP overflow at '+strtrim(pos,2)
  endforeach

  ; Merge flags across threads and retain pending caller flags across calls.
  x = dblarr(n)
  x[0] = 1000d
  x[n-1] = -1000d
  y = lonarr(n)
  y[n/2] = 2
  flags = check_math()
  a = exp(x)
  b = asin(y)
  if (check_math() and 224) ne 224 then errors_add, errors, 'Missing combined floating-point flags'
  a = exp(temporary(values))
  if check_math() ne 0 then errors_add, errors, 'Stale worker flags after CHECK_MATH'

  cpu, restore=saved_cpu
  !except = saved_except
  banner_for_testsuite, 'TEST_MATH_THREADPOOL', errors
  if errors gt 0 then exit, status=1
end
