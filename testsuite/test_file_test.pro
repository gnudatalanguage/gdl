;
; various basic tests on FILE_TEST()
; written by NATCHKEBIA Ilia, May 2015
; under GNU GPL v2 or any later
;
; -----------------------------------------------
; 
; Modifications history :
;
; - 2018 G. Jung Use FILE_LINK, FILE_MKDIR, and FILE_DELETE instead of SPAWN.
; - 2018-09-24 : AC. 
;     * Splitting code in various topics.
;     * Adding tests on Dangling Symlinks ...
;     * Adding new tests on Unix files (get_mode=, special type ...)
; - 2020-06-03 : small change for *BSD 
; - 2026 : dasergatskov : use any block device that exists, and test
;     GET_MODE with files that have known modes. The checks for GDL only are
;     in TEST_FILE_TEST_GDL
;
; -----------------------------------------------
;
; a block device of this computer; '' if there is none (containers)
;
function TFT_BLOCK_DEVICE
;
devices=FILE_SEARCH('/dev/*', /TEST_BLOCK_SPECIAL, count=nb_devices)
for ii=0, nb_devices-1 do if ~FILE_TEST(devices[ii], /SYMLINK) then return, devices[ii]
return, ''
;
end
;
; -----------------------------------------------
;
pro TEST_FILE_TEST_DIR_DANGLING, cumul_errors, test=test
;
if (!version.os_family NE 'unix') then begin
   MESSAGE, /continue, 'This code works only on Unix-like OS'
   return
endif
;
nb_errors=0
;
; Testing dangling symlink
;
tdirsym1='test_dangling_Symlink_Dir_for_FILE_TEST_1'
tdirsym2='test_dangling_Symlink_Dir_for_FILE_TEST_2'
;
; cleaning to avoid unwanted message
FILE_DELETE, tdirsym1, tdirsym2, /allow_nonexistent
;
FILE_MKDIR, tdirsym1
FILE_LINK, tdirsym1, tdirsym2
FILE_DELETE, tdirsym1
;
; if "tdirsym1" fully removed ? dir, symlink & dangling_symlink ?
if FILE_TEST(tdirsym1) then ERRORS_ADD, nb_errors, 'dir 1 not removed !!' 
;
; 2026 : dasergatskov : as in IDL, a dangling link does not exist for
;   FILE_TEST, except with /DANGLING_SYMLINK
if ~(FILE_INFO(tdirsym2)).exists then ERRORS_ADD, nb_errors, 'dir. 2 (a symlink) was removed'
if FILE_TEST(tdirsym2) then ERRORS_ADD, nb_errors, 'dir. 2 (dangling) exists'
info=FILE_INFO(tdirsym2)
if ~ARRAY_EQUAL([info.symlink, info.dangling_symlink, info.size], [0,1,0]) then $
   ERRORS_ADD, nb_errors, 'FILE_INFO of a dangling link'
if FILE_TEST(tdirsym2, /regular) then ERRORS_ADD, nb_errors, 'dir. 2 is now regular'
if FILE_TEST(tdirsym2, /symlink) then ERRORS_ADD, nb_errors, 'dir. 2 (dangling) is a symlink'
if ~FILE_TEST(tdirsym2, /dangling) then ERRORS_ADD, nb_errors, 'dir. 2 NOT seen as dangling'
;
; removing dangling file 2
FILE_DELETE, tdirsym2
;
; we redo all the test because something wrong may happen 
; on dangling symlink ! (not being well done as expected !)
if FILE_TEST(tdirsym2) then ERRORS_ADD, nb_errors, 'dir. 2 not removed (after)' 
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST_DIR_DANGLING', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
;
pro TEST_FILE_TEST_DIR_BASIC, cumul_errors, test=test
;
nb_errors=0
;
; Create test directory
tdir='tdir_for_file_test'
FILE_MKDIR, tdir
;
; Test if exists
if ~FILE_TEST(tdir) then ERRORS_ADD, nb_errors, 'Dir. not detected'
; Test if it is directory
if ~FILE_TEST(tdir, /dir) then ERRORS_ADD, nb_errors, 'Dir. not considered as Dir'
; Test if it is symlink
if FILE_TEST(tdir, /sym) then ERRORS_ADD, nb_errors, 'Dir. is considered as symlink (but should not !)'
; Test if it is regular
if FILE_TEST(tdir, /regular) then ERRORS_ADD, nb_errors, 'Dir. is considered as a regular file (but should not !)'
;
; cleaning
FILE_DELETE, tdir
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST_DIR_BASIC', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
;
pro TEST_FILE_TEST_DIR_SYMLINK, cumul_errors, test=test
;
if (!version.os_family NE 'unix') then begin
   MESSAGE, /continue, 'This code works only on Unix-like OS'
   return
