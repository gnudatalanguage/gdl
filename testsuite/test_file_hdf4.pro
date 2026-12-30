; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; GNU GPL version 2 or later
;
; HDF_OPEN, HDF_ISHDF and HDF_SD_START use literal names, and HDF_SD_START
; stops if it cannot open a file, as in IDL (#2360, probes 08, 09 and 10).
;
function TEST_FILE_HDF4_STOPS, name, rdwr=rdwr
;
CATCH, error
if error NE 0 then begin
   CATCH, /CANCEL
   return, 1
endif
id=HDF_SD_START(name, READ=~KEYWORD_SET(rdwr), RDWR=KEYWORD_SET(rdwr))
CATCH, /CANCEL
if id GT 0 then HDF_SD_END, id
return, 0
end
;
pro TEST_FILE_HDF4
;
if ~HDF_EXISTS() then EXIT, status=77
;
work=DIRECTORY_FOR_TESTSUITE()
CD, current=old_dir
old_home=GETENV('HOME')
old_value=GETENV('GDL_TEST_HDF4_NAME')
failure=''
CATCH, error
if error NE 0 then begin
   CATCH, /CANCEL
   failure=!ERROR_STATE.MSG
endif else begin
   CD_FOR_TESTSUITE, work
   ; Even if tilde expansion comes back, /CREATE must stay inside the test directory.
   SETENV, 'HOME='+work
   SETENV, 'GDL_TEST_HDF4_NAME=expanded'
   FILE_MKDIR, './~', /NOEXPAND_PATH
   ;
   ; expansion would select expanded, pick1 or the home directory
   names=['expanded','pick1','$GDL_TEST_HDF4_NAME','pick[12]','~/a']
   if !VERSION.OS_FAMILY NE 'Windows' then names=[names,'pick*']
   n_names=N_ELEMENTS(names)
   ;
   ; HDF_ISHDF leaves the file open, so no file is created again after it
   hdf=names+'.hdf'
   for i=0L, n_names-1 do begin
      if i GE 2 then begin
         if HDF_ISHDF(hdf[i]) then MESSAGE, 'HDF_ISHDF found another file for '+hdf[i]
         if HDF_OPEN(hdf[i]) GT 0 then MESSAGE, 'HDF_OPEN opened another file for '+hdf[i]
      endif
      id=HDF_OPEN(hdf[i], /CREATE)
      if id LE 0 then MESSAGE, 'HDF_OPEN did not create '+hdf[i]
      HDF_CLOSE, id
      if ~FILE_TEST(hdf[i], /NOEXPAND_PATH) then MESSAGE, 'Missing literal file: '+hdf[i]
   endfor
   for i=0L, n_names-1 do if ~HDF_ISHDF(hdf[i]) then MESSAGE, 'Not found: '+hdf[i]
   ;
   sd=names+'.sd'
   for i=0L, n_names-1 do begin
      if ~TEST_FILE_HDF4_STOPS(sd[i]) then MESSAGE, 'HDF_SD_START, /READ did not stop for '+sd[i]
      if ~TEST_FILE_HDF4_STOPS(sd[i], /RDWR) then MESSAGE, 'HDF_SD_START, /RDWR did not stop for '+sd[i]
      id=HDF_SD_START(sd[i], /CREATE)
      ; the name of a data set tells the files apart
      HDF_SD_ENDACCESS, HDF_SD_CREATE(id, 'data'+STRTRIM(i,2), [1], /BYTE)
      HDF_SD_END, id
      if ~FILE_TEST(sd[i], /NOEXPAND_PATH) then MESSAGE, 'Missing literal file: '+sd[i]
   endfor
   for i=0L, n_names-1 do begin
      for rdwr=0, 1 do begin
         id=HDF_SD_START(sd[i], READ=1-rdwr, RDWR=rdwr)
         index=HDF_SD_NAMETOINDEX(id, 'data'+STRTRIM(i,2))
         HDF_SD_END, id
         if index NE 0 then MESSAGE, 'Wrong file for '+sd[i]
      endfor
   endfor
   ;
   if ~TEST_FILE_HDF4_STOPS('no_directory/a.sd') then MESSAGE, 'HDF_SD_START did not stop without a directory'
   CATCH, /CANCEL
endelse
;
SETENV, 'HOME='+old_home
SETENV, 'GDL_TEST_HDF4_NAME='+old_value
CD_FOR_TESTSUITE, old_dir
FILE_DELETE, work, /RECURSIVE, /NOEXPAND_PATH
if failure NE '' then MESSAGE, failure, /NONAME
end
