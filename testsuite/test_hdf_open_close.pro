; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; GNU GPL version 2 or later
;
; Checks that HDF_ISHDF closes the file again, and that HDF_CLOSE
; stops for the ID -1, as in IDL, and for the ID of a closed file.
;
; Each test uses a separate temporary file.
;
; -----------------------------------------------
;
function TEST_HDF_CLOSE_MESSAGE, id
;
CATCH, error
if error NE 0 then begin
   CATCH, /CANCEL
   return, !ERROR_STATE.MSG
endif
HDF_CLOSE, id
return, ''
end
;
; -----------------------------------------------
;
pro TEST_HDF_INVALID_CLOSE, errors, id
;
expected='HDF_CLOSE: Invalid file id, ID ('+STRTRIM(id, 2)+').'
msg=TEST_HDF_CLOSE_MESSAGE(id)
if msg EQ '' then begin
   ERRORS_ADD, errors, 'no error for ID '+STRTRIM(id, 2)
endif else if msg NE expected then begin
   ERRORS_ADD, errors, 'expected "'+expected+'", got "'+msg+'"'
endif
end
;
; -----------------------------------------------
;
pro TEST_HDF_ISHDF, cumul_errors, file
;
errors=0
;
id=HDF_OPEN(file, /CREATE)
if ~HDF_ISHDF(file) then ERRORS_ADD, errors, 'open file not recognized'
HDF_CLOSE, id
if ~HDF_ISHDF(file) then ERRORS_ADD, errors, 'closed file not recognized'
;
; HDF does not create a file that is open
id=HDF_OPEN(file, /CREATE)
if id LE 0 then ERRORS_ADD, errors, 'file not created again' else HDF_CLOSE, id
;
; HDF does not look at the disk if a file with this name is open
FILE_DELETE, file
if HDF_ISHDF(file) then ERRORS_ADD, errors, 'deleted file recognized'
OPENW, lun, file, /GET_LUN
PRINTF, lun, 'This is not an HDF file.'
FREE_LUN, lun
if HDF_ISHDF(file) then ERRORS_ADD, errors, 'text file recognized'
FILE_DELETE, file
;
BANNER_FOR_TESTSUITE, 'TEST_HDF_ISHDF', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; -----------------------------------------------
;
pro TEST_HDF_CLOSE, cumul_errors, file
;
errors=0
;
; Check the LONG returned by HDF_OPEN for a missing file.
id=HDF_OPEN(file)
if id NE -1 then ERRORS_ADD, errors, 'missing file opened' else TEST_HDF_INVALID_CLOSE, errors, id
;
id=HDF_OPEN(file, /CREATE)
msg=TEST_HDF_CLOSE_MESSAGE(id)
if msg NE '' then ERRORS_ADD, errors, 'error for an open file: '+msg
;
; The diagnostic for a closed ID was only checked in GDL.
DEFSYSV, '!GDL', EXISTS=is_gdl
if is_gdl AND (msg EQ '') then TEST_HDF_INVALID_CLOSE, errors, id
FILE_DELETE, file
;
BANNER_FOR_TESTSUITE, 'TEST_HDF_CLOSE', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; -----------------------------------------------
;
pro TEST_HDF_OPEN_CLOSE, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_HDF_OPEN_CLOSE, help=help, test=test, no_exit=no_exit'
   return
endif
;
if ~HDF_EXISTS() then begin
   MESSAGE, /continue, "GDL was compiled without HDF4 support."
   EXIT, status=77
endif
;
cumul_errors=0
; A leaked HDF_ISHDF handle would make HDF_OPEN see a deleted file.
repeat begin
   suffix=STRTRIM(RANDOMU(seed, /ULONG), 2)
   ishdf_file=FILEPATH('test_hdf_ishdf_'+suffix+'.hdf', /TMP)
   close_file=FILEPATH('test_hdf_close_'+suffix+'.hdf', /TMP)
endrep until ~FILE_TEST(ishdf_file) AND ~FILE_TEST(close_file)
;
TEST_HDF_ISHDF, cumul_errors, ishdf_file
TEST_HDF_CLOSE, cumul_errors, close_file
;
BANNER_FOR_TESTSUITE, 'TEST_HDF_OPEN_CLOSE', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
