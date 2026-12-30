; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; GNU GPL version 2 or later
;
; NCDF_CREATE and NCDF_OPEN use literal names, as in IDL. Keep this test
; separate from test_netcdf, which skips Windows.
;
pro TEST_FILE_NCDF
;
if ~NCDF_EXISTS() then EXIT, status=77
;
work=DIRECTORY_FOR_TESTSUITE()
CD, current=old_dir
old_value=GETENV('GDL_TEST_NCDF_NAME')
id=-1L
failure=''
CATCH, error
if error NE 0 then begin
   CATCH, /CANCEL
   failure=!ERROR_STATE.MSG
endif else begin
   CD_FOR_TESTSUITE, work
   SETENV, 'GDL_TEST_NCDF_NAME=expanded'
   ;
   ; Create the files that expansion would select first. None of them
   ; should change when /CLOBBER is used with the literal names below.
   names=['expanded.nc', 'pick1.nc', 'pick2.nc', 'note.nc']
   names=[names, '$GDL_TEST_NCDF_NAME.nc', 'pick[12].nc']
   windows=!VERSION.OS_FAMILY EQ 'Windows'
   DEFSYSV, '!GDL', EXISTS=is_gdl
   if is_gdl then begin
      ; IDL 9.0 on Linux loses the leading space. Some Windows file
      ; systems may also drop it, so check the spelling on disk first.
      keep_space=1
      if windows then begin
         OPENW, lun, ' space.tmp', /GET_LUN, /NOEXPAND_PATH, ERROR=err
         if err EQ 0 then FREE_LUN, lun
         found=FILE_SEARCH('*.tmp', COUNT=n)
         keep_space=(n EQ 1) && (found[0] EQ ' space.tmp')
         if ~keep_space then MESSAGE, /CONTINUE, 'Leading space unavailable, not tested'
      endif
      if keep_space then names=[names, ' note.nc']
   endif
   if ~windows then names=[names, '?note.nc']
   ;
   ; A different dimension size in each file detects a wrong read or
   ; overwrite even if both NetCDF calls select the same wrong name.
   for i=0L, N_ELEMENTS(names)-1 do begin
      id=NCDF_CREATE(names[i], /CLOBBER)
      dim=NCDF_DIMDEF(id, 'sample', i+1)
      NCDF_CLOSE, id
      id=-1L
      if ~FILE_TEST(names[i], /NOEXPAND_PATH) then MESSAGE, 'Missing literal file: '+names[i]
   endfor
   for i=0L, N_ELEMENTS(names)-1 do begin
      id=NCDF_OPEN(names[i])
      NCDF_DIMINQ, id, 0, label, size
      NCDF_CLOSE, id
      id=-1L
      if label NE 'sample' || size NE i+1 then MESSAGE, 'Wrong dimension in '+names[i]
   endfor
   CATCH, /CANCEL
endelse
;
if id GE 0 then NCDF_CLOSE, id
SETENV, 'GDL_TEST_NCDF_NAME='+old_value
CD_FOR_TESTSUITE, old_dir
FILE_DELETE, work, /RECURSIVE, /NOEXPAND_PATH
if failure NE '' then MESSAGE, failure, /NONAME
end
