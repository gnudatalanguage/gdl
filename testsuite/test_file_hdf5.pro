; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; GNU GPL version 2 or later
;
; H5F_CREATE and H5F_IS_HDF5 use literal names, H5F_OPEN expands them,
; as in IDL 9.0 on Linux (#2360, probes 08 and 09).
;
pro TEST_FILE_HDF5
;
DEFSYSV, '!GDL', EXISTS=is_gdl
if is_gdl then if ~EXECUTE('ok=HDF5_EXISTS()') || ~ok then EXIT, status=77
;
work=DIRECTORY_FOR_TESTSUITE()
CD, current=old_dir
old_home=GETENV('HOME')
old_value=GETENV('GDL_TEST_HDF5_NAME')
failure=''
CATCH, error
if error NE 0 then begin
   CATCH, /CANCEL
   failure=!ERROR_STATE.MSG
endif else begin
   CD_FOR_TESTSUITE, work
   ; Even if tilde expansion comes back, H5F_CREATE must stay inside the test directory.
   SETENV, 'HOME='+work
   SETENV, 'GDL_TEST_HDF5_NAME=expanded'
   FILE_MKDIR, './~', /NOEXPAND_PATH
   ;
   ; expansion would select expanded.h5, pick1.h5 or the home directory
   names=['expanded.h5','pick1.h5','$GDL_TEST_HDF5_NAME.h5','pick[12].h5','~/a.h5']
   if !VERSION.OS_FAMILY NE 'Windows' then names=[names,'pick*.h5']
   for i=0L, N_ELEMENTS(names)-1 do begin
      ; IDL reports an error for a missing file. GDL returns zero.
      if is_gdl && (i GE 2) then if H5F_IS_HDF5(names[i]) then $
         MESSAGE, 'H5F_IS_HDF5 found another file for '+names[i]
      id=H5F_CREATE(names[i])
      ; the name of a data set tells the files apart
      space=H5S_CREATE_SIMPLE(1)
      type=H5T_IDL_CREATE(0B)
      H5D_CLOSE, H5D_CREATE(id, 'data'+STRTRIM(i,2), type, space)
      H5T_CLOSE, type
      H5S_CLOSE, space
      H5F_CLOSE, id
      if ~FILE_TEST(names[i], /NOEXPAND_PATH) then MESSAGE, 'Missing literal file: '+names[i]
      if ~H5F_IS_HDF5(names[i]) then MESSAGE, 'Not found: '+names[i]
   endfor
   ;
   names=['$GDL_TEST_HDF5_NAME.h5','pick[12].h5','./~/../pick1.h5']
   data=['data0','data1','data1']
   ; Only GDL follows the new HOME set above.
   if is_gdl then begin
      names=[names,'~/expanded.h5']
      data=[data,'data0']
   endif
   for i=0L, N_ELEMENTS(names)-1 do begin
      id=H5F_OPEN(names[i])
      found=H5G_GET_MEMBER_NAME(id, '/', 0)
      H5F_CLOSE, id
      if found NE data[i] then MESSAGE, 'Wrong file for '+names[i]+': '+found
   endfor
   CATCH, /CANCEL
endelse
;
SETENV, 'HOME='+old_home
SETENV, 'GDL_TEST_HDF5_NAME='+old_value
CD_FOR_TESTSUITE, old_dir
FILE_DELETE, work, /RECURSIVE, /NOEXPAND_PATH
if failure NE '' then MESSAGE, failure, /NONAME
end
