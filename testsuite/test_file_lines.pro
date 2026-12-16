;
; revised by AC on 2025-Apr-18 because it was not OK on IDL
; (previously used file "swap_endian.pro" is different in IDL & GDL ...)
;
; -------------------------------------------------
; Modifications history :
;
; - 2026-Dec-02 : by dasergatskov : large extension of
;   test coverage, especially on small files
; - 2026-Dec-14 : fixing details
;
; -------------------------------------------------
;
; FILE_LINES result, or -1 with the error message in msg
function TEST_FL_LINES, files, compress=compress, msg=msg
msg=''
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   msg=!ERROR_STATE.MSG
   return, -1
endif
return, FILE_LINES(files, compress=compress)
end
;
; -------------------------------------------------
;
pro TEST_FL_WRITE, name, bytes, compress=compress
OPENW, lun, name, /GET_LUN, compress=compress
if N_ELEMENTS(bytes) GT 0 then WRITEU, lun, bytes
FREE_LUN, lun
end
;
; -------------------------------------------------
;
pro TEST_FL_SMALL_FILES, cumul_errors, force=force, test=test, verbose=verbose
;
nb_errors=0
;
dir=FILEPATH('test_file_lines_'+STRTRIM(STRING(SYSTIME(1), FORMAT='(F24.6)'), 2), /TMP)
FILE_MKDIR, dir
names=dir+PATH_SEP()+['nonl', 'empty', 'one', 'mixed', 'cr_end', 'lf_start', 'split_crlf']
; CR LF, CR and LF each end a line; so does the end of the file
expected=LONG64([1, 0, 1, 5, 1, 2, 2])
; Put CR at the end of the 64 KiB read buffer and LF at the start of the next.
split_crlf=[REPLICATE(120b, 65535L), 13b, 10b, 120b]
for compress=0, 1 do begin
   ext=compress ? '.gz' : ''
   suffix=compress ? ' /COMPRESS' : ''
   TEST_FL_WRITE, names[0]+ext, BYTE('x'), compress=compress
   TEST_FL_WRITE, names[1]+ext, compress=compress
   TEST_FL_WRITE, names[2]+ext, [BYTE('x'), 10b], compress=compress
   TEST_FL_WRITE, names[3]+ext, [BYTE('a'), 13b, 10b, BYTE('b'), 13b, BYTE('c'), 10b, 10b, BYTE('d')], compress=compress
   TEST_FL_WRITE, names[4]+ext, [BYTE('x'), 13b], compress=compress
   TEST_FL_WRITE, names[5]+ext, [10b, BYTE('y')], compress=compress
   TEST_FL_WRITE, names[6]+ext, split_crlf, compress=compress
   ;; one file at a time, then all at once: a count must not depend on the previous file
   for ii=0, N_ELEMENTS(names)-1 do $
      if ~ARRAY_EQUAL(TEST_FL_LINES(names[ii]+ext, compress=compress), expected[ii], /NO_TYPECONV) then $
         ERRORS_ADD, nb_errors, 'wrong line count or type for '+FILE_BASENAME(names[ii])+suffix
   if ~ARRAY_EQUAL(TEST_FL_LINES(names+ext, compress=compress), expected, /NO_TYPECONV) then $
      ERRORS_ADD, nb_errors, 'wrong line counts or type for several files'+suffix
   ;; a directory is an error, not one line
   if TEST_FL_LINES(dir, compress=compress) NE -1 then $
      ERRORS_ADD, nb_errors, 'no error for a directory'+suffix
endfor
; Damage the trailer of the gzip file containing "x" and a newline.
OPENR, lun, names[2]+'.gz', /GET_LUN
gz_bytes=BYTARR((FSTAT(lun)).SIZE)
READU, lun, gz_bytes
FREE_LUN, lun
trailer=N_ELEMENTS(gz_bytes)-8
truncated=dir+PATH_SEP()+'truncated.gz'
TEST_FL_WRITE, truncated, gz_bytes[0:trailer-1]
if TEST_FL_LINES(truncated, /COMPRESS, msg=msg) NE -1 || STRPOS(msg, truncated) LT 0 then $
   ERRORS_ADD, nb_errors, 'missing read error for a truncated gzip file'
;
; IDL can return zero for a bad gzip CRC. GDL must report a read
; error. Have /force to force test if we want it for IDL or FL
;
if (GDL_IDL_FL() EQ 'GDL') OR KEYWORD_SET(force) then begin
   bad_crc=dir+PATH_SEP()+'bad-crc.gz'
   gz_bytes[trailer]=gz_bytes[trailer] XOR 1b
   TEST_FL_WRITE, bad_crc, gz_bytes
   result=TEST_FL_LINES(bad_crc, /COMPRESS, msg=msg)
   first=STRPOS(msg, bad_crc)
   if result NE -1 || first LT 0 || STRPOS(msg, bad_crc, first+STRLEN(bad_crc)) GE 0 then $
      ERRORS_ADD, nb_errors, 'expected a checksum error naming the gzip file exactly once'
endif
if TEST_FL_LINES(dir+PATH_SEP()+'missing', msg=msg) NE -1 || STRPOS(msg, 'missing') LT 0 then $
   ERRORS_ADD, nb_errors, 'error message without the file name'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FL_SMALL_FILES', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
; final cleaning after STOP (the idea is to have access to files if /test)
FILE_DELETE, dir, /RECURSIVE
;
end
;
; -------------------------------------------------
;
pro TEST_FILE_LINES_BASIC, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
;
reference_file="banner_for_testsuite.pro"
filesw = FILE_SEARCH_FOR_TESTSUITE(reference_file)
;
if (STRLEN(filesw) EQ 0) then begin
   ERRORS_ADD, nb_errors, "file >>"+reference_file+"<< not found."
endif else begin
   if FILE_LINES(filesw) ne 210 then $
      ERRORS_ADD, nb_errors, 'bad length'
   if FILE_LINES(filesw, /compress) ne 210 then $
      ERRORS_ADD, nb_errors, 'bad length /compress'
endelse
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_LINES_BASIC', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
; -------------------------------------------------
;
pro TEST_FILE_LINES, test=test, verbose=verbose, $
                     help=help, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_FILE_LINES, test=test, verbose=verbose, $'
   print, '                     help=help, no_exit=no_exit'
   return
end
;
cumul_errors=0
;
TEST_FILE_LINES_BASIC, cumul_errors, test=test, verbose=verbose
TEST_FL_SMALL_FILES, cumul_errors, test=test, verbose=verbose
;
; final message
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_LINES', cumul_errors, short=short
;
if KEYWORD_SET(test) then STOP
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
end