endif
;
nb_errors=0
;
; Create test directory
tdir='tdir_for_file_test'
FILE_MKDIR, tdir
;
;Create test folder symlink
tdirsym='testSymlinkDirectory_for_FILE_TEST'
FILE_LINK, tdir, tdirsym
;
;Test if it exists
if ~FILE_TEST(tdirsym) then ERRORS_ADD, nb_errors, 'symlink of Dir. not detected'
;Test if it is symlink of directory
if ~FILE_TEST(tdirsym, /dir) then ERRORS_ADD, nb_errors, 'symlink of Dir. not considered as Dir.'
;Test if it is symlink
if ~FILE_TEST(tdirsym, /sym) then ERRORS_ADD, nb_errors, 'symlink is not considered as symlink'
;
;Remove test directory and symlink
FILE_DELETE, /recur, tdir
FILE_DELETE, tdirsym
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST_DIR_SYMLINK', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------

pro TEST_FILE_TEST_FILE_BASIC, cumul_errors, test=test
;
nb_errors=0
;
; Create 2 test files : one without nothing, the other one with content
tfile1='tfile_for_FILE_TEST_void'
tfile2='tfile_for_FILE_TEST_non_void'
;
; cleaning to avoid unwanted message
FILE_DELETE, tfile1, tfile2, /allow_nonexistent
;
; creating a void file
OPENW, flun, tfile1, /get_lun
CLOSE, flun
FREE_LUN, flun
;
OPENW, flun, tfile2, /get_lun
PRINTF, flun, 'this is a non void file !'
CLOSE, flun
FREE_LUN, flun
;
; Test if both files exist
if ~FILE_TEST(tfile1) then ERRORS_ADD, nb_errors, 'file 1 not detected'
if ~FILE_TEST(tfile2) then ERRORS_ADD, nb_errors, 'file 2 not detected'
;
; Test if it is directory
if FILE_TEST(tfile1, /dir) then ERRORS_ADD, nb_errors, 'file 1 is considered as Dir.'
if FILE_TEST(tfile2, /dir) then ERRORS_ADD, nb_errors, 'file 2 is considered as Dir.'
;
; Test if it is symlink
if (!version.os_family EQ 'unix') then begin
   if FILE_TEST(tfile1, /sym) then ERRORS_ADD, nb_errors, 'file 1 is considered as symlink'
   if FILE_TEST(tfile2, /sym) eq 1 then ERRORS_ADD, nb_errors, 'file 2 is considered as symlink'
endif
;
; Test if it is symlink
if ~FILE_TEST(tfile1, /zero_length) then ERRORS_ADD, nb_errors, 'file 1 is NOT considered as zero_length'
if FILE_TEST(tfile2, /zero_length) then ERRORS_ADD, nb_errors, 'file 2 is considered as zero_length'
;
; Test if regular
if ~FILE_TEST(tfile1, /regular) then ERRORS_ADD, nb_errors, 'file 1 is NOT considered as zero_length'
if ~FILE_TEST(tfile2, /regular) then ERRORS_ADD, nb_errors, 'file 2 is considered as zero_length'
;
; final cleaning
FILE_DELETE, tfile1, tfile2, /allow_nonexistent

; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST_FILE_BASIC', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
;
pro TEST_FILE_TEST_FILE_SYMLINK, cumul_errors, test=test
;
if (!version.os_family NE 'unix') then begin
   MESSAGE, /continue, 'This code works only on Unix-like OS'
   return
endif
;
nb_errors=0
;
tfile='tfile_for_FILE_TEST'
; cleaning to avoid unwanted message
FILE_DELETE, tfile, /allow_nonexistent
; creating
OPENW, flun, tfile, /get_lun
CLOSE, flun
FREE_LUN, flun
;
; Create test file symlink
tfilesym='testSymlinkFile_for_FILE_TEST'
FILE_LINK, tfile, tfilesym
;
; Test if it exists
if ~FILE_TEST(tfilesym) then ERRORS_ADD, nb_errors, 'symlink of file not detected'
; Test if it is symlink of directory
if FILE_TEST(tfilesym, /dir) then ERRORS_ADD, nb_errors, 'symlink of file is considered as Dir.'
; Test if it is symlink
if ~FILE_TEST(tfilesym, /sym) then ERRORS_ADD, nb_errors, 'symlink of file is not considered as symlink'
;
; Remove test file and symlink
FILE_DELETE, tfile, tfilesym, /allow_nonexistent
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST_FILE_SYMLINK', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
; testing special files
; https://askubuntu.com/questions/397493/what-does-the-first-character-of-unix-mode-string-indicate
;
pro TEST_FILE_TEST_UNIX, cumul_errors, test=test
;
if (!version.os_family NE 'unix') then begin
   MESSAGE, /continue, 'This code works only on Unix-like OS'
   return
