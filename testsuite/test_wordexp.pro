;
; Alain C., 27 November 2017
;
; In order to try to avoid to make too much mess,
; we work in IDL_TMPDIR since it does exist
; in IDL, FL & GDL
;
; Before applying patch by Greg Jung (2017-NOV-27), we know that :
;
; Don't work well before 2018-MAR-22 :
; - FILE_LINE, FILE_TEST
;
; May work well (not a garanty it works always well) :
; - CD
; - FILE_DIRNAME, FILE_BASENAME, FILE_MKDIR
; - FILE_INFO, FILE_SEARCH
;
; ---------------------------------------
; Modifications history :
;
; - 2018-MAR-21 : AC. rewriting and expand of initial version
; - 2026-NOV-26 : DAS. testing '~', '$HOME' and wildcards (#2022, #2209)
; - 2026-NOV-30 : AC. cleaning ! (/test, /help, /no_exit) and merging
; (test_wordexp_null_string.pro merged here) better protection
; if the operations cannot be done ...
; - 2026 : dasergatskov : wildcards on Windows too
; - 2026 : dasergatskov : the checks of '~' are for GDL only: they set
;   HOME, and IDL ignores that
;
; ---------------------------------------
;
; TEST_WORDEXP_NULL_STRING
;
; This test exists because once upon a time WordExp()
; crashed when the input is a string without elements
;
; WordExp() crashed when called with a null string ...
; as a result, openr was broken ...
; Authored by: alaingdl 2018-04-25
; https://sourceforge.net/p/gnudatalanguage/svn/4121/
;
; Sylwerter wrote this test
; https://github.com/gnudatalanguage/gdl/pull/273
;
; Modifications history for TEST_WORDEXP_NULL_STRING :
; - 2024-04-15 AC : cleaning (details ...)
;    I hope to merge that into TEST_WORDEXP
; - 2026-11-30 AC : merged into test_wordexp.pro
; 
pro TEST_WORDEXP_NULL_STRING, cumul_errors, test=test
;
nb_errors=0
;
; The test it-self !
;
OPENR, unit, '', ERROR=error, /get_lun
;
if (error GE 0) then ERRORS_ADD, nb_errors, 'This ERROR should be negative'
;
; unit should not be defined ...
if ISA(unit) then ERRORS_ADD, nb_errors, 'This UNIT should not be define'
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_WORDEXP_NULL_STRING', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ------------ this part related to ~ expansion -------
;
; create files with suffix equal to lines number inside
; (for later tests)
;
pro TEST_WE_CREATE_FILES, files, test=test, verbose=verbose
;
for jj=0, N_ELEMENTS(files)-1 do begin
   GET_LUN, nblun
   OPENW, nblun, files[jj]
   for ii=1, jj+1 do PRINTF, nblun, ii
   CLOSE, nblun
   FREE_LUN, nblun
endfor
;
if KEYWORD_SET(verbose) then begin
   print, 'Trying to create : ', files
   print, 'Succeed to create : ', FILE_TEST(files)
endif
;
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
;
; helpers returning a failure value instead of halting
;
function TEST_WE_LINES, name
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   return, -1
endif
return, FILE_LINES(name)
end
;
function TEST_WE_OPEN, name, write=write
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   return, 0
endif
if KEYWORD_SET(write) then OPENW, lun, name, /GET_LUN $
else OPENR, lun, name, /GET_LUN
FREE_LUN, lun
return, 1
end
;
function TEST_WE_CD, name
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   return, ''
endif
CD, name, current=old_dir
CD, current=new_dir
CD, old_dir
return, new_dir
end
;
; the names that must be expanded to "expected", a file with 5 lines
;
pro TEST_WE_NAMES, nb_errors, names, expected, verbose=verbose
for ii=0, N_ELEMENTS(names)-1 do begin
   info=FILE_INFO(names[ii])
   if KEYWORD_SET(verbose) then print, names[ii], ' -> ', info.name
   if info.name NE expected then $
      ERRORS_ADD, nb_errors, 'FILE_INFO with : '+names[ii]
   if TEST_WE_LINES(names[ii]) NE 5 then $
      ERRORS_ADD, nb_errors, 'FILE_LINES with : '+names[ii]
   if ~TEST_WE_OPEN(names[ii]) then $
      ERRORS_ADD, nb_errors, 'OPENR with : '+names[ii]
endfor
end
;
; '~', '$HOME' and wildcards must be expanded. They were not on macOS
; while GDL ignored SIGCHLD: macOS wordexp() runs a shell and waits
; for it (#2022, #2209). HOME is set to "home" so that the files
; created there by TEST_WE_CREATE_FILES are in '~'.
;
; 2026 : dasergatskov : FILE_INFO gives names with PATH_SEP()
;
pro TEST_WE_EXPANSION, nb_errors, home, test=test, verbose=verbose
;
errors_exp=0
old_home=GETENV('HOME')
SETENV, 'HOME='+home
;
; 'a.5' is the only file matching 'a.?' and 'a.*'
expected=home+PATH_SEP()+'a.5'
TEST_WE_NAMES, errors_exp, ['$HOME/a.5', home+'/a.?', home+'/a.*'], expected, verbose=verbose
;
; a variable at the very end of the name; CD gives the resolved path,
; so compare with CD to "home" itself
if TEST_WE_CD('$HOME') NE TEST_WE_CD(home) then $
   ERRORS_ADD, errors_exp, 'CD with : $HOME'
;
; IDL ignores a new value of HOME for '~'
DEFSYSV, '!GDL', exists=is_gdl
if is_gdl then begin
   TEST_WE_NAMES, errors_exp, ['~/a.5', '~/a.*'], expected, verbose=verbose
   if TEST_WE_CD('~') NE TEST_WE_CD(home) then $
      ERRORS_ADD, errors_exp, 'CD with : ~'
   ;
   ; '~' must be expanded for a file that does not exist yet
   if ~TEST_WE_OPEN('~/new_file', /write) || ~FILE_TEST(home+'/new_file') then $
      ERRORS_ADD, errors_exp, 'OPENW with : ~/new_file'
   FILE_DELETE, home+'/new_file', /ALLOW_NONEXISTENT
   ;
   ; Windows without HOME: '~' is USERPROFILE
   if !version.os_family eq 'Windows' && GETENV('USERPROFILE') ne '' then begin
      SETENV, 'HOME='
      info=FILE_INFO('~')
      if KEYWORD_SET(verbose) then print, '~ (no HOME) -> ', info.name
      ; not as text, USERPROFILE can contain '/' or '\'
      if ~FILE_SAME(info.name, GETENV('USERPROFILE'), /NOEXPAND_PATH) then $
         ERRORS_ADD, errors_exp, 'FILE_INFO with : ~ (no HOME)'
   endif
endif
;
SETENV, 'HOME='+old_home
;
if KEYWORD_SET(verbose) then begin
   BANNER_FOR_TESTSUITE, 'testing ~, $HOME and wildcards', errors_exp, /short
endif

; --------------------
;
BANNER_FOR_TESTSUITE, 'TEST_WE_EXPANSION', errors_exp, /short
ERRORS_CUMUL, nb_errors, errors_exp
;
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
;
;pro TEST_WE_TEST, nb_errors, fields, flags, test=test, verbose=verbose
;
;for ii=0, N_ELEMENTS(files)-1 do begin
;   if flag[ii] EQ 0 then $
;      ERRORS_ADD, nb_errors, 'Problem with subdir : '+subdirs[ii]      
;endfor
;
;if KEYWORD_SET(test) then STOP
;
;end
; -----------------------------------------------
;
; root_dir : the root where we will work (by default IDL_TMPDIR)
; working_dir : the dir where we create files & subdirs
;
; return the FQN of the working_dir
; 
function TEST_WE_INIT_CREATE_FILES, root_dir=root_dir, test=test, verbose=verbose
;
; should work if lenght is 0 (eg working_dir='' AKA cur. dir)
; can be relative or absolute
;
if KEYWORD_SET(root_dir) then begin
   if ~FILE_TEST(root_dir, /directory) then FILE_MKDIR, root_dir
endif else begin
   ;; we prefer to work by default in /tmp ... (in fact IDL_TMPDIR)
   root_dir=GETENV('IDL_TMPDIR')
   ;;
   ;; does this directory realy exist ?
   ;; if not, working in /tmp
   if ~FILE_TEST(root_dir, /directory) then begin
      txt='IDL_TMPDIR dir. does not exist ?! creating a local IDL_TMPDIR'
      MESSAGE, txt, /continue
      root_dir = 'IDL_TMPDIR'
      FILE_MKDIR, root_dir
   endif
endelse
;
; We check whether we can work here
if ~FILE_TEST(root_dir,/dir,/write) then begin
   txt='Expected root dir : '+root_dir
   MESSAGE, txt+' exists but not writable', /cont
   return, ''
endif
;
CD, root_dir, current=initial_dir
;
; if ~KEYWORD_SET(main_subdir) then
working_dir='test_'+GDL_IDL_FL()+'_WordExp'
;
; creating it is needed
if ~FILE_TEST(working_dir) then begin
   FILE_MKDIR, working_dir
endif else begin
   ;; We check whether we can work here
   if ~FILE_TEST(working_dir,/dir,/write) then begin
      txt='Expected working dir : '+working_dir
      MESSAGE, txt+' exists but not writable', /cont
      return, ''
   endif
endelse
;
CD, working_dir
CD, cur=working_dir
print, 'Working here : ', working_dir
;
; Now we can create SubDirs and real files
;
subdirs=['normal','spa ce','q!mark','mix,ing :s']
if(!version.os_family eq 'Windows') then subdirs = subdirs[0:2]
FILE_MKDIR, subdirs
print, 'creating subdirs : ', subdirs+PATH_SEP()
;
; testing whether the dirs were created
; (but we don't check the names now ...)
;
res=FILE_TEST(working_dir+PATH_SEP()+subdirs)
;
if TOTAL(res) EQ N_ELEMENTS(subdirs) then begin
   print, 'All subdirs were created'
endif else begin
   for ii=0, N_ELEMENTS(subdirs)-1 do begin
      if res[ii] EQ 0 then $
         ERRORS_ADD, nb_errors, 'Problem with subdir : '+subdirs[ii]      
   endfor
endelse
;
; creating files in those SubDirs
;
files=['a1','a 2','a  3','a;4','a.5','a&6']
print, 'Creating some files in each subdirs : ', files
;
for ii=0, N_ELEMENTS(subdirs)-1 do begin
   CD, working_dir+PATH_SEP()+subdirs[ii]
   TEST_WE_CREATE_FILES, files
endfor
;
return, working_dir
;
end
;
; -----------------------------------------------
;
pro TEST_WORDEXP_FILE, cumul_errors, working_dir, test=test, verbose=verbose
;
nb_errors=0
;
if ~FILE_TEST(working_dir) then begin
   ERRORS_ADD, nb_errors, 'No existing working dir. '+working_dir
   ERRORS_CUMUL, cumul_errors, nb_errors
   return
endif
;
CD, working_dir, cur=initial_dir
;
subdirs=['normal','spa ce','q!mark','mix,ing :s']
if(!version.os_family eq 'Windows') then subdirs = subdirs[0:2]
files=['a1','a 2','a  3','a;4','a.5','a&6']
;
; testing the created files
;
; 1 Local (going *before* in the sub-dirs
;
for ii=0, N_ELEMENTS(subdirs)-1 do begin
   ;;
   CD, working_dir+PATH_SEP()+subdirs[ii]
   ;;
   ;; do we have created all the files ?
   ;; or maybe the name(s) is/are wrong
   res_test=FILE_TEST(files)
   if TOTAL(res_test) EQ N_ELEMENTS(files) then begin
      print, 'All files have been created (Local)'
   endif else begin
      for ii=0, N_ELEMENTS(files)-1 do begin
         if res_test[ii] EQ 0 then $
            ERRORS_ADD, nb_errors, 'Problem Local with file : '+files[ii]      
      endfor
   endelse
   ;;
   ;; do the files having the good number of lines ?!
   ;; or maybe the name(s) is/are wrong
   ok=EXECUTE('res_lines=FILE_LINES(files)')
   if ~ok then res_lines=REPLICATE(-1, N_ELEMENTS(files))
   for ii=0, N_ELEMENTS(files)-1 do begin
      if res_lines[ii] NE ii+1 then $
         ERRORS_ADD, nb_errors, 'Problem NbLines Local with file : '+files[ii]
   endfor 
endfor
;
CD, working_dir
CD, current=current
if KEYWORD_SET(verbose) then print, 'We are here : ', current
;
; 2 Global (not going into sub-dirs)
;
for ii=0, N_ELEMENTS(subdirs)-1 do begin
   ;;
   path=working_dir+PATH_SEP()+subdirs[ii]+PATH_SEP()
   ;;
   ;; do we have created all the files ?
   ;; or maybe the name(s) is/are wrong
   res_test=FILE_TEST(path+files)
   if TOTAL(res_test) EQ N_ELEMENTS(files) then begin
      print, 'All files have been created (Global)'
   endif else begin
      for ii=0, N_ELEMENTS(files)-1 do begin
         if res_test[ii] EQ 0 then $
            ERRORS_ADD, nb_errors, 'Problem Global with file : '+files[ii]      
      endfor
   endelse
   ;;
   ;; do the files having the good number of lines ?!
   ;; or maybe the name(s) is/are wrong
   ok=EXECUTE('res_lines=FILE_LINES(path+files)')
   if ~ok then res_lines=REPLICATE(-1, N_ELEMENTS(files))
   for ii=0, N_ELEMENTS(files)-1 do begin
      if res_lines[ii] NE ii+1 then $
         ERRORS_ADD, nb_errors, 'Problem NbLines Global with file : '+files[ii]
   endfor
endfor
;
; ----------------------------------
; testing again FILE_BASENAME
;
errors_base=0
base=FILE_BASENAME(files)
expected_base=files
if ~ARRAY_EQUAL(base,expected_base) then $
   ERRORS_ADD, errors_base, 'basic FILE_BASENAME'
;
for ii=0, N_ELEMENTS(subdirs)-1 do begin
   ;; full
   path=working_dir+PATH_SEP()+subdirs[ii]+PATH_SEP()
   base=FILE_BASENAME(path+files)
   if ~ARRAY_EQUAL(base,expected_base) then $
      ERRORS_ADD, errors_base, 'full add FILE_BASENAME'
   ;; relative
   path=subdirs[ii]+PATH_SEP()
   base=FILE_BASENAME(path+files)
   if ~ARRAY_EQUAL(base,expected_base) then $
      ERRORS_ADD, errors_base, 'relative add FILE_BASENAME'
endfor
BANNER_FOR_TESTSUITE, 'testing FILE_BASENAME', errors_base, /short
ERRORS_CUMUL, nb_errors, errors_base
;
; ----------------------------------
; testing again FILE_DIRNAME
;
errors_dir=0
dir=FILE_DIRNAME(files)
expected_dir=REPLICATE('.',N_ELEMENTS(files))
if ~ARRAY_EQUAL(dir,expected_dir) then $
   ERRORS_ADD, errors_dir, 'basic FILE_DIRNAME'
;
for ii=0, N_ELEMENTS(subdirs)-1 do begin
   ;; full
   path=working_dir+PATH_SEP()+subdirs[ii]+PATH_SEP()
   dir=FILE_DIRNAME(path+files)
   expected_dir=REPLICATE(working_dir+PATH_SEP()+subdirs[ii],N_ELEMENTS(files))
   if ~ARRAY_EQUAL(dir,expected_dir) then $
      ERRORS_ADD, errors_dir, 'full add FILE_DIRNAME '+path
   ;; relative
   path=subdirs[ii]+PATH_SEP()
   dir=FILE_DIRNAME(path+files)
   expected_dir=REPLICATE(subdirs[ii],N_ELEMENTS(files))
   if ~ARRAY_EQUAL(dir,expected_dir) then $
      ERRORS_ADD, errors_dir, 'relative add FILE_DIRNAME '+path
endfor
BANNER_FOR_TESTSUITE, 'testing FILE_DIRNAME', errors_dir, /short
ERRORS_CUMUL, nb_errors, errors_dir
;
; ----------------------------------
; testing again FILE_SEARCH
;
errors_search=0
;
for ii=0, N_ELEMENTS(subdirs)-1 do begin
   ;;
   path=working_dir+PATH_SEP()+subdirs[ii]+PATH_SEP()
   res_search=FILE_SEARCH(path, 'a*')
   exp_search=path+files
   res_search=res_search(SORT(res_search))
   exp_search=exp_search(SORT(exp_search))
   ;;
   if ~ARRAY_EQUAL(res_search,exp_search) then $
      ERRORS_ADD, errors_search, 'names in FILE_SEARCH'
endfor
;
; global
path=working_dir+PATH_SEP()
res_search=FILE_SEARCH(path, 'a*2')
exp_search=path+subdirs+PATH_SEP()+files[1]
res_search=res_search(SORT(res_search))
exp_search=exp_search(SORT(exp_search))
;
if ~ARRAY_EQUAL(res_search,exp_search) then $
   ERRORS_ADD, errors_search, 'size in FILE_SEARCH'
;
BANNER_FOR_TESTSUITE, 'testing FILE_SEARCH', errors_search, /short
ERRORS_CUMUL, nb_errors, errors_search
;
; ----------------------------------
; testing again FILE_INFO
;
errors_info=0
;
for ii=0, N_ELEMENTS(subdirs)-1 do begin
   ;; full
   path=working_dir+PATH_SEP()+subdirs[ii]+PATH_SEP()
   info=FILE_INFO(path+files)
   ;;
   res_names=info[*].name
   res_size=info[*].size
   expected_names=path+files
   expected_size=9*(1+L64INDGEN(N_ELEMENTS(files)))
   ;;
   if ~ARRAY_EQUAL(res_names,expected_names) then $
      ERRORS_ADD, errors_info, 'names in FILE_INFO '
   ;;
   if ~ARRAY_EQUAL(res_size,expected_size,/no_type) then $
      ERRORS_ADD, errors_info, 'size in FILE_INFO '
endfor
BANNER_FOR_TESTSUITE, 'testing FILE_INFO', errors_info, /short
ERRORS_CUMUL, nb_errors, errors_info
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_WORDEXP_FILE', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
;
if KEYWORD_SET(test) then begin
   print, 'Current Dir. : ', GETENV('PWD')
   STOP
endif
;
CD, initial_dir
;
end
;
; -----------------------------------------------
;
pro TEST_WORDEXP, help=help, test=test, verbose=verbose, $
                  root_dir=root_dir, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_WORDEXP, help=help, test=test, verbose=verbose, $'
   print, '                  root_dir=root_dir, no_exit=no_exit'
   return
endif
;
if STRLOWCASE(!version.os_name) eq 'windows' then begin
   message, /continue, 'This code is not design for MSwin plateform'
   message, /continue, 'not sure this code can survive on MS-window OS'
   message, /continue, 'Please report any problem (or success) and improvments'
   message, /continue, 'please report bugs on GitHub GDL site'
endif
;
cumul_errors=0
CD, cur=cur
;
working_dir=TEST_WE_INIT_CREATE_FILES(root_dir=root_dir, test=test, verbose=verbose)
if (STRLEN(working_dir) GT 0) then begin
   ;;
   TEST_WORDEXP_FILE, cumul_errors, working_dir, test=test, verbose=verbose
   ;;
   ;; testing expansion of '~', '$HOME' and wildcards
   wd=working_dir+PATH_SEP()+'normal'
   TEST_WE_EXPANSION, cumul_errors, wd, test=test, verbose=verbose
   ;;
endif else begin
   ERRORS_ADD, cumul_errors, 'Bad Init for mandatory files !'
endelse
;
TEST_WORDEXP_NULL_STRING, cumul_errors, test=test
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_WORDEXP', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
; go back home
CD, cur
;
end
