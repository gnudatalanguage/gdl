pro readu_swap_round_trip, errors, file, values, width, compressed
  label = size(values, /tname) + ' COMPRESS=' + strtrim(compressed, 2)
  catch, error
  if error ne 0 then begin
    msg = !error_state.msg
    catch, /cancel
    errors_add, errors, label + ': ' + msg
    if n_elements(u) ne 0 then free_lun, u
    return
  endif

  source = values
  get_lun, u
  openw, u, file, /swap_endian, compress=compressed
  writeu, u, source
  close, u
  if ~array_equal(source, values) then errors_add, errors, label + ': WRITEU changed its input'

  ; Verify the wire order independently of the swapped reader.
  wire = make_array(size=size(values))
  openr, u, file, compress=compressed
  readu, u, wire
  close, u
  case width of
    2: byteorder, wire, /sswap
    4: byteorder, wire, /lswap
    8: byteorder, wire, /l64swap
  endcase
  if ~array_equal(wire, values) then errors_add, errors, label + ': incorrect wire byte order'

  actual = make_array(size=size(values))
  openr, u, file, /swap_endian, compress=compressed
  readu, u, actual
  free_lun, u
  if ~array_equal(actual, values) then errors_add, errors, label + ': incorrect READU result'
end

pro readu_swap_expect_eof, unit, dest, hit_eof
  on_ioerror, eof
  readu, unit, dest
  return
eof:
  hit_eof = 1
end

pro readu_swap_short, errors, file, complete, tail, initial, expected, compressed
  label = size(initial, /tname) + ' short read, COMPRESS=' + strtrim(compressed, 2)
  catch, error
  if error ne 0 then begin
    msg = !error_state.msg
    catch, /cancel
    errors_add, errors, label + ': ' + msg
    if n_elements(u) ne 0 then free_lun, u
    return
  endif

  get_lun, u
  openw, u, file, /swap_endian, compress=compressed
  writeu, u, complete, tail
  close, u
  openr, u, file, /swap_endian, compress=compressed
  dest = initial
  hit_eof = 0
  readu_swap_expect_eof, u, dest, hit_eof
  free_lun, u
  if ~hit_eof then errors_add, errors, label + ': expected an I/O error'
  if ~array_equal(dest, expected) then errors_add, errors, label + ': incorrect destination after EOF'
end

pro test_readu_swap, no_exit=no_exit
  errors = 0
  file = filepath('test_readu_swap_' + strtrim(randomu(seed, /ulong), 2), /tmp)
  ; Test exact and crossed 64 KiB boundaries with distinct complex components.
  shorts = fix(lindgen(32769L) - 16384L)
  longs = lindgen(16385L)
  wide = l64indgen(8192L) * 4294967297LL + 123456789LL
  f = findgen(8193L)
  z = complex(f + 0.5, -f - 1.0)
  d = dindgen(4097L)
  dz = dcomplex(d + 0.25d, -d - 2.0d)
  for compressed = 0, 1 do begin
    readu_swap_round_trip, errors, file, shorts, 2, compressed
    readu_swap_round_trip, errors, file, longs, 4, compressed
    readu_swap_round_trip, errors, file, wide, 8, compressed
    readu_swap_round_trip, errors, file, z, 4, compressed
    readu_swap_round_trip, errors, file, dz, 8, compressed

    ; A full block, one more complete LONG, and three bytes of the next LONG.
    readu_swap_short, errors, file, longs, [1b, 2b, 3b], $
      replicate(-1L, n_elements(longs) + 1), [longs, -1L], compressed
    ; A complete real component and only the first byte of the imaginary one.
    readu_swap_short, errors, file, 13.0d, 42b, $
      dcomplex(-1.0d, -2.0d), dcomplex(13.0d, -2.0d), compressed
  endfor
  file_delete, file, /allow_nonexistent
  banner_for_testsuite, 'TEST_READU_SWAP', errors
  if errors gt 0 && ~keyword_set(no_exit) then exit, status=1
end
