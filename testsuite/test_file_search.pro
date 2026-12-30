;
; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; under GNU GPL 2 or later
;
; Testing FILE_SEARCH, variables, wildcards, escapes and parent steps.
;
; The procedures TEST_FILE_SEARCH_GDL_* are for GDL only: IDL gives
; other results there, or we do not know them.
;
; ---------------------------------------
; Modifications history :
;
; - 2026 : dasergatskov : initial version, with the new code for file
;   names (#1049, #2309, #2360)
; - 2026 : dasergatskov : links in a recursive search; all checks for
;   GDL only are together; a separator at the end of a name in a variable; a
;   current directory that has been removed
; - 2026 : dasergatskov : ~user on Windows, unknown users on Unix (#2360)
; - 2026 : dasergatskov : parent steps and expansion in a name starting with ~user
;
; ---------------------------------------
;
pro TFS_CHECK, nb_errors, what, result, expected, verbose=verbose
;
if KEYWORD_SET(verbose) then print, what, ' -> ', result
if ~ARRAY_EQUAL(result, expected) || (N_ELEMENTS(result) NE N_ELEMENTS(expected)) then $
   ERRORS_ADD, nb_errors, what+' gives : '+STRJOIN(result, ' ')
;
end
;
; ---------------------------------------
;
pro TFS_CREATE, files, _extra=extra
;
for ii=0, N_ELEMENTS(files)-1 do begin
   OPENW, lun, files[ii], /GET_LUN, _extra=extra
   PRINTF, lun, files[ii]
   FREE_LUN, lun
endfor
;
end
;
; ---------------------------------------
; returns 1 if the name is refused
;
function TFS_FAILS, name
;
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   return, 1
endif
info=FILE_INFO(name)
return, 0
;
end
;
; ---------------------------------------
; On Windows /EXPAND_TILDE should report that ~user requires Unix, on Unix
; that there is no such user.
;
function TFS_TILDE_ERROR, name
;
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   reason=!version.os_family EQ 'Windows' ? '~user' : 'Unknown user'
   return, STRPOS(!ERROR_STATE.MSG, reason) GE 0
endif
files=FILE_SEARCH(name, /EXPAND_TILDE)
return, 0
;
end
;
; ---------------------------------------
;
pro TEST_FILE_SEARCH_PATTERNS, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
;
TFS_CHECK, nb_errors, 'a*', FILE_SEARCH('a*'), ['a1','a2'], verbose=verbose
TFS_CHECK, nb_errors, 'a?', FILE_SEARCH('a?'), ['a1','a2'], verbose=verbose
TFS_CHECK, nb_errors, '[ab]1', FILE_SEARCH('[ab]1'), 'a1', verbose=verbose
TFS_CHECK, nb_errors, 'a[!1]', FILE_SEARCH('a[!1]'), 'a2', verbose=verbose
TFS_CHECK, nb_errors, '{b,a}*', FILE_SEARCH('{b,a}*'), ['a1','a2','b.txt'], verbose=verbose
TFS_CHECK, nb_errors, 'a{1}', FILE_SEARCH('a{1}'), 'a1', verbose=verbose
TFS_CHECK, nb_errors, 'no match', FILE_SEARCH('zz*', count=count), '', verbose=verbose
TFS_CHECK, nb_errors, 'COUNT without match', count, 0, verbose=verbose
;
TFS_CHECK, nb_errors, 'A*, FOLD_CASE=0', FILE_SEARCH('A*', FOLD_CASE=0), '', verbose=verbose
if !version.os_family EQ 'Windows' then begin
   TFS_CHECK, nb_errors, 'default case folding', FILE_SEARCH('A*'), ['a1','a2'], verbose=verbose
   TFS_CHECK, nb_errors, 'literal case', FILE_SEARCH('A1', FOLD_CASE=0), '', verbose=verbose
   TFS_CHECK, nb_errors, 'parent case', FILE_SEARCH('D/a*', FOLD_CASE=0), '', verbose=verbose
   TFS_CHECK, nb_errors, 'suffix default', FILE_BASENAME('x.PRO','.pro'), 'x', verbose=verbose
endif
TFS_CHECK, nb_errors, 'A*, /FOLD_CASE', FILE_SEARCH('A*', /FOLD_CASE), ['a1','a2'], verbose=verbose
TFS_CHECK, nb_errors, '[A-B]*, /FOLD_CASE', FILE_SEARCH('[A-B]*', /FOLD_CASE), ['a1','a2','b.txt'], verbose=verbose
TFS_CHECK, nb_errors, 'suffix, FOLD_CASE=0', FILE_BASENAME('x.PRO','.pro', FOLD_CASE=0), 'x.PRO', verbose=verbose
TFS_CHECK, nb_errors, 'suffix, /FOLD_CASE', FILE_BASENAME('x.PRO','.pro', /FOLD_CASE), 'x', verbose=verbose
;
; the results follow the order of the inputs
TFS_CHECK, nb_errors, 'array', FILE_SEARCH(['b*','a?']), ['b.txt','a1','a2'], verbose=verbose
;
TFS_CHECK, nb_errors, 'recursive', FILE_SEARCH('d','a*'), 'd'+PATH_SEP()+['a1','sub'+PATH_SEP()+'a3'], verbose=verbose
TFS_CHECK, nb_errors, 'recursive, /TEST_REGULAR', FILE_SEARCH('d','[as]*', /TEST_REGULAR), $
           'd'+PATH_SEP()+['a1','sub'+PATH_SEP()+'a3'], verbose=verbose
TFS_CHECK, nb_errors, 'recursive, path', FILE_SEARCH('d','sub/a*'), $
           'd'+PATH_SEP()+'sub'+PATH_SEP()+'a3', verbose=verbose
TFS_CHECK, nb_errors, 'recursive, path with PATH_SEP()', FILE_SEARCH('d','sub'+PATH_SEP()+'a*'), $
           'd'+PATH_SEP()+'sub'+PATH_SEP()+'a3', verbose=verbose
TFS_CHECK, nb_errors, 'recursive from .', FILE_SEARCH('.','a3'), $
           STRJOIN(['.','d','sub','a3'], PATH_SEP()), verbose=verbose
TFS_CHECK, nb_errors, 'recursive from an empty name', FILE_SEARCH('','a3'), $
           STRJOIN(['d','sub','a3'], PATH_SEP()), verbose=verbose
;
; The first relative component stays when followed by "..".
TFS_CHECK, nb_errors, './d//a1', FILE_SEARCH('./d//a*'), 'd'+PATH_SEP()+'a1', verbose=verbose
TFS_CHECK, nb_errors, 'd/../a1', FILE_SEARCH('d/../a1'), STRJOIN(['d','..','a1'], PATH_SEP()), verbose=verbose
TFS_CHECK, nb_errors, 'FILE_INFO ./d//a1', (FILE_INFO('./d//a1')).name, 'd'+PATH_SEP()+'a1', verbose=verbose
;
TFS_CHECK, nb_errors, '/TEST_DIRECTORY', FILE_SEARCH('*', /TEST_DIRECTORY), 'd', verbose=verbose
TFS_CHECK, nb_errors, '/MARK_DIRECTORY', FILE_SEARCH('d', /MARK_DIRECTORY), 'd'+PATH_SEP(), verbose=verbose
TFS_CHECK, nb_errors, '/FULLY_QUALIFY_PATH', FILE_BASENAME(FILE_SEARCH('a1', /FULLY_QUALIFY_PATH)), 'a1', verbose=verbose
TFS_CHECK, nb_errors, '/FULLY_QUALIFY_PATH is complete', $
           FILE_SEARCH('a1', /FULLY_QUALIFY_PATH) EQ FILE_EXPAND_PATH('a1'), 1, verbose=verbose
;
; the result with /NULL is !NULL
if N_ELEMENTS(FILE_SEARCH('zz*', /NULL)) NE 0 then ERRORS_ADD, nb_errors, '/NULL without match'
;
; /NOSORT gives the same files in any order
files=FILE_SEARCH('*', /NOSORT)
TFS_CHECK, nb_errors, '/NOSORT', files[SORT(files)], ['a1','a2','b.txt','d'], verbose=verbose
files=FILE_SEARCH('d', '*', /NOSORT)
TFS_CHECK, nb_errors, 'recursive, /NOSORT', files[SORT(files)], FILE_SEARCH('d', '*'), verbose=verbose
TFS_CHECK, nb_errors, '{b.txt,a1}', FILE_SEARCH('{b.txt,a1}'), ['a1','b.txt'], verbose=verbose
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH_PATTERNS', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
;
pro TEST_FILE_SEARCH_EXPAND_PATH, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
;
CD, current=here
; '~' is an ordinary name here (probe 02)
names=['', 'a1', './a1', 'd/', 'd/../a1', 'zz/../y', 'd//sub/./a3', '~', '~/a1', '~zz/a1']
expected=here+['', PATH_SEP()+['a1','a1','d','a1','y',STRJOIN(['d','sub','a3'], PATH_SEP()), $
                               '~','~'+PATH_SEP()+'a1','~zz'+PATH_SEP()+'a1']]
for ii=0, N_ELEMENTS(names)-1 do $
   TFS_CHECK, nb_errors, 'FILE_EXPAND_PATH '+names[ii], FILE_EXPAND_PATH(names[ii]), expected[ii], verbose=verbose
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH_EXPAND_PATH', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
;
pro TEST_FILE_SEARCH_VARIABLES, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
SETENV, 'GDL_TFS_NAME=a1'
if !version.os_family EQ 'Windows' then begin
   TFS_CHECK, nb_errors, 'environment default', FILE_SEARCH('$GDL_TFS_NAME'), '', verbose=verbose
   TFS_CHECK, nb_errors, 'separator before closing brace', $
              FILE_TEST('${GDL_TFS_NONE:-d\}a1'), 1, verbose=verbose
endif
;
; on Windows both keywords are off by default
TFS_CHECK, nb_errors, 'EXPAND_TILDE=0', FILE_SEARCH('~/a1', EXPAND_TILDE=0), '', verbose=verbose
TFS_CHECK, nb_errors, '$NAME', FILE_SEARCH('$GDL_TFS_NAME', /EXPAND_ENVIRONMENT), 'a1', verbose=verbose
TFS_CHECK, nb_errors, 'EXPAND_ENVIRONMENT=0', $
           FILE_SEARCH('$GDL_TFS_NAME', EXPAND_ENVIRONMENT=0), '', verbose=verbose
TFS_CHECK, nb_errors, '${NAME}', FILE_TEST('${GDL_TFS_NAME}'), 1, verbose=verbose
TFS_CHECK, nb_errors, '${NAME:-text}', FILE_TEST('${GDL_TFS_NONE:-a}1'), 1, verbose=verbose
TFS_CHECK, nb_errors, '${NAME', TFS_FAILS('${GDL_TFS_NAME'), 1, verbose=verbose
;
; a variable is replaced first: wildcards and braces in its value are active
values=['a?','a{1,2}','{a1,a2}']
for ii=0, N_ELEMENTS(values)-1 do begin
   SETENV, 'GDL_TFS_VALUE='+values[ii]
   TFS_CHECK, nb_errors, '$NAME is '+values[ii], FILE_SEARCH('$GDL_TFS_VALUE', /EXPAND_ENVIRONMENT), ['a1','a2'], verbose=verbose
endfor
SETENV, 'GDL_TFS_VALUE=a{1}'
TFS_CHECK, nb_errors, '$NAME is a{1}', FILE_BASENAME((FILE_INFO('$GDL_TFS_VALUE')).name), 'a1', verbose=verbose
SETENV, 'GDL_TFS_VALUE=1,2'
TFS_CHECK, nb_errors, 'a{$NAME}', FILE_SEARCH('a{$GDL_TFS_VALUE}', /EXPAND_ENVIRONMENT), ['a1','a2'], verbose=verbose
TFS_CHECK, nb_errors, 'a${NAME:-{1,2}}', FILE_SEARCH('a${GDL_TFS_NONE:-{1,2}}', /EXPAND_ENVIRONMENT), ['a1','a2'], verbose=verbose
;
; a separator at the end is ignored, but not the ones in {x/,y/}: there
; are no directories a1 and a2
names=['a1/','a{1,2}/','*/','{a1/,a2/}']
expected=['a1','a1 a2','a1 a2 b.txt d','']
for ii=0, N_ELEMENTS(names)-1 do begin
   SETENV, 'GDL_TFS_VALUE='+names[ii]
   TFS_CHECK, nb_errors, names[ii], STRJOIN(FILE_SEARCH(names[ii]), ' '), expected[ii], verbose=verbose
   TFS_CHECK, nb_errors, '$NAME is '+names[ii], $
              STRJOIN(FILE_SEARCH('$GDL_TFS_VALUE', /EXPAND_ENVIRONMENT), ' '), expected[ii], verbose=verbose
endfor
;
; more separators at the end
SETENV, 'GDL_TFS_VALUE=d//'
TFS_CHECK, nb_errors, '$NAME is d//', FILE_SEARCH('$GDL_TFS_VALUE', /EXPAND_ENVIRONMENT), 'd', verbose=verbose
SETENV, 'GDL_TFS_VALUE=/'
TFS_CHECK, nb_errors, '$NAME is /', FILE_SEARCH('$GDL_TFS_VALUE', /EXPAND_ENVIRONMENT), PATH_SEP(), verbose=verbose
TFS_CHECK, nb_errors, '${NAME:-a1/}', FILE_SEARCH('${GDL_TFS_NONE:-a1/}', /EXPAND_ENVIRONMENT), 'a1', verbose=verbose
SETENV, 'GDL_TFS_VALUE=*/'
TFS_CHECK, nb_errors, '$NAME is */, /TEST_DIRECTORY', $
           FILE_SEARCH('$GDL_TFS_VALUE', /EXPAND_ENVIRONMENT, /TEST_DIRECTORY), 'd', verbose=verbose
;
; the files of {x,y} in this order
TFS_CHECK, nb_errors, '{b.txt,a1}, /NOSORT', FILE_SEARCH('{b.txt,a1}', /NOSORT), ['b.txt','a1'], verbose=verbose
;
; FINDFILE lists a directory that is the only match, but not the only file here
CD, 'd'
FILE_MOVE, 'a1', '..'+PATH_SEP()+'a1_moved'
TFS_CHECK, nb_errors, 'FINDFILE()', FINDFILE(), 'sub', verbose=verbose
TFS_CHECK, nb_errors, 'FINDFILE(*)', FINDFILE('*'), 'a3', verbose=verbose
FILE_MOVE, '..'+PATH_SEP()+'a1_moved', 'a1'
CD, '..'
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH_VARIABLES', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; On Windows a leading tilde is literal in FILE_SEARCH by default (#2360).
;
pro TEST_FILE_SEARCH_WINDOWS, cumul_errors, home, test=test, verbose=verbose
;
nb_errors=0
old_home=GETENV('HOME')
SETENV, 'HOME='+home
;
FILE_MKDIR, './~', 'toto', /NOEXPAND_PATH
FILE_COPY, 'a1', './~/a1', /NOEXPAND_PATH
literal='~'+PATH_SEP()+'a1'
TFS_CHECK, nb_errors, 'tilde default', FILE_SEARCH('~/a1'), literal, verbose=verbose
TFS_CHECK, nb_errors, 'tilde off', FILE_SEARCH('~/a1', EXPAND_TILDE=0), literal, verbose=verbose
;
; /EXPAND_TILDE refuses ~user even if the directory exists.
TFS_CHECK, nb_errors, 'missing ~toto', TFS_TILDE_ERROR('~toto'), 1, verbose=verbose
FILE_MKDIR, './~toto', /NOEXPAND_PATH
TFS_CHECK, nb_errors, '~toto', FILE_SEARCH('~toto'), '~toto', verbose=verbose
TFS_CHECK, nb_errors, '~toto, EXPAND_TILDE=0', FILE_SEARCH('~toto', EXPAND_TILDE=0), '~toto', verbose=verbose
TFS_CHECK, nb_errors, '~toto, /EXPAND_TILDE', TFS_TILDE_ERROR('~toto'), 1, verbose=verbose
TFS_CHECK, nb_errors, '~toto/*, /EXPAND_TILDE', TFS_TILDE_ERROR('~toto/*'), 1, verbose=verbose
;
; CD, FILE_COPY and FILE_MOVE must use ~toto even when HOME\toto exists.
TFS_CREATE, ['c.txt','m.txt','n.txt']
FILE_COPY, 'c.txt', '~toto'
FILE_MOVE, 'm.txt', '~toto'
FILE_COPY, 'n.txt', '~toto', /NOEXPAND_PATH
CD, '~toto'
CD, current=here
CD, '..'
TFS_CHECK, nb_errors, 'CD ~toto', FILE_BASENAME(here), '~toto', verbose=verbose
TFS_CHECK, nb_errors, 'files in ~toto', FILE_SEARCH('~toto/*.txt'), $
           '~toto'+PATH_SEP()+['c.txt','m.txt','n.txt'], verbose=verbose
TFS_CHECK, nb_errors, 'FILE_MOVE removed source', FILE_TEST('m.txt'), 0, verbose=verbose
FILE_DELETE, ['./~','toto','./~toto','c.txt','n.txt'], /RECURSIVE, /NOEXPAND_PATH
;
SETENV, 'HOME=d'
TFS_CHECK, nb_errors, '$HOME/a1', FILE_SEARCH('$HOME/a1', /EXPAND_ENVIRONMENT), 'd'+PATH_SEP()+'a1', verbose=verbose
SETENV, 'HOME='+old_home
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH_WINDOWS', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; Returns 1 if a function is found with this directory in !PATH
;
function TFS_IN_PATH, directory, name
;
saved_path=!PATH
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   !PATH=saved_path
   return, 0
endif
!PATH=directory+PATH_SEP(/SEARCH_PATH)+saved_path
RESOLVE_ROUTINE, name, /IS_FUNCTION
!PATH=saved_path
return, 1
;
end
;
; ---------------------------------------
; Returns 1 if a routine refuses a name because of its user
;
function TFS_USER_ERROR, routine, p1, p2, function_call=function_call
;
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   return, STRPOS(!ERROR_STATE.MSG, 'Unknown user') GE 0
endif
if KEYWORD_SET(function_call) then begin
   if N_PARAMS() EQ 3 then result=CALL_FUNCTION(routine, p1, p2) else result=CALL_FUNCTION(routine, p1)
endif else begin
   if N_PARAMS() EQ 3 then CALL_PROCEDURE, routine, p1, p2 else CALL_PROCEDURE, routine, p1
endelse
return, 0
;
end
;
; ---------------------------------------
; On Unix a plain unknown ~user can be used in a test. A variable or a
; pattern requires expansion, even if the variable contains plain text.
; IDL 9.0 on Linux, probes 05 and 06 for #2360.
;
pro TEST_FILE_SEARCH_USER, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
name='~gdl_no_such_user'
new='~gdl_no_such_user_2'
; Do not attempt writes through a name that resolves to a real home.
if ~TFS_TILDE_ERROR(name) || ~TFS_TILDE_ERROR(new) then begin
   ERRORS_ADD, cumul_errors, 'Expected unknown users for '+name+' and '+new
   return
endif
;
FILE_MKDIR, './~', './'+name, /NOEXPAND_PATH
FILE_COPY, 'a1', './~/a1', /NOEXPAND_PATH
FILE_COPY, 'a1', './'+name+'/a1', /NOEXPAND_PATH
TFS_CREATE, 'c.txt'
all=FILE_SEARCH('.', '*', /MATCH_INITIAL_DOT)
;
; FILE_SEARCH: the wildcards and braces in '~name*' are part of the user
TFS_CHECK, nb_errors, '~/a1, EXPAND_TILDE=0', FILE_SEARCH('~/a1', EXPAND_TILDE=0), '~/a1', verbose=verbose
TFS_CHECK, nb_errors, '~name, EXPAND_TILDE=0', FILE_SEARCH(name, EXPAND_TILDE=0), name, verbose=verbose
TFS_CHECK, nb_errors, './~name', FILE_SEARCH('./'+name), name, verbose=verbose
TFS_CHECK, nb_errors, '\~name, /QUOTE', FILE_SEARCH('\'+name, /QUOTE), name, verbose=verbose
bad=[name, name+'/a1', name+'*', '~*', '~\a1', '~{gdl_no_such_user,root}']
for ii=0, N_ELEMENTS(bad)-1 do $
   TFS_CHECK, nb_errors, 'FILE_SEARCH '+bad[ii], TFS_TILDE_ERROR(bad[ii]), 1, verbose=verbose
;
; routines that open or change files
file=name+'/a1'
TFS_CHECK, nb_errors, 'FILE_LINES', TFS_USER_ERROR('FILE_LINES', file, /FUNCTION_CALL), 1, verbose=verbose
TFS_CHECK, nb_errors, 'FILE_SAME', TFS_USER_ERROR('FILE_SAME', file, 'a1', /FUNCTION_CALL), 1, verbose=verbose
TFS_CHECK, nb_errors, 'FILE_READLINK', TFS_USER_ERROR('FILE_READLINK', file, /FUNCTION_CALL), 1, verbose=verbose
one=['FILE_MKDIR', 'FILE_DELETE']
for ii=0, N_ELEMENTS(one)-1 do begin
   TFS_CHECK, nb_errors, one[ii]+' ~name/a1', TFS_USER_ERROR(one[ii], file), 1, verbose=verbose
   TFS_CHECK, nb_errors, one[ii]+' new ~name', TFS_USER_ERROR(one[ii], new), 1, verbose=verbose
endfor
two=['FILE_COPY', 'FILE_MOVE', 'FILE_LINK']
for ii=0, N_ELEMENTS(two)-1 do begin
   TFS_CHECK, nb_errors, two[ii]+' from ~name', TFS_USER_ERROR(two[ii], file, 'new.txt'), 1, verbose=verbose
   TFS_CHECK, nb_errors, two[ii]+' to ~name', TFS_USER_ERROR(two[ii], 'c.txt', name), 1, verbose=verbose
   TFS_CHECK, nb_errors, two[ii]+' to new ~name', TFS_USER_ERROR(two[ii], 'c.txt', new), 1, verbose=verbose
endfor
open=['OPENR', 'OPENW', 'OPENU']
for ii=0, N_ELEMENTS(open)-1 do begin
   GET_LUN, unit
   refused=TFS_USER_ERROR(open[ii], unit, file)
   FREE_LUN, unit
   TFS_CHECK, nb_errors, open[ii], refused, 1, verbose=verbose
endfor
;
; none of them has changed anything
TFS_CHECK, nb_errors, 'files after the errors', FILE_SEARCH('.', '*', /MATCH_INITIAL_DOT), all, verbose=verbose
;
; routines that use the name as it is
TFS_CHECK, nb_errors, 'FILE_TEST', FILE_TEST([file,new]), [1,0], verbose=verbose
TFS_CHECK, nb_errors, 'FILE_INFO', (FILE_INFO(name)).name, name, verbose=verbose
TFS_CHECK, nb_errors, 'EXPAND_PATH', EXPAND_PATH(name), name, verbose=verbose
TFS_CHECK, nb_errors, 'FILE_EXPAND_PATH', FILE_BASENAME(FILE_EXPAND_PATH(name)), name, verbose=verbose
CD, name
CD, current=here
CD, '..'
TFS_CHECK, nb_errors, 'CD', FILE_BASENAME(here), name, verbose=verbose
;
; ways to use the file itself
TFS_CREATE, ['m.txt','n.txt']
FILE_COPY, 'c.txt', name, /NOEXPAND_PATH
FILE_MOVE, 'm.txt', './'+name
FILE_COPY, 'n.txt', '\'+name
TFS_CHECK, nb_errors, 'files in ~name', FILE_BASENAME(FILE_SEARCH('./'+name+'/*')), $
           ['a1','c.txt','m.txt','n.txt'], verbose=verbose
;
; The spelling of the input selects full expansion.
saved_user=GETENV('GDL_TFS_USER')
SETENV, 'GDL_TFS_USER=a1'
patterns=['a?','a*','a[1]','a{1}','$GDL_TFS_USER','${GDL_TFS_USER}']
for ii=0, N_ELEMENTS(patterns)-1 do begin
   candidate=name+'/'+patterns[ii]
   foreach routine, ['FILE_INFO','FILE_TEST','EXPAND_PATH'] do $
      TFS_CHECK, nb_errors, routine+' '+candidate, TFS_USER_ERROR(routine, candidate, /FUNCTION_CALL), 1, verbose=verbose
endfor
TFS_CHECK, nb_errors, './~name/$VAR', FILE_TEST('./'+name+'/$GDL_TFS_USER'), 1, verbose=verbose
TFS_CHECK, nb_errors, 'literal ~name', FILE_TEST(file, /NOEXPAND_PATH), 1, verbose=verbose
TFS_CHECK, nb_errors, 'EXPAND_PATH ./~/lib', EXPAND_PATH('./~/lib'), '~/lib', verbose=verbose
; '~' is replaced after the variables
root=FILE_SEARCH('~root')
SETENV, 'GDL_TFS_USER=root'
TFS_CHECK, nb_errors, '~$USER', FILE_SEARCH('~$GDL_TFS_USER'), root, verbose=verbose
SETENV, 'GDL_TFS_USER=~root'
TFS_CHECK, nb_errors, '~root in a variable', FILE_SEARCH('$GDL_TFS_USER'), root, verbose=verbose
TFS_CHECK, nb_errors, 'FILE_INFO, ~root in a variable', (FILE_INFO('$GDL_TFS_USER')).name, $
           (FILE_INFO('~root')).name, verbose=verbose
SETENV, 'GDL_TFS_USER='+name
TFS_CHECK, nb_errors, '~name in a variable', TFS_TILDE_ERROR('$GDL_TFS_USER/a1'), 1, verbose=verbose
TFS_CHECK, nb_errors, 'FILE_COPY, ~name in a variable', TFS_USER_ERROR('FILE_COPY', 'c.txt', '$GDL_TFS_USER'), 1, verbose=verbose
SETENV, 'GDL_TFS_USER='+saved_user
;
FILE_DELETE, ['./~','./'+name,'c.txt','n.txt'], /RECURSIVE, /NOEXPAND_PATH
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH_USER', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; Names that cannot be used on Windows
;
pro TEST_FILE_SEARCH_UNIX, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
;
; IDL 9.0 on Linux, probe 06. Cleanup precedes the check for existence.
; Names that end in "." or "..": probe 07. Patterns: probe 08.
names=['d/../a1','./d/../a1','d/sub/../a1','d/sub/../../a1','./absent/../a1', $
       './.','d/.','./d/.','d/..','./d/..','./d/../','d/sub/..','./d/sub/../..']
expected=['d/../a1','a1','d/a1','d/../a1','a1','.','d','d','d/..','.','.','d','.']
for ii=0, N_ELEMENTS(names)-1 do begin
   TFS_CHECK, nb_errors, 'SEARCH '+names[ii], FILE_SEARCH(names[ii]), expected[ii], verbose=verbose
   TFS_CHECK, nb_errors, 'INFO '+names[ii], (FILE_INFO(names[ii])).name, expected[ii], verbose=verbose
   TFS_CHECK, nb_errors, 'EXPAND '+names[ii], EXPAND_PATH(names[ii]), expected[ii], verbose=verbose
endfor
;
; the same with a pattern: ./d*/.. goes away as text, whatever d* matches
names=['./d*/../a1','./zz*/../a1','d*/../a1','./d*/..','d*/..','d*/.','./d*/./sub']
expected=['a1','a1','d/../a1','.','d/..','d','d/sub']
for ii=0, N_ELEMENTS(names)-1 do $
   TFS_CHECK, nb_errors, 'SEARCH '+names[ii], FILE_SEARCH(names[ii]), expected[ii], verbose=verbose
; this comes before the braces: only one name is left (probe 09), or a part of the braces (probe 10)
TFS_CHECK, nb_errors, './{d,zz}/..', FILE_SEARCH('./{d,zz}/..'), '.', verbose=verbose
TFS_CHECK, nb_errors, './{d,zz}/../a1', FILE_SEARCH('./{d,zz}/../a1'), 'a1', verbose=verbose
TFS_CHECK, nb_errors, './{d,zz}/../{a2,a1}', FILE_SEARCH('./{d,zz}/../{a2,a1}'), ['a1','a2'], verbose=verbose
TFS_CHECK, nb_errors, './{a1,d/../a1}', FILE_SEARCH('./{a1,d/../a1}'), '', verbose=verbose
TFS_CHECK, nb_errors, './{d/sub,zz}/../a1', FILE_SEARCH('./{d/sub,zz}/../a1'), '', verbose=verbose
TFS_CHECK, nb_errors, './d/{..,sub}/a?', FILE_SEARCH('./d/{..,sub}/a?'), ['d/../a1','d/../a2','d/sub/a3'], verbose=verbose
TFS_CHECK, nb_errors, '{a1,a1}', FILE_SEARCH('{a1,a1}'), ['a1','a1'], verbose=verbose
TFS_CHECK, nb_errors, 'INFO ./zz*/../a1', (FILE_INFO('./zz*/../a1')).name, 'a1', verbose=verbose
;
; The two files contain their original relative names. Test the contents
; independently of the paths reported by FILE_INFO.
FILE_LINK, 'd/sub', 'link'
names=['link/../a1','./link/../a1','./lin*/../a1','./link/../a1']
expected=['d/a1','a1','a1','d/a1']
for ii=0, 3 do begin
   literal=ii EQ 3
   OPENR, lun, names[ii], /GET_LUN, NOEXPAND_PATH=literal
   text=''
   READF, lun, text
   FREE_LUN, lun
   TFS_CHECK, nb_errors, 'OPENR '+names[ii], text, expected[ii], verbose=verbose
   FILE_COPY, names[ii], 'check_copy', NOEXPAND_PATH=literal
   OPENR, lun, 'check_copy', /GET_LUN, /NOEXPAND_PATH
   READF, lun, text
   FREE_LUN, lun
   TFS_CHECK, nb_errors, 'FILE_COPY '+names[ii], text, expected[ii], verbose=verbose
   FILE_DELETE, 'check_copy'
endfor
TFS_CHECK, nb_errors, 'absolute link/../a1', FILE_EXPAND_PATH('link/../a1'), FILE_EXPAND_PATH('a1'), verbose=verbose
; Probes 13 and 14. With /FULLY_QUALIFY_PATH even the first step can be cancelled
; before matching. Only d has a3_test. Its a2 is a directory, while ./a2 is a file.
TFS_CREATE, 'd/a3_test'
FILE_MKDIR, 'd/a2'
TFS_CHECK, nb_errors, 'relative link/../a*', FILE_SEARCH('link/../a*', /TEST_REGULAR), $
           ['link/../a1','link/../a3_test'], verbose=verbose
for key=0, 1 do begin
   prefix=key ? 'missing/../' : 'link/../'
   TFS_CHECK, nb_errors, 'qualified '+prefix+'a*', FILE_SEARCH(prefix+'a*', /TEST_REGULAR, /FULLY_QUALIFY_PATH), $
              FILE_EXPAND_PATH(['a1','a2']), verbose=verbose
   TFS_CHECK, nb_errors, 'qualified '+prefix+'a2', FILE_SEARCH(prefix+'a2', /TEST_REGULAR, /FULLY_QUALIFY_PATH), $
              FILE_EXPAND_PATH('a2'), verbose=verbose
endfor
TFS_CHECK, nb_errors, 'qualified link/../a3_test', FILE_SEARCH('link/../a3_test', /FULLY_QUALIFY_PATH), '', verbose=verbose
FILE_DELETE, ['d/a2','d/a3_test']
FILE_DELETE, 'link'
;
; a backslash makes the next character an ordinary one (#2309)
TFS_CREATE, 'aXb'
OPENW, lun, 'a\*b', /GET_LUN & FREE_LUN, lun
TFS_CHECK, nb_errors, 'OPENW a\*b', FILE_TEST('a*b', /NOEXPAND_PATH), 1, verbose=verbose
TFS_CHECK, nb_errors, 'OPENW a\*b leaves aXb', FILE_LINES('aXb'), 1, verbose=verbose
FILE_DELETE, ['a*b', 'aXb'], /NOEXPAND_PATH
;
; '$' as an ordinary character. The braces of ${NAME} are still special, and {x} is x
OPENW, lun, '\$HOME', /GET_LUN & FREE_LUN, lun
TFS_CHECK, nb_errors, 'OPENW \$HOME', FILE_TEST('$HOME', /NOEXPAND_PATH), 1, verbose=verbose
FILE_DELETE, '$HOME', /NOEXPAND_PATH
names=['$GDL_TFS_NAME','${GDL_TFS_NAME}'] ; two files
TFS_CREATE, names, /NOEXPAND_PATH
for ii=0, 1 do TFS_CHECK, nb_errors, names[ii]+', EXPAND_ENVIRONMENT=0', $
   FILE_SEARCH(names[ii], EXPAND_ENVIRONMENT=0), names[0], verbose=verbose
FILE_DELETE, names, /NOEXPAND_PATH
;
; names starting with a dot
FILE_MKDIR, 'd/.hid'
TFS_CREATE, ['d/.h1','d/.hid/a4']
TFS_CHECK, nb_errors, 'without dot', FILE_SEARCH('d/*'), ['d/a1','d/sub'], verbose=verbose
TFS_CHECK, nb_errors, 'FINDFILE(d)', FINDFILE('d'), ['a1','sub'], verbose=verbose
TFS_CHECK, nb_errors, '.h*', FILE_SEARCH('d/.h*'), ['d/.h1','d/.hid'], verbose=verbose
TFS_CHECK, nb_errors, '.*', FILE_SEARCH('d/.*'), ['d/.','d/..','d/.h1','d/.hid'], verbose=verbose
TFS_CHECK, nb_errors, '/MATCH_INITIAL_DOT', FILE_SEARCH('d/*', /MATCH_INITIAL_DOT), $
           ['d/.h1','d/.hid','d/a1','d/sub'], verbose=verbose
TFS_CHECK, nb_errors, '/MATCH_ALL_INITIAL_DOT', FILE_SEARCH('d/*', /MATCH_ALL_INITIAL_DOT), $
           ['d/.','d/..','d/.h1','d/.hid','d/a1','d/sub'], verbose=verbose
; a recursive search enters hidden directories only with /MATCH_INITIAL_DOT
TFS_CHECK, nb_errors, 'recursive, hidden directory', FILE_SEARCH('d','a*'), ['d/a1','d/sub/a3'], verbose=verbose
TFS_CHECK, nb_errors, 'recursive, /MATCH_INITIAL_DOT', FILE_SEARCH('d','a*', /MATCH_INITIAL_DOT), $
           ['d/.hid/a4','d/a1','d/sub/a3'], verbose=verbose
;
; it does not enter links to directories, but the pattern can lead there
FILE_MKDIR, 'tree/a', 'other'
TFS_CREATE, ['tree/a/x.pro','other/y.pro']
FILE_LINK, '../other', 'tree/link'
both='tree/'+['a/x.pro','link/y.pro']
TFS_CHECK, nb_errors, 'recursive, *.pro with a link', FILE_SEARCH('tree','*.pro'), both[0], verbose=verbose
TFS_CHECK, nb_errors, 'recursive, */*.pro with a link', FILE_SEARCH('tree','*/*.pro'), both, verbose=verbose
TFS_CHECK, nb_errors, 'recursive, link/*.pro', FILE_SEARCH('tree','link/*.pro'), both[1], verbose=verbose
TFS_CHECK, nb_errors, 'tree/*/*.pro', FILE_SEARCH('tree/*/*.pro'), both, verbose=verbose
FILE_DELETE, ['tree','other'], /RECURSIVE
;
FILE_LINK, 'zz', 'dangling'
TFS_CHECK, nb_errors, '/TEST_SYMLINK', FILE_SEARCH('*', /TEST_SYMLINK), '', verbose=verbose
TFS_CHECK, nb_errors, '/TEST_DANGLING_SYMLINK', FILE_SEARCH('*', /TEST_DANGLING_SYMLINK), 'dangling', verbose=verbose
FILE_DELETE, 'dangling'
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH_UNIX', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only, all systems
;
pro TEST_FILE_SEARCH_GDL_NAMES, cumul_errors, home, test=test, verbose=verbose
;
nb_errors=0
;
; IDL ignores a new value of HOME
old_home=GETENV('HOME')
SETENV, 'HOME='+home
TFS_CHECK, nb_errors, '~', FILE_BASENAME(FILE_SEARCH('~/a1', /EXPAND_TILDE)), 'a1', verbose=verbose
; Both directories contain a1. Each lookup must use the current HOME.
SETENV, 'HOME='+home+PATH_SEP()+'d'
found=FILE_SEARCH('~/a1', /EXPAND_TILDE, COUNT=n)
TFS_CHECK, nb_errors, '~ after changing HOME', $
           LONG((n EQ 1) && FILE_SAME(found, 'd'+PATH_SEP()+'a1', /NOEXPAND_PATH)), 1, verbose=verbose
SETENV, 'HOME='+home
found=FILE_SEARCH('~/a1', /EXPAND_TILDE, COUNT=n)
TFS_CHECK, nb_errors, '~ after switching HOME back', $
           LONG((n EQ 1) && FILE_SAME(found, 'a1', /NOEXPAND_PATH)), 1, verbose=verbose
;
; A directory in !PATH: only a '~' at the start is special (IDL 9.0 on Linux, #2360)
FILE_MKDIR, ['tfs_lib','tfs_lib[1]'], /NOEXPAND_PATH
for ii=1, 4 do begin
   name='tfs_in_path'+STRTRIM(ii,2)
   OPENW, lun, 'tfs_lib'+(ii EQ 4 ? '[1]' : '')+PATH_SEP()+name+'.pro', /GET_LUN, /NOEXPAND_PATH
   PRINTF, lun, ['function '+name,'return, 1','end'], FORMAT='(A)'
   FREE_LUN, lun
endfor
saved_lib=GETENV('GDL_TFS_LIB')
SETENV, 'GDL_TFS_LIB='+home+PATH_SEP()+'tfs_lib'
TFS_CHECK, nb_errors, '!PATH, ~/tfs_lib', TFS_IN_PATH('~/tfs_lib', 'tfs_in_path1'), 1, verbose=verbose
TFS_CHECK, nb_errors, '!PATH, $NAME', TFS_IN_PATH('$GDL_TFS_LIB', 'tfs_in_path2'), 0, verbose=verbose
TFS_CHECK, nb_errors, '!PATH, tfs_l*', TFS_IN_PATH('tfs_l*', 'tfs_in_path3'), 0, verbose=verbose
TFS_CHECK, nb_errors, '!PATH, tfs_lib[1]', TFS_IN_PATH('tfs_lib[1]', 'tfs_in_path4'), 1, verbose=verbose
SETENV, 'GDL_TFS_LIB=~/d/../tfs_lib'
; A variable and a tilde can both supply an absolute directory.
TFS_CHECK, nb_errors, 'EXPAND_PATH ~/d/../tfs_lib', EXPAND_PATH('~/d/../tfs_lib'), home+PATH_SEP()+'tfs_lib', verbose=verbose
TFS_CHECK, nb_errors, 'EXPAND_PATH $NAME', EXPAND_PATH('$GDL_TFS_LIB'), home+PATH_SEP()+'tfs_lib', verbose=verbose
TFS_CHECK, nb_errors, 'EXPAND_PATH d/../tfs_lib', EXPAND_PATH('d/../tfs_lib'), $
           STRJOIN(['d','..','tfs_lib'], PATH_SEP()), verbose=verbose
SETENV, 'GDL_TFS_LIB='+saved_lib
; The first brace alternative does not change how the other one is cleaned.
TFS_CHECK, nb_errors, 'EXPAND_PATH {~missing,d}/../tfs_lib', EXPAND_PATH('{~missing,d}/../tfs_lib'), $
           STRJOIN(['d','..','tfs_lib'], PATH_SEP()), verbose=verbose
FILE_DELETE, ['tfs_lib','tfs_lib[1]'], /RECURSIVE, /NOEXPAND_PATH
;
if !version.os_family EQ 'Windows' then begin
   TFS_CHECK, nb_errors, '~\a1', FILE_BASENAME(FILE_SEARCH('~\a1', /EXPAND_TILDE)), 'a1', verbose=verbose
   profile=GETENV('USERPROFILE')
   SETENV, 'USERPROFILE='+home+PATH_SEP()+'d'
   SETENV, 'HOME='
   TFS_CHECK, nb_errors, '~ without HOME', FILE_SEARCH('~', /EXPAND_TILDE), home+PATH_SEP()+'d', verbose=verbose
   SETENV, 'USERPROFILE='+profile
endif
SETENV, 'HOME='+old_home
;
; ERROR= reports a bad name as well; IDL stops
OPENR, lun, '${GDL_TFS_NAME', /GET_LUN, error=error
TFS_CHECK, nb_errors, 'OPENR, ERROR=', error NE 0, 1, verbose=verbose
; IDL can open a literal file for a plain unknown user with ERROR=.
if !version.os_family NE 'Windows' then begin
   OPENR, lun, '~gdl_no_such_user/a1', /GET_LUN, error=error
   if error EQ 0 then FREE_LUN, lun
   TFS_CHECK, nb_errors, 'OPENR, ERROR=, unknown user', error NE 0, 1, verbose=verbose
endif
;
; the directories of .dlm files, also without /DLM; IDL 9.0 then looks for
; .pro and .sav files there (probe 09)
TFS_CHECK, nb_errors, 'EXPAND_PATH <IDL_DEFAULT_DLM>', EXPAND_PATH('<IDL_DEFAULT_DLM>'), $
           EXPAND_PATH('<IDL_DEFAULT_DLM>', /DLM, /ALL_DIRS), verbose=verbose
TFS_CHECK, nb_errors, 'EXPAND_PATH <IDL_DEFAULT_DLM> is not empty', EXPAND_PATH('<IDL_DEFAULT_DLM>') NE '', 1, verbose=verbose
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH_GDL_NAMES', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only, names that cannot be used on Windows
;
pro TEST_FILE_SEARCH_GDL_UNIX, cumul_errors, home, test=test, verbose=verbose
;
nb_errors=0
;
; On macOS GDL keeps the Unix defaults even on a case-insensitive volume.
; IDL documents different defaults for FILE_SEARCH and FILE_BASENAME there.
TFS_CHECK, nb_errors, 'A*', FILE_SEARCH('A*'), '', verbose=verbose
TFS_CHECK, nb_errors, '[A-B]*', FILE_SEARCH('[A-B]*'), '', verbose=verbose
TFS_CHECK, nb_errors, 'recursive A*', FILE_SEARCH('d','A*'), '', verbose=verbose
TFS_CHECK, nb_errors, 'recursive A*, /FOLD_CASE', FILE_SEARCH('d','A*', /FOLD_CASE), ['d/a1','d/sub/a3'], verbose=verbose
TFS_CHECK, nb_errors, 'FILE_INFO A*', (FILE_INFO('A*')).name, 'A*', verbose=verbose
TFS_CHECK, nb_errors, 'FILE_BASENAME x.PRO', FILE_BASENAME('x.PRO','.pro'), 'x.PRO', verbose=verbose
;
; A literal name with /FOLD_CASE returns all matching directory entries.
if FILE_TEST('A1', /NOEXPAND_PATH) then begin
   TFS_CHECK, nb_errors, 'A1 spelling', FILE_SEARCH('A1', /FOLD_CASE), 'a1', verbose=verbose
endif else begin
   TFS_CREATE, 'A1'
   TFS_CHECK, nb_errors, 'a1 both spellings', FILE_SEARCH('a1', /FOLD_CASE), ['A1','a1'], verbose=verbose
   FILE_DELETE, 'A1', /NOEXPAND_PATH
endelse
;
; Links that lead back to a directory: each directory is entered
; once on each way. IDL goes round 40 times, until the system refuses.
FILE_MKDIR, 'tree/a', 'tree/b'
TFS_CREATE, ['tree/a/x.pro','tree/b/y.pro']
FILE_LINK, '../b', 'tree/a/link'
FILE_LINK, '../a', 'tree/b/link'
TFS_CHECK, nb_errors, 'EXPAND_PATH with links', EXPAND_PATH('+tree', /ARRAY), $
           ['tree/a/link','tree/a','tree/b/link','tree/b'], verbose=verbose
FILE_DELETE, 'tree', /RECURSIVE
;
; the ':' in a variable does not separate directories; an error in IDL
TFS_CHECK, nb_errors, 'EXPAND_PATH ${NAME:-text}', EXPAND_PATH('x:${GDL_TFS_NONE:-y}:z', /ARRAY), $
           ['x','y','z'], verbose=verbose
;
; an escaped separator is a separator; IDL finds nothing
TFS_CHECK, nb_errors, 'a1\/, /QUOTE', FILE_SEARCH('a1\/', /QUOTE), 'a1', verbose=verbose
;
; The current directory has been removed: names that do not depend on it
; still work, and a new session starts there. Not tried in IDL.
FILE_MKDIR, 'tree/a', 'gone'
TFS_CREATE, 'tree/a/x.pro'
old_home=GETENV('HOME')
SETENV, 'HOME='+home
CD, 'gone'
FILE_DELETE, '~/gone'
TFS_CHECK, nb_errors, 'no directory, EXPAND_PATH', FILE_BASENAME(EXPAND_PATH('+~/tree')), 'a', verbose=verbose
TFS_CHECK, nb_errors, 'no directory, FILE_EXPAND_PATH', FILE_BASENAME(FILE_EXPAND_PATH(home+'/a1')), 'a1', verbose=verbose
TFS_CHECK, nb_errors, 'no directory, FILE_SEARCH', $
           FILE_BASENAME(FILE_SEARCH('~/a1', /EXPAND_TILDE, /FULLY_QUALIFY_PATH)), 'a1', verbose=verbose
FILE_COPY, '~/tree', '~/copy', /RECURSIVE
TFS_CHECK, nb_errors, 'no directory, FILE_COPY', FILE_TEST('~/copy/a/x.pro'), 1, verbose=verbose
program=GETENV('GDL_BUILD_EXECUTABLE')
if program NE '' then begin
   SPAWN, [program,'-quiet','-e','print, 42'], output, errors, /NOSHELL
   TFS_CHECK, nb_errors, 'no directory, new session', MAX(STRTRIM(output, 2) EQ '42'), 1, verbose=verbose
endif
CD, '~'
SETENV, 'HOME='+old_home
FILE_DELETE, ['tree','copy'], /RECURSIVE
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH_GDL_UNIX', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
;
pro TEST_FILE_SEARCH, help=help, test=test, no_exit=no_exit, verbose=verbose
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_FILE_SEARCH, help=help, test=test, no_exit=no_exit, verbose=verbose'
   return
endif
;
cumul_errors=0
is_unix=!version.os_family NE 'Windows'
SETENV, 'GDL_TFS_NONE=' ; the user may have it
;
dir=DIRECTORY_FOR_TESTSUITE()
FILE_MKDIR, FILEPATH('sub', ROOT=dir, SUBDIR='d'), /NOEXPAND_PATH
CD, current=old_dir
CD_FOR_TESTSUITE, dir
; routines not compiled yet are in the first directory
old_path=!PATH
!PATH=old_dir+PATH_SEP(/SEARCH_PATH)+!PATH
CD, current=dir
TFS_CREATE, ['a1','a2','b.txt','d'+PATH_SEP()+'a1',FILEPATH('a3', ROOT='d', SUBDIR='sub')]
;
TEST_FILE_SEARCH_PATTERNS, cumul_errors, test=test, verbose=verbose
TEST_FILE_SEARCH_EXPAND_PATH, cumul_errors, test=test, verbose=verbose
TEST_FILE_SEARCH_VARIABLES, cumul_errors, test=test, verbose=verbose
if is_unix then begin
   TEST_FILE_SEARCH_USER, cumul_errors, test=test, verbose=verbose
   TEST_FILE_SEARCH_UNIX, cumul_errors, test=test, verbose=verbose
endif else TEST_FILE_SEARCH_WINDOWS, cumul_errors, dir, test=test, verbose=verbose
;
; IDL gives something else, or was not tried
DEFSYSV, '!GDL', exists=is_gdl
if is_gdl then begin
   TEST_FILE_SEARCH_GDL_NAMES, cumul_errors, dir, test=test, verbose=verbose
   if is_unix then TEST_FILE_SEARCH_GDL_UNIX, cumul_errors, dir, test=test, verbose=verbose
endif
;
!PATH=old_path
CD_FOR_TESTSUITE, old_dir
FILE_DELETE, dir, /RECURSIVE, /NOEXPAND_PATH
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_SEARCH', cumul_errors
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
if KEYWORD_SET(test) then STOP
;
end
