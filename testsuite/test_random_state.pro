function test_random_state_legacy_error, seed
  compile_opt idl2
  catch, error
  if error ne 0 then begin
    catch, /cancel
    return, !error_state.msg
  endif
  discard = randomu(seed)
  return, ''
end

pro test_random_state
  compile_opt idl2
  defsysv, '!GDL', exists=is_gdl
  if ~is_gdl then exit, status=77
  if ~dsfmt_exists() then exit, status=77

  ; Use a single uninterrupted call as the reference for the replay.
  seed = 10L
  expected = randomu(seed, 1182, /double)
  final_state = seed
  seed = 10L
  discard = randomu(seed, 382, /double)
  saved = seed
  discard = randomu(21L)
  actual = randomu(saved, 800, /double)
  if ~array_equal(actual, expected[382:*]) then message, 'RANDOMU replay differs at refill'
  if ~array_equal(saved, final_state) then message, 'RANDOMU final state differs'
  if size(seed, /tname) ne 'ULONG64' || n_elements(seed) ne 386 then message, 'Wrong dSFMT state format'

  ; Restore a RANDOMN state in the middle of a block (normals take uniforms in pairs and cache nothing).
  seed = 42L
  discard = randomn(seed, 17, /double)
  saved = seed
  expected = randomn(seed, 800)
  discard = randomu(123L, 1000)
  actual = randomn(saved, 800)
  if ~array_equal(actual, expected) || ~array_equal(saved, seed) then message, 'RANDOMN replay differs'

  ; The old format is exactly the prefix of the new checkpoint.
  legacy = seed[0:383]
  original = legacy
  err = test_random_state_legacy_error(legacy)
  if strpos(err, 'Incomplete legacy dSFMT state') lt 0 then message, 'Expected legacy checkpoint diagnostic'
  if ~array_equal(legacy, original) then message, 'Legacy checkpoint changed on error'
end
