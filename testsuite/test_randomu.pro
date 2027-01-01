; RANDOMU and RANDOMN: range and moments of the numbers, and the dSFMT stream.
; On ppc64le both functions returned garbage (issue #2386).

pro randomu_check, errors, ok, label
  compile_opt idl2
  if ok then return
  message, 'FAILED: ' + label, /continue
  errors++
end

pro test_randomu
  compile_opt idl2
  errors = 0

  n = 10000L
  for use_double = 0, 1 do begin
    label = use_double ? ' /DOUBLE' : ' FLOAT'
    seed = 3L
    ; Count the good values: comparisons with NaN are false.
    u = randomu(seed, n, double=use_double)
    randomu_check, errors, total(u ge 0 and u lt 1) eq n, 'RANDOMU range,' + label
    randomu_check, errors, abs(total(u)/n - 0.5) lt 0.02, 'RANDOMU mean,' + label

    g = randomn(seed, n, double=use_double)
    randomu_check, errors, total(finite(g)) eq n, 'RANDOMN finite,' + label
    randomu_check, errors, abs(total(g)/n) lt 0.05, 'RANDOMN mean,' + label
    randomu_check, errors, abs(total(g^2)/n - 1) lt 0.1, 'RANDOMN variance,' + label
  endfor

  ; GDL only: IDL has another generator.
  use_dsfmt = 0B
  defsysv, '!GDL', exists=is_gdl
  if is_gdl then use_dsfmt = dsfmt_exists()
  if use_dsfmt then begin
    ; Values of init_gen_rand(0) in dSFMT.19937.out.txt, the reference output of dSFMT.
    ; The state holds 382 values: 380 to 385 cross a refill.
    index = [0, 1, 2, 3, 380, 381, 382, 383, 384, 385, 998, 999]
    expected = [1.030581026769374d, 1.213140320067012d, 1.299002525016001d, 1.381138853044628d, $
                1.786230025908168d, 1.301807943529430d, 1.818037084625490d, 1.954083924684191d, $
                1.503136817574214d, 1.166174793570306d, 1.802185187529872d, 1.091847733098113d]
    seed = 0L
    u = randomu(seed, 1000, /double)
    randomu_check, errors, max(~(abs(u[index] + 1 - expected) lt 1d-14)) eq 0, 'dSFMT reference values'
  endif

  if errors gt 0 then exit, status=1
  message, 'PASSED', /continue
end