endif
;
nb_errors=0
;
; testing /char file
;
special_file='/dev/urandom'
; see discussion in #764
if (STRPOS(STRlowCASE(!version.os), 'bsd') GE 0) then special_file='/dev/random'
;
mess='This special file '+special_file+' '
;
; Test if it exists
if ~FILE_TEST(special_file) then ERRORS_ADD, nb_errors, mess+'should exist !'
; Test if it is symlink of directory
if ~FILE_TEST(special_file, /char) then ERRORS_ADD, nb_errors, mess+'is a Char (crw-rw-rw-) !'
; Test if it is symlink
if FILE_TEST(special_file, /sym) then ERRORS_ADD, nb_errors, mess+'is not a symlink !'
;; Test if it is regular
if FILE_TEST(special_file, /regular) then ERRORS_ADD, nb_errors, mess+'is NOT a regular !'
;
; testing /block file
;
special_file=TFT_BLOCK_DEVICE()
if (STRLEN(special_file) EQ 0) then begin
   MESSAGE, /continue, 'No block device found, not tested'
endif else begin
   mess='This special file '+special_file+' '
   if ~FILE_TEST(special_file) then ERRORS_ADD, nb_errors, mess+'should exist !'
   ;; Test if it is symlink of directory
   if FILE_TEST(special_file, /char) then ERRORS_ADD, nb_errors, mess+'is NOT a Char (crw-rw-rw-) !'
   ;; Test if it is symlink
   if FILE_TEST(special_file, /sym) then ERRORS_ADD, nb_errors, mess+'is NOT a symlink !'
   ;; Test if it is block
   if ~FILE_TEST(special_file, /block) then ERRORS_ADD, nb_errors, mess+'must be a block device !'
   ;; Test if it is regular
   if FILE_TEST(special_file, /regular) then ERRORS_ADD, nb_errors, mess+'is NOT a regular !'
endelse

; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST_UNIX', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
; testing returned mode for some files
;
pro TEST_FILE_TEST_GET_MODE, cumul_errors, test=test
;
Notunix = !version.os_family NE 'unix'
if (Notunix) then begin
   MESSAGE, /continue, 'This code applies only to Unix-like OS'
   return
endif
;
nb_errors=0
;
file='tfile_for_FILE_TEST_mode'
modes=['600'o, '640'o, '755'o]
for ii=0, N_ELEMENTS(modes)-1 do begin
   OPENW, lun, file, /get_lun
   FREE_LUN, lun
   FILE_CHMOD, file, modes[ii]
   if ~FILE_TEST(file, get_mode=mode) || (mode NE modes[ii]) then $
      ERRORS_ADD, nb_errors, 'bad mode, expected '+STRING(modes[ii], format='(O3.3)')
   FILE_DELETE, file
endfor
;
; testing /char file
;
file_char='/dev/urandom'
mess='This file '+file_char+' '
expected_mode=438L
exist=FILE_TEST(file_char, get_mode=mode)
if ~exist then begin
   ERRORS_ADD, nb_errors, mess+'should exist !'
endif else begin
   if (mode ne expected_mode)  then $
        ERRORS_ADD, nb_errors, mess+'has a bad mode !'
endelse
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST_GET_MODE', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
; GDL only (IDL: not known)
;
pro TEST_FILE_TEST_GDL, cumul_errors, test=test
;
nb_errors=0
;
; the same variable for the names and the modes
file='tfile_for_FILE_TEST_same_variable'
OPENW, lun, file, /get_lun
FREE_LUN, lun
exist=FILE_TEST(file, get_mode=mode)
names=[file, 'no_such_file']
exist=FILE_TEST(names, get_mode=names)
if ~ARRAY_EQUAL(exist, [1,0]) then ERRORS_ADD, nb_errors, 'names used for GET_MODE'
if ~ARRAY_EQUAL(names, [mode,0]) then ERRORS_ADD, nb_errors, 'modes instead of names'
FILE_DELETE, file
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST_GDL', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
;
pro TEST_FILE_TEST, test=test, no_exit=no_exit, help=help
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_FILE_TEST, test=test, no_exit=no_exit, help=help'
   return
endif
;
cumul_errors=0
;
TEST_FILE_TEST_UNIX, cumul_errors, test=test
TEST_FILE_TEST_GET_MODE, cumul_errors, test=test
;
TEST_FILE_TEST_FILE_BASIC, cumul_errors, test=test
TEST_FILE_TEST_FILE_SYMLINK, cumul_errors, test=test
;
TEST_FILE_TEST_DIR_BASIC, cumul_errors, test=test
TEST_FILE_TEST_DIR_SYMLINK, cumul_errors, test=test
TEST_FILE_TEST_DIR_DANGLING, cumul_errors, test=test
;
DEFSYSV, '!GDL', exists=is_gdl
if is_gdl then TEST_FILE_TEST_GDL, cumul_errors, test=test
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_TEST', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
