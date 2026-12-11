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

pro readu_swap_expect_eof, unit, dest, next, hit_eof, count
  on_ioerror, eof
  readu, unit, dest, next, transfer_count=count
  return
eof:
  hit_eof = 1
end

; As IDL: at the end of the file, the complete elements read are kept, the rest
; of the variable (incomplete element included) is 0, the next variable of the
; same READU is not touched and TRANSFER_COUNT is 0.
pro readu_swap_short, errors, file, complete, tail, initial, expected, compressed, noswap=noswap
  swap = ~keyword_set(noswap)
  label = size(initial, /tname) + ' short read, COMPRESS=' + strtrim(compressed, 2) + $
    ', SWAP_ENDIAN=' + strtrim(fix(swap), 2)
  catch, error
  if error ne 0 then begin
    msg = !error_state.msg
    catch, /cancel
    errors_add, errors, label + ': ' + msg
    if n_elements(u) ne 0 then free_lun, u
    return
  endif

  get_lun, u
  openw, u, file, swap_endian=swap, compress=compressed
  writeu, u, complete, tail
  close, u
  openr, u, file, swap_endian=swap, compress=compressed
  dest = initial
  next = [-1L, -1L]
  hit_eof = 0
  count = -1L
  readu_swap_expect_eof, u, dest, next, hit_eof, count
  free_lun, u
  if ~hit_eof then errors_add, errors, label + ': expected an I/O error'
  if ~array_equal(dest, expected) then errors_add, errors, label + ': incorrect destination after EOF'
  if ~array_equal(next, [-1L, -1L]) then errors_add, errors, label + ': next variable changed after EOF'
  if count ne 0 then errors_add, errors, label + ': TRANSFER_COUNT should be 0 after EOF'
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
      replicate(-1L, n_elements(longs) + 2), [longs, 0L, 0L], compressed
    readu_swap_short, errors, file, longs, [1b, 2b, 3b], $
      replicate(-1L, n_elements(longs) + 2), [longs, 0L, 0L], compressed, /noswap
    ; A complete real component and only the first byte of the imaginary one:
    ; the whole element is 0, as in IDL.
    readu_swap_short, errors, file, 13.0d, 42b, $
      replicate(dcomplex(-1.0d, -2.0d), 2), [dcomplex(0d, 0d), dcomplex(0d, 0d)], compressed
    readu_swap_short, errors, file, 13.0d, 42b, $
      replicate(dcomplex(-1.0d, -2.0d), 2), [dcomplex(0d, 0d), dcomplex(0d, 0d)], compressed, /noswap
    readu_swap_short, errors, file, [1b, 2b, 3b], 4b, $
      replicate(255b, 6), [1b, 2b, 3b, 4b, 0b, 0b], compressed
  endfor
  file_delete, file, /allow_nonexistent
  banner_for_testsuite, 'TEST_READU_SWAP', errors
  if errors gt 0 && ~keyword_set(no_exit) then exit, status=1
end
