function test_spawn_unit_backward_write, record
  catch, err
  if err ne 0 then begin
    msg = !error_state.msg
    catch, /cancel
    return, strpos(msg, 'backwards') ge 0
  endif
  record[0] = [172b]
  return, 0
end

pro test_spawn_unit
  catch, err
  if err ne 0 then begin
    catch, /cancel
    print, !error_state.msg
    exit, status=1
  endif
  str_a = 'AQQ'
  spawn, 'echo ' + str_a, unit=u
  str_b = '   '
  readu, u, str_b
  free_lun, u
  if str_a ne str_b then exit, status=1

  ; a number does not leave the rest of its line in the pipe
  spawn, 'echo 1 rest; echo next', unit=u
  number = 0
  readf, u, number
  str_b = ''
  readf, u, str_b
  free_lun, u
  if number ne 1 or str_b ne 'next' then exit, status=1

  ; A structure may already have consumed the newline.
  spawn, 'echo 41; echo next; echo end', unit=u
  row = {n:0}
  readf, u, row
  readf, u, str_b
  free_lun, u
  if row.n ne 41 or str_b ne 'next' then exit, status=1

  ; A text after the last variable does not change where the line ends.
  spawn, 'printf "42\rnext\rend\r"', unit=u
  readf, u, number, 'text'
  readf, u, str_b
  free_lun, u
  if number ne 42 or str_b ne 'next' then exit, status=1

  defsysv, '!GDL', exists=is_gdl
  if is_gdl then begin
    ; The other program waits for our reply after CR, and then sends the LF.
    ; IDL waits for more data after CR, so there this would never end.
    spawn, 'printf "42\r"; read reply; printf "\n%s\n" "$reply"', unit=u, /sh
    readf, u, number
    printf, u, 'continue'
    flush, u
    readf, u, str_b
    free_lun, u
    if number ne 42 or str_b ne 'continue' then exit, status=1

    ; GDL pads a record written past the end of a pipe through its output stream.
    gap = 2051L
    spawn, ['cat'], /noshell, unit=u
    record = assoc(u, bytarr(1), gap)
    writeu, u, 42b
    record[0] = [173b]
    record[1] = [174b]
    if ~test_spawn_unit_backward_write(record) then exit, status=1
    record[4] = [175b]
    flush, u
    data = bytarr(gap+5)
    readu, u, data
    free_lun, u
    expected = bytarr(gap+5)
    expected[0] = 42b
    expected[gap:gap+1] = [173b,174b]
    expected[gap+4] = 175b
    if ~array_equal(data, expected) then exit, status=1
  endif
end
