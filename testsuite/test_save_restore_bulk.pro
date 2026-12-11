; Cross a 64 KiB XDR block and preserve the bits of each numeric type.
pro TEST_SAVE_RESTORE_BULK
  CATCH, error
  if error ne 0 then begin
    CATCH, /CANCEL
    print, !error_state.msg
    if n_elements(file) then if file_test(file) then file_delete, file
    exit, status=1
  endif
  file=filepath('gdl_bulk_'+strtrim(string(systime(1), format='(F24.6)'),2)+'.sav', /tmp)
  n=16385L
  k=lindgen(n)
  bits=ulong(k*123457L)
  bits[0:3]=[0UL, 2147483648UL, 2139095040UL, 2143294004UL] ; +0, -0, Inf, NaN
  bits64=ulong64(k)*123456789012345ULL
  ; Binary64 +0, -0, +Inf, -Inf and a quiet NaN with a payload.
  bits64[0:4]=[0ULL, '8000000000000000'XULL, '7ff0000000000000'XULL, $
               'fff0000000000000'XULL, '7ff8000000001234'XULL]
  for compressed=0,1 do begin
    foreach t, [2,3,4,5,6,9,12,13,14,15] do begin
      case t of
        4: values=float(bits,0,n)
        5: values=double(bits64,0,n)
        6: values=complex(k,-k)
        9: values=dcomplex(k,-k)
        else: values=fix(k*379L-32768L,type=t)
      endcase
      width=([0,1,2,4,4,8,8,0,0,16,0,0,2,4,8,8])[t]
      expected=byte(values,0,n*width)
      save, values, filename=file, compress=compressed
      values=0
      restore, file
      if size(values,/type) ne t || n_elements(values) ne n then message,'Wrong numeric array type or length'
      if ~array_equal(byte(values,0,n*width),expected) then message,'Numeric payload changed'
      ; An INT occupies a signed 32-bit word on disk. Check independently of RESTORE.
      if t eq 2 && ~compressed then begin
        openr, lun, file, /get_lun
        offset=4LL
        repeat begin
          point_lun, lun, offset
          header=lonarr(4)
          readu, lun, header
          byteorder, header, /ntohl
          offset=header[1]
        endrep until header[0] eq 2
        point_lun, lun, offset-4LL*n
        words=lonarr(n)
        readu, lun, words
        free_lun, lun
        byteorder, words, /ntohl
        if ~array_equal(words,long(values)) then message,'Incorrect XDR sign extension'
      endif
    endforeach
  endfor
  ; In-place compression must discard the uncompressed tail after the private end marker.
  values=bytarr(1024L*1024)
  save, values, filename=file, /compress
  openr, lun, file, /get_lun
  info=fstat(lun)
  point_lun, lun, info.size-16
  header=lonarr(4)
  readu, lun, header
  free_lun, lun
  byteorder, header, /ntohl
  if ~array_equal(header, [1790L,0L,0L,0L]) then message,'Compressed SAVE extends past its end marker'
  values=1
  restore, file
  if n_elements(values) ne 1024L*1024 || max(values) ne 0 then message,'Compressed BYTE array changed'
  file_delete,file
  banner_for_testsuite,'TEST_SAVE_RESTORE_BULK',0
end
