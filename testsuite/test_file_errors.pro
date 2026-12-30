;
; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; under GNU GPL 2 or later
;
; Testing what FILE_COPY, FILE_MOVE, FILE_LINK, FILE_DELETE and
; FILE_MKDIR refuse to do, and that they do not damage files then.
; Also copying and moving directories with links.
;
; The procedures TEST_FILE_ERRORS_GDL_* are for GDL only: IDL does
; something else there, or we do not know what it does.
;
; ---------------------------------------
; Modifications history :
;
; - 2026 : dasergatskov : initial version (#1447, #2136)
; - 2026 : dasergatskov : content of the files after an error, links to
;   relative names, moves to another file system, links in the
;   directory to copy to, protected directories
; - 2026 : dasergatskov : hard links and links to other files to copy;
;   all checks for GDL only are together
; - 2026 : dasergatskov : FILE_DELETE refuses the root directory
; - 2026 : dasergatskov : a file that cannot be read,
;   date and mode of a copy
; - 2026 : dasergatskov : moving a link to the directory
;   that it points to
; - 2026 : dasergatskov : protect a final parent step and test quoted copy sources
;
; ---------------------------------------
;
; returns 1 if the command fails
;
function TFE_FAILS, command, p1, p2, _extra=extra
;
CATCH, error_status
if error_status NE 0 then begin
   CATCH, /cancel
   return, 1
endif
if N_PARAMS() EQ 3 then CALL_PROCEDURE, command, p1, p2, _extra=extra $
else CALL_PROCEDURE, command, p1, _extra=extra
return, 0
;
end
;
pro TFE_CREATE, name, nb_lines
OPENW, lun, name, /GET_LUN
for ii=1, nb_lines do PRINTF, lun, ii
FREE_LUN, lun
end
;
; ---------------------------------------
;
pro TEST_FILE_ERRORS_TRANSFER, cumul_errors, test=test
;
nb_errors=0
;
; FILE_COPY takes its source like FILE_SEARCH without /QUOTE (IDL 9.0 Linux).
if !version.os_family EQ 'unix' then begin
   OPENW, lun, 'x[1]', /GET_LUN, /NOEXPAND_PATH
   FREE_LUN, lun
   if ~TFE_FAILS('FILE_COPY', 'x\[1\]', 'quoted_copy') then ERRORS_ADD, nb_errors, 'FILE_COPY : quoted source'
   FILE_COPY, 'x[1]', 'quoted_copy', /NOEXPAND_PATH
   FILE_DELETE, ['x[1]','quoted_copy'], /NOEXPAND_PATH
endif
;
commands=['FILE_COPY','FILE_MOVE']
if !version.os_family NE 'Windows' then commands=[commands,'FILE_LINK']
for ii=0, N_ELEMENTS(commands)-1 do begin
   command=commands[ii]
   TFE_CREATE, 'one', 1
   TFE_CREATE, 'two', 2
   if ~TFE_FAILS(command, 'one', 'two') then ERRORS_ADD, nb_errors, command+' : destination exists'
   if ~TFE_FAILS(command, 'one', 'one') then ERRORS_ADD, nb_errors, command+' : same file'
   if ~TFE_FAILS(command, 'one', 'zz/one') then ERRORS_ADD, nb_errors, command+' : no such directory'
   if ~TFE_FAILS(command, ['one','two'], 'zz') then ERRORS_ADD, nb_errors, command+' : two files to one'
   if command NE 'FILE_LINK' then $
      if ~TFE_FAILS(command, 'zz*', 'dir') then ERRORS_ADD, nb_errors, command+' : no match'
   if ~ARRAY_EQUAL(FILE_LINES(['one','two']), [1,2]) then ERRORS_ADD, nb_errors, command+' : damaged files'
   if FILE_TEST('zz') then ERRORS_ADD, nb_errors, command+' : created a file'
   ;
   ; in a directory the file keeps its name
   if TFE_FAILS(command, FILE_EXPAND_PATH('one'), 'dir', /NOEXPAND_PATH) then $
      ERRORS_ADD, nb_errors, command+' : to a directory'
   if FILE_TEST('dir/one') NE 1 then ERRORS_ADD, nb_errors, command+' : name in a directory'
   FILE_DELETE, 'dir/one', /ALLOW_NONEXISTENT
endfor
;
if ~TFE_FAILS('FILE_COPY', 'dir', 'dir2') then ERRORS_ADD, nb_errors, 'FILE_COPY : directory without /RECURSIVE'
if ~TFE_FAILS('FILE_MOVE', 'dir', 'dir/sub') || ~FILE_TEST('dir') then $
   ERRORS_ADD, nb_errors, 'FILE_MOVE : directory into itself'
FILE_DELETE, ['two','dir2'], /ALLOW_NONEXISTENT, /RECURSIVE
;
; a link contains the name, without "./": it starts at the directory of the link
if !version.os_family NE 'Windows' then begin
   names=['../one','one','./one']
   expected=['../one','one','one']
   for ii=0, N_ELEMENTS(names)-1 do begin
      if TFE_FAILS('FILE_LINK', names[ii], 'dir') then ERRORS_ADD, nb_errors, 'FILE_LINK : '+names[ii]
      if FILE_READLINK('dir/one') NE expected[ii] then ERRORS_ADD, nb_errors, 'FILE_LINK : name '+names[ii]
      if FILE_TEST('dir/one') NE (ii EQ 0) then ERRORS_ADD, nb_errors, 'FILE_LINK : file '+names[ii]
      FILE_DELETE, 'dir/one'
   endfor
endif
FILE_DELETE, 'one', /ALLOW_NONEXISTENT
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_TRANSFER', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
;
pro TEST_FILE_ERRORS_DELETE, cumul_errors, test=test
;
nb_errors=0
;
if ~TFE_FAILS('FILE_DELETE', 'zz') then ERRORS_ADD, nb_errors, 'FILE_DELETE : no such file'
if TFE_FAILS('FILE_DELETE', 'zz', /ALLOW_NONEXISTENT) then ERRORS_ADD, nb_errors, 'FILE_DELETE, /ALLOW_NONEXISTENT'
if TFE_FAILS('FILE_DELETE', 'zz', /QUIET) then ERRORS_ADD, nb_errors, 'FILE_DELETE, /QUIET'
;
TFE_CREATE, 'dir/one', 1
; without expansion only a directory can have a separator at the end
if ~TFE_FAILS('FILE_DELETE', 'dir/one/', /NOEXPAND_PATH) then ERRORS_ADD, nb_errors, 'FILE_DELETE : dir/one/'
if ~FILE_TEST('dir/one') then ERRORS_ADD, nb_errors, 'FILE_DELETE : deleted dir/one/'
; with expansion the separator is removed
TFE_CREATE, 'dir/two', 2
if TFE_FAILS('FILE_DELETE', 'dir/two/') || FILE_TEST('dir/two') then ERRORS_ADD, nb_errors, 'FILE_DELETE : dir/two/'
if ~TFE_FAILS('FILE_DELETE', 'dir') then ERRORS_ADD, nb_errors, 'FILE_DELETE : directory not empty'
if ~TFE_FAILS('FILE_MKDIR', 'dir/one') then ERRORS_ADD, nb_errors, 'FILE_MKDIR : file exists'
;
; deleting a link leaves the file or directory it points to alone
if !version.os_family NE 'Windows' then begin
   names=['link','link/','link/.']
   for ii=0, N_ELEMENTS(names)-1 do begin
      FILE_LINK, 'dir', 'link'
      if TFE_FAILS('FILE_DELETE', names[ii], /RECURSIVE) then ERRORS_ADD, nb_errors, 'FILE_DELETE : '+names[ii]
      if ~FILE_TEST('dir/one') then ERRORS_ADD, nb_errors, 'FILE_DELETE : followed '+names[ii]
      if (FILE_INFO('link')).exists then ERRORS_ADD, nb_errors, 'FILE_DELETE : link remains '+names[ii]
      FILE_DELETE, 'link', /ALLOW_NONEXISTENT
   endfor
   ;
   FILE_LINK, 'zz', 'link'
   if TFE_FAILS('FILE_DELETE', 'link') || (FILE_INFO('link')).exists then ERRORS_ADD, nb_errors, 'FILE_DELETE : dangling link'
endif
FILE_DELETE, 'dir/one'
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_DELETE', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; A copy that fails must not damage the old file
;
pro TEST_FILE_ERRORS_OVERWRITE, cumul_errors, test=test
;
nb_errors=0
;
TFE_CREATE, 'saved', 3
FILE_LINK, 'zz', 'dangling'
if ~TFE_FAILS('FILE_COPY', 'dangling', 'saved', /OVERWRITE, /FORCE) then ERRORS_ADD, nb_errors, 'FILE_COPY : dangling link'
FILE_CHMOD, 'saved', '444'o
if ~TFE_FAILS('FILE_COPY', 'dangling', 'saved', /OVERWRITE, /FORCE) then ERRORS_ADD, nb_errors, 'FILE_COPY : dangling link, protected'
if ~FILE_TEST('saved') || (FILE_LINES('saved') NE 3) then ERRORS_ADD, nb_errors, 'FILE_COPY : old file is lost'
;
; a protected file is replaced
TFE_CREATE, 'one', 1
if TFE_FAILS('FILE_COPY', 'one', 'saved', /OVERWRITE, /FORCE) || (FILE_LINES('saved') NE 1) then $
   ERRORS_ADD, nb_errors, 'FILE_COPY, /FORCE : protected file'
; and nothing else remains
if ~ARRAY_EQUAL(FILE_SEARCH('*', /MATCH_INITIAL_DOT), ['dangling','dir','one','saved']) then $
   ERRORS_ADD, nb_errors, 'FILE_COPY : temporary files'
FILE_DELETE, 'dangling', 'saved'
;
; a link given as the destination stands for the file that it points to
TFE_CREATE, 'two', 2
FILE_LINK, 'two', 'link'
if TFE_FAILS('FILE_COPY', 'one', 'link', /OVERWRITE, /FORCE) then ERRORS_ADD, nb_errors, 'FILE_COPY : to a link'
if FILE_LINES('two') NE 1 then ERRORS_ADD, nb_errors, 'FILE_COPY : file of a link'
if FILE_READLINK('link', /ALLOW_NONSYMLINK) NE 'two' then ERRORS_ADD, nb_errors, 'FILE_COPY : link is lost'
FILE_DELETE, 'link', 'two'
;
; dir/one is a link to the file to copy
FILE_LINK, '../one', 'dir/one'
if ~TFE_FAILS('FILE_COPY', 'one', 'dir', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_COPY : link to the same file'
if TFE_FAILS('FILE_COPY', 'one', 'dir', /OVERWRITE, /ALLOW_SAME) then ERRORS_ADD, nb_errors, 'FILE_COPY, /ALLOW_SAME : link'
if FILE_LINES('one') NE 1 then ERRORS_ADD, nb_errors, 'FILE_COPY : file with a link is lost'
FILE_DELETE, 'dir/one', 'one'
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_OVERWRITE', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; A directory with links in it, for the tests that follow
;
pro TFE_CREATE_TREE
FILE_MKDIR, 'tree/sub'
TFE_CREATE, 'tree/one', 1
TFE_CREATE, 'tree/sub/two', 2
FILE_LINK, 'one', 'tree/link'
FILE_LINK, 'sub', 'tree/sublink'
end
;
; ---------------------------------------
; Copying and moving a directory with links in it
;
pro TEST_FILE_ERRORS_TREE, cumul_errors, test=test
;
nb_errors=0
;
TFE_CREATE_TREE
FILE_MKDIR, 'copy'
names=['one','sub/two','link','sublink/two']
;
FILE_COPY, 'tree', 'copy', /RECURSIVE, /COPY_SYMLINK
if ~ARRAY_EQUAL(FILE_LINES('copy/tree/'+names), [1,2,1,2]) then ERRORS_ADD, nb_errors, 'FILE_COPY, /RECURSIVE : files'
if ~ARRAY_EQUAL(FILE_READLINK('copy/tree/'+['link','sublink']), ['one','sub']) then $
   ERRORS_ADD, nb_errors, 'FILE_COPY, /COPY_SYMLINK : links'
if (FILE_INFO('copy/tree/one')).mode NE (FILE_INFO('tree/one')).mode then ERRORS_ADD, nb_errors, 'FILE_COPY : mode'
;
FILE_MOVE, 'copy/tree', 'moved'
if FILE_TEST('copy/tree') then ERRORS_ADD, nb_errors, 'FILE_MOVE : source remains'
if ~ARRAY_EQUAL(FILE_LINES('moved/'+names), [1,2,1,2]) then ERRORS_ADD, nb_errors, 'FILE_MOVE : files'
FILE_DELETE, ['tree','copy','moved'], /RECURSIVE
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_TREE', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only: changing the case of a name, also on a case-insensitive
; file system. Check the actual directory entries with a wildcard.
;
pro TEST_FILE_ERRORS_GDL_CASE, cumul_errors, has_links, test=test
;
nb_errors=0
FILE_MKDIR, 'case/sub'
TFE_CREATE, 'case/sub/two', 2
TFE_CREATE, 'case/one', 1
if ~TFE_FAILS('FILE_MOVE', 'case/sub', 'case/SUB', /REQUIRE_DIRECTORY) then $
   ERRORS_ADD, nb_errors, 'FILE_MOVE : /REQUIRE_DIRECTORY permits a rename'
if FILE_TEST('case/ONE') then begin
   if ~TFE_FAILS('FILE_COPY', 'case/one', 'case/ONE', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_COPY : same file'
endif
if TFE_FAILS('FILE_MOVE', 'case/one', 'case/ONE') then ERRORS_ADD, nb_errors, 'FILE_MOVE : one to ONE'
if TFE_FAILS('FILE_MOVE', 'case/sub', 'case/SUB') then ERRORS_ADD, nb_errors, 'FILE_MOVE : sub to SUB'
if ~ARRAY_EQUAL(FILE_BASENAME(FILE_SEARCH('case/*')), ['ONE','SUB']) then ERRORS_ADD, nb_errors, 'FILE_MOVE : spelling'
if ~ARRAY_EQUAL(FILE_LINES(['case/ONE','case/SUB/two']), [1,2]) then ERRORS_ADD, nb_errors, 'FILE_MOVE : contents'
;
if TFE_FAILS('FILE_MOVE', ['case/ONE','case/SUB'], ['case/one','case/sub'], /NOEXPAND_PATH) then $
   ERRORS_ADD, nb_errors, 'FILE_MOVE : paired names'
if ~ARRAY_EQUAL(FILE_BASENAME(FILE_SEARCH('case/*')), ['one','sub']) then ERRORS_ADD, nb_errors, 'FILE_MOVE : paired spelling'
;
if has_links then begin
   FILE_LINK, 'case/one', 'case/hard', /HARDLINK
   if ~TFE_FAILS('FILE_MOVE', 'case/one', 'case/hard', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_MOVE : two hard links'
   FILE_LINK, 'missing', 'case/link'
   if TFE_FAILS('FILE_MOVE', 'case/link', 'case/LINK') then ERRORS_ADD, nb_errors, 'FILE_MOVE : dangling link'
   if TFE_FAILS('FILE_MOVE', 'case/one', 'case/ONE') then ERRORS_ADD, nb_errors, 'FILE_MOVE : one of two hard links'
   if ~ARRAY_EQUAL(FILE_BASENAME(FILE_SEARCH('case/*')), ['LINK','ONE','hard','sub']) then $
      ERRORS_ADD, nb_errors, 'FILE_MOVE : spelling of links'
   if FILE_READLINK('case/LINK') NE 'missing' then ERRORS_ADD, nb_errors, 'FILE_MOVE : link target'
   ; On some systems the symbolic link itself can have two names. FILE_LINK cannot
   ; do this on macOS, where link() follows the link.
   FILE_LINK, 'sub', 'case/sym'
   SPAWN, 'ln -P case/sym case/second', output, errors, EXIT_STATUS=status
   if status EQ 0 then begin
      if TFE_FAILS('FILE_MOVE', 'case/sym', 'case/SYM') then ERRORS_ADD, nb_errors, 'FILE_MOVE : linked symlink'
      if ~ARRAY_EQUAL(FILE_BASENAME(FILE_SEARCH('case/*')), ['LINK','ONE','SYM','hard','second','sub']) then $
         ERRORS_ADD, nb_errors, 'FILE_MOVE : spelling of symlink with two names'
      if ~FILE_TEST('case/SYM/two') || ~FILE_TEST('case/second/two') then $
         ERRORS_ADD, nb_errors, 'FILE_MOVE : target of symlink with two names'
   endif else MESSAGE, /continue, 'Cannot give a symbolic link two names, not tested'
endif else begin
   ; A junction names a directory, but changing just its case renames the junction.
   SPAWN, 'mklink /J case\junction case\sub', output, errors, /HIDE, EXIT_STATUS=status
   if status EQ 0 then begin
      if TFE_FAILS('FILE_MOVE', 'case/junction', 'case/JUNCTION') then ERRORS_ADD, nb_errors, 'FILE_MOVE : junction'
      if ~ARRAY_EQUAL(FILE_BASENAME(FILE_SEARCH('case/*')), ['JUNCTION','one','sub']) then $
         ERRORS_ADD, nb_errors, 'FILE_MOVE : spelling of junction'
      if ~FILE_TEST('case/JUNCTION/two') then ERRORS_ADD, nb_errors, 'FILE_MOVE : target of junction'
   endif else MESSAGE, /continue, 'Cannot create a junction, not tested'
endelse
FILE_DELETE, 'case', /RECURSIVE
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_GDL_CASE', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only: a read error (not tried in IDL), and what a copy gets from
; its source: the mode, but not the date, as in IDL.
;
pro TEST_FILE_ERRORS_GDL_COPY, cumul_errors, test=test
;
nb_errors=0
;
; on Linux: this file exists, but reading it is an error
if FILE_TEST('/proc/self/mem') then begin
   if ~TFE_FAILS('FILE_COPY', '/proc/self/mem', 'copy') then ERRORS_ADD, nb_errors, 'FILE_COPY : read error'
   FILE_DELETE, 'copy', /ALLOW_NONEXISTENT
endif
;
; the mode, also of a file that cannot be written; the date is new
FILE_COPY, FILE_WHICH('dist.pro'), 'one'
if (FILE_INFO('one')).mtime LE (FILE_INFO(FILE_WHICH('dist.pro'))).mtime then ERRORS_ADD, nb_errors, 'FILE_COPY : date'
FILE_CHMOD, 'one', '444'o
FILE_COPY, 'one', 'copy'
one=FILE_INFO('one')
copy=FILE_INFO('copy')
if copy.mode NE one.mode then ERRORS_ADD, nb_errors, 'FILE_COPY : mode of a protected file'
FILE_CHMOD, ['one','copy'], '644'o
FILE_DELETE, ['one','copy']
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_GDL_COPY', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only: a directory into itself, "." and ".." as the directory to
; copy, and as one to remove. A directory into itself was not tried in IDL.
;
pro TEST_FILE_ERRORS_GDL_ITSELF, cumul_errors, test=test
;
nb_errors=0
;
if ~TFE_FAILS('FILE_COPY', 'dir', 'dir/sub', /RECURSIVE) || FILE_TEST('dir/sub') then $
   ERRORS_ADD, nb_errors, 'FILE_COPY : directory into itself'
if ~TFE_FAILS('FILE_COPY', '.', 'backup', /RECURSIVE) || FILE_TEST('backup') then $
   ERRORS_ADD, nb_errors, 'FILE_COPY : current directory into itself'
;
; Cleaning parents must never turn a final .. into a directory to remove.
; IDL removes or moves kept/ here (probe 08).
FILE_MKDIR, 'kept/sub'
if ~TFE_FAILS('FILE_DELETE', 'kept/sub/../.', /RECURSIVE) then ERRORS_ADD, nb_errors, 'FILE_DELETE : final ..'
if ~TFE_FAILS('FILE_MOVE', 'kept/sub/..', 'moved') then ERRORS_ADD, nb_errors, 'FILE_MOVE : final ..'
if ~FILE_TEST('kept/sub', /DIRECTORY) then ERRORS_ADD, nb_errors, 'parent directory lost'
FILE_DELETE, 'kept', /RECURSIVE, /ALLOW_NONEXISTENT
;
; tree/sub/.. is tree. The name tree/.. stays, and its files go to copy/. In IDL they
; go to copy/.. (probe 08), outside of the destination.
FILE_MKDIR, ['work/tree/sub','copy']
TFE_CREATE, 'work/two', 2
TFE_CREATE, 'work/tree/two', 1
CD, 'work'
FILE_COPY, 'tree/sub/..', '../copy', /RECURSIVE
if FILE_TEST('../copy/two') || ~FILE_TEST('../copy/tree/two') then ERRORS_ADD, nb_errors, 'FILE_COPY : tree/sub/..'
FILE_COPY, 'tree/..', '../copy', /RECURSIVE, /OVERWRITE
CD, '..'
if ~FILE_TEST('copy/two') then ERRORS_ADD, nb_errors, 'FILE_COPY : tree/..' $
else if FILE_LINES('copy/two') NE 2 then ERRORS_ADD, nb_errors, 'FILE_COPY : files of tree/..'
FILE_DELETE, ['work','copy'], /RECURSIVE
;
; tree/link/.. is tree too, not the parent of the directory that the link points to (IDL 9.0 on Linux, probe 07)
if !version.os_family NE 'Windows' then begin
   FILE_MKDIR, ['tree/sub','other/deep','other/sub']
   TFE_CREATE, 'tree/two', 1
   TFE_CREATE, 'other/two', 2
   FILE_LINK, '../other/deep', 'tree/link'
   names=['tree/link/..','./tree/link/..','./tree/link/../sub/..']
   for ii=0, N_ELEMENTS(names)-1 do begin
      FILE_COPY, names[ii], 'copy', /RECURSIVE
      if FILE_LINES('copy/two') NE 1 then ERRORS_ADD, nb_errors, 'FILE_COPY : '+names[ii]
      FILE_DELETE, 'copy', /RECURSIVE
   endfor
   ; FILE_LINK follows the same rule (probe 08)
   FILE_LINK, 'tree/link/..', 'new'
   if FILE_READLINK('new') NE 'tree' then ERRORS_ADD, nb_errors, 'FILE_LINK : tree/link/..'
   FILE_DELETE, ['new','tree','other'], /RECURSIVE
endif
;
; copy/tree gets the files of tree, and copy/tree/tree is the source
FILE_MKDIR, 'copy/tree/tree/tree'
TFE_CREATE, 'copy/tree/tree/one', 1
TFE_CREATE, 'copy/tree/tree/tree/one', 2
if ~TFE_FAILS('FILE_COPY', 'copy/tree/tree', 'copy', /RECURSIVE, /OVERWRITE) then $
   ERRORS_ADD, nb_errors, 'FILE_COPY : source in the destination'
if FILE_LINES('copy/tree/tree/one') NE 1 then ERRORS_ADD, nb_errors, 'FILE_COPY : source is changed'
FILE_DELETE, 'copy', /RECURSIVE
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_GDL_ITSELF', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; Names of links, as in IDL (probes 08 and 09).
;
pro TEST_FILE_ERRORS_GDL_LINK_NAMES, cumul_errors, test=test
;
nb_errors=0
;
if ~TFE_FAILS('FILE_LINK', 'zz*', 'dir') then ERRORS_ADD, nb_errors, 'FILE_LINK : no match'
;
; without expansion a link contains the name as given, also with "./" and
; a separator at the end: a file that has the same name in the current
; directory does not matter
TFE_CREATE, 'one', 1
names=['./one','../dir/','one/']
for ii=0, N_ELEMENTS(names)-1 do begin
   if TFE_FAILS('FILE_LINK', names[ii], 'dir/link', /NOEXPAND_PATH) then ERRORS_ADD, nb_errors, 'FILE_LINK : '+names[ii]
   if FILE_READLINK('dir/link') NE names[ii] then ERRORS_ADD, nb_errors, 'FILE_LINK : name as given '+names[ii]
   FILE_DELETE, 'dir/link'
endfor
;
; without expansion "link/" is a directory to copy, also with /COPY_SYMLINK (probe 09)
TFE_CREATE, 'dir/two', 2
FILE_LINK, 'dir', 'link'
FILE_COPY, ['link','link/'], ['as_link','as_dir'], /RECURSIVE, /COPY_SYMLINK, /NOEXPAND_PATH
if FILE_READLINK('as_link', /ALLOW_NONSYMLINK) NE 'dir' then ERRORS_ADD, nb_errors, 'FILE_COPY : link'
if FILE_TEST('as_dir', /SYMLINK) || ~FILE_TEST('as_dir/two') then ERRORS_ADD, nb_errors, 'FILE_COPY : link/'
FILE_DELETE, ['link','as_link','as_dir','dir/two'], /RECURSIVE
;
; without expansion "link/" and "link/." are not the link, and refused
TFE_CREATE, 'dir/one', 1
names=['link','link/','link/.']
for ii=0, N_ELEMENTS(names)-1 do begin
   refused=ii GE 1
   FILE_LINK, 'dir', 'link'
   if TFE_FAILS('FILE_DELETE', names[ii], /RECURSIVE, /NOEXPAND_PATH) NE refused then $
      ERRORS_ADD, nb_errors, 'FILE_DELETE, /NOEXPAND_PATH : '+names[ii]
   if (FILE_INFO('link')).exists NE refused then ERRORS_ADD, nb_errors, 'FILE_DELETE, /NOEXPAND_PATH : link '+names[ii]
   if ~FILE_TEST('dir/one') then ERRORS_ADD, nb_errors, 'FILE_DELETE, /NOEXPAND_PATH : followed '+names[ii]
   FILE_DELETE, 'link', /ALLOW_NONEXISTENT
endfor
FILE_DELETE, 'one', 'dir/one'
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_GDL_LINK_NAMES', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only: FILE_DELETE refuses the root directory before it removes
; anything. Not tried in IDL.
;
; Do not use /RECURSIVE here! Without it nothing is lost if FILE_DELETE
; does not refuse: the system does not remove a directory with files.
; The message shows which of the two it was.
;
pro TEST_FILE_ERRORS_GDL_ROOT, cumul_errors, has_links, test=test
;
nb_errors=0
;
; the names must not depend on variables of the user
SETENV, 'TFE_EMPTY='
names=['/','///','$TFE_EMPTY/','$TFE_EMPTY/.']
if GETENV('TFE_NOT_SET') EQ '' then names=[names,'$TFE_NOT_SET/']
for ii=0, N_ELEMENTS(names)-1 do for noexpand=0, (ii LT 2) do begin
   if ~TFE_FAILS('FILE_DELETE', names[ii], NOEXPAND_PATH=noexpand) || $
      (STRPOS(!ERROR_STATE.MSG, 'root directory') LT 0) then ERRORS_ADD, nb_errors, 'FILE_DELETE : not refused '+names[ii]
endfor
;
; a link to it is not the root directory
if has_links then begin
   names=['link','link/','link/.']
   for ii=0, N_ELEMENTS(names)-1 do begin
      FILE_LINK, '/', 'link'
      if TFE_FAILS('FILE_DELETE', names[ii]) || (FILE_INFO('link')).exists then $
         ERRORS_ADD, nb_errors, 'FILE_DELETE : link to the root directory '+names[ii]
      FILE_DELETE, 'link', /ALLOW_NONEXISTENT
   endfor
endif
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_GDL_ROOT', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only: a file in the directory to copy to may be a link, or have
; other names. A copy replaces it, and does not write to a file that
; may be elsewhere, or be the next one to copy. IDL does: from/one is
; written to from/two, and then copied to to/two.
;
pro TEST_FILE_ERRORS_GDL_SHARED, cumul_errors, test=test
;
nb_errors=0
;
; to/one or to/from/one is the same file as from/two
for hard=0, 1 do for ii=0, 3 do begin
   what=(hard ? 'hard link' : 'link')+', '+(['wildcard','array','one file','directory'])[ii]
   FILE_MKDIR, 'from', 'to/from'
   TFE_CREATE, 'from/one', 1
   TFE_CREATE, 'from/two', 2
   to=ii EQ 3 ? 'to/from/' : 'to/'
   if hard then FILE_LINK, 'from/two', to+'one', /HARDLINK $
   else FILE_LINK, (ii EQ 3 ? '../../' : '../')+'from/two', to+'one'
   ;
   if ~TFE_FAILS('FILE_COPY', 'from/one', FILE_DIRNAME(to+'one')) then ERRORS_ADD, nb_errors, 'FILE_COPY : exists, '+what
   case ii of
      0: FILE_COPY, 'from/*', 'to', /OVERWRITE
      1: FILE_COPY, ['from/one','from/two'], 'to', /OVERWRITE, /REQUIRE_DIRECTORY
      2: FILE_COPY, 'from/one', 'to', /OVERWRITE
      3: FILE_COPY, 'from', 'to', /OVERWRITE, /RECURSIVE
   endcase
   if ~ARRAY_EQUAL(FILE_LINES(['from/one','from/two',to+'one']), [1,2,1]) then ERRORS_ADD, nb_errors, 'FILE_COPY : '+what
   if FILE_READLINK(to+'one', /ALLOW_NONSYMLINK) NE '' then ERRORS_ADD, nb_errors, 'FILE_COPY : remains, '+what
   if ii NE 2 then if FILE_LINES(to+'two') NE 2 then ERRORS_ADD, nb_errors, 'FILE_COPY : second file, '+what
   ;
   ; the name given as the destination stands for the file
   if ii EQ 2 then begin
      FILE_DELETE, 'to/one'
      if hard then FILE_LINK, 'from/two', 'to/one', /HARDLINK else FILE_LINK, '../from/two', 'to/one'
      FILE_COPY, 'from/one', 'to/one', /OVERWRITE
      if FILE_LINES('from/two') NE 1 then ERRORS_ADD, nb_errors, 'FILE_COPY : not written, '+what
   endif
   FILE_DELETE, ['from','to'], /RECURSIVE
endfor
;
; to/from/one is from/one itself
for hard=0, 1 do begin
   FILE_MKDIR, 'from', 'to/from'
   TFE_CREATE, 'from/one', 1
   if hard then FILE_LINK, 'from/one', 'to/from/one', /HARDLINK else FILE_LINK, '../../from/one', 'to/from/one'
   if ~TFE_FAILS('FILE_COPY', 'from', 'to', /RECURSIVE, /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_COPY : same file'
   if TFE_FAILS('FILE_COPY', 'from', 'to', /RECURSIVE, /ALLOW_SAME) then ERRORS_ADD, nb_errors, 'FILE_COPY, /ALLOW_SAME'
   if ~ARRAY_EQUAL(FILE_LINES(['from/one','to/from/one']), 1) then ERRORS_ADD, nb_errors, 'FILE_COPY : same file is lost'
   FILE_DELETE, ['from','to'], /RECURSIVE
endfor
;
; /FORCE does not write to a protected file through its link: the new
; file replaces the link, as with "cp -f" and in IDL. Root can
; write to all files.
TFE_CREATE, 'one', 1
TFE_CREATE, 'two', 2
FILE_CHMOD, 'two', '444'o
FILE_LINK, 'two', 'link'
if ~FILE_TEST('two', /WRITE) then begin
   if ~TFE_FAILS('FILE_COPY', 'one', 'link', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_COPY : link to a protected file'
   if TFE_FAILS('FILE_COPY', 'one', 'link', /OVERWRITE, /FORCE) then ERRORS_ADD, nb_errors, 'FILE_COPY, /FORCE : link'
   if ~ARRAY_EQUAL(FILE_LINES(['link','two']), [1,2]) then ERRORS_ADD, nb_errors, 'FILE_COPY, /FORCE : files'
endif
FILE_DELETE, 'link', 'one', 'two'
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_GDL_SHARED', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only: copies of links, and links instead of the directories to
; copy to. IDL copies into the directory that such a link points to.
;
pro TEST_FILE_ERRORS_GDL_LINKS, cumul_errors, test=test
;
nb_errors=0
;
; a link copied onto itself
FILE_LINK, 'zz', 'dangling'
ignored=TFE_FAILS('FILE_COPY', 'dangling', 'dangling', /OVERWRITE, /COPY_SYMLINK)
if FILE_READLINK('dangling', /ALLOW_NONEXISTENT) NE 'zz' then ERRORS_ADD, nb_errors, 'FILE_COPY : link is lost'
FILE_DELETE, 'dangling'
;
; the second copy replaces files and links
TFE_CREATE_TREE
FILE_MKDIR, 'copy'
names=['one','sub/two','link','sublink/two']
for ii=0, 1 do FILE_COPY, 'tree', 'copy', /RECURSIVE, /COPY_SYMLINK, /OVERWRITE
if ~ARRAY_EQUAL(FILE_LINES('copy/tree/'+names), [1,2,1,2]) then ERRORS_ADD, nb_errors, 'FILE_COPY : files, second copy'
if ~ARRAY_EQUAL(FILE_READLINK('copy/tree/'+['link','sublink']), ['one','sub']) then $
   ERRORS_ADD, nb_errors, 'FILE_COPY : links, second copy'
;
; Probes 13 and 14. Two names of one link and two links to the same
; file give the same error. /ALLOW_SAME leaves both entries unchanged.
for hard=0, 1 do begin
   FILE_LINK, 'tree/one', 'first'
   if hard then begin
      SPAWN, 'ln -P first second', output, errors, EXIT_STATUS=status
      if status NE 0 then begin
         MESSAGE, /continue, 'Cannot give a symbolic link two names, not tested'
         FILE_DELETE, 'first'
         continue
      endif
   endif else FILE_LINK, 'tree/one', 'second'
   SPAWN, 'ls -id first second', before
   if ~TFE_FAILS('FILE_MOVE', 'first', 'second', /OVERWRITE) then $
      ERRORS_ADD, nb_errors, 'FILE_MOVE : links to the same file'
   if TFE_FAILS('FILE_MOVE', 'first', 'second', /OVERWRITE, /ALLOW_SAME) then $
      ERRORS_ADD, nb_errors, 'FILE_MOVE : links with /ALLOW_SAME'
   if ~TFE_FAILS('FILE_COPY', 'first', 'second', /COPY_SYMLINK, /OVERWRITE) then $
      ERRORS_ADD, nb_errors, 'FILE_COPY : links to the same file'
   if TFE_FAILS('FILE_COPY', 'first', 'second', /COPY_SYMLINK, /OVERWRITE, /ALLOW_SAME) then $
      ERRORS_ADD, nb_errors, 'FILE_COPY : links with /ALLOW_SAME'
   SPAWN, 'ls -id first second', after, errors
   if ~ARRAY_EQUAL(before, after) then ERRORS_ADD, nb_errors, 'FILE_COPY or FILE_MOVE changed a symbolic link'
   FILE_DELETE, ['first','second'], /ALLOW_NONEXISTENT
endfor
;
; The first copy of an absolute link succeeds. On the second, the link
; in the destination directory already points to the same file.
FILE_LINK, FILE_EXPAND_PATH('tree/one'), 'one', /NOEXPAND_PATH
FILE_COPY, 'one', 'copy', /COPY_SYMLINK
if ~TFE_FAILS('FILE_COPY', 'one', 'copy', /COPY_SYMLINK, /OVERWRITE) then $
   ERRORS_ADD, nb_errors, 'FILE_COPY : link to the same file'
if ~TFE_FAILS('FILE_MOVE', 'one', 'copy', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_MOVE : link to the same file'
if FILE_LINES('copy/one') NE 1 then ERRORS_ADD, nb_errors, 'FILE_COPY : absolute link'
FILE_DELETE, 'one', /ALLOW_NONEXISTENT
;
; a link does not replace the file that it points to
FILE_DELETE, 'tree/link'
FILE_LINK, '../copy/tree/link', 'tree/link'
FILE_DELETE, 'copy/tree/link'
TFE_CREATE, 'copy/tree/link', 4
if ~TFE_FAILS('FILE_COPY', 'tree', 'copy', /RECURSIVE, /COPY_SYMLINK, /OVERWRITE) then $
   ERRORS_ADD, nb_errors, 'FILE_COPY : link to its file'
if ~FILE_TEST('copy/tree/link') || (FILE_LINES('copy/tree/link') NE 4) then ERRORS_ADD, nb_errors, 'FILE_COPY : file of a link is lost'
FILE_DELETE, 'tree/link'
;
; a directory does not follow or replace a link, here to another
; directory in tree
FILE_MKDIR, 'tree/other'
TFE_CREATE, 'tree/other/two', 3
FILE_DELETE, 'copy/tree/sub', /RECURSIVE
FILE_LINK, '../../tree/other', 'copy/tree/sub'
if ~TFE_FAILS('FILE_COPY', 'tree', 'copy', /RECURSIVE, /COPY_SYMLINK, /OVERWRITE) then $
   ERRORS_ADD, nb_errors, 'FILE_COPY : link to a directory'
if FILE_LINES('tree/other/two') NE 3 then ERRORS_ADD, nb_errors, 'FILE_COPY : followed a link to a directory'
FILE_DELETE, ['tree','copy'], /RECURSIVE
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_GDL_LINKS', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
; GDL only: moving files to another file system. IDL overwrites the
; file that a link points to.
;
pro TEST_FILE_ERRORS_GDL_DEVICE, cumul_errors, start, test=test
;
nb_errors=0
;
; "other" is a link to a directory on another file system: hard links
; work there, but they cannot lead to it
TFE_CREATE, 'one', 1
places=['/dev/shm','/var/tmp',start]
place=''
for ii=0, N_ELEMENTS(places)-1 do if place EQ '' && FILE_TEST(places[ii], /DIRECTORY, /WRITE, /NOEXPAND_PATH) then begin
   place=DIRECTORY_FOR_TESTSUITE(places[ii])
   FILE_LINK, place, 'other', /NOEXPAND_PATH
   TFE_CREATE, 'other/target', 2
   if TFE_FAILS('FILE_LINK', 'other/target', 'other/hard', /HARDLINK) || $
      ~TFE_FAILS('FILE_LINK', 'one', 'other/hard2', /HARDLINK) then begin
      FILE_DELETE, place, /RECURSIVE, /NOEXPAND_PATH
      FILE_DELETE, 'other'
      place=''
   endif else FILE_DELETE, 'other/hard'
endif
if place EQ '' then begin
   MESSAGE, /continue, 'Only one file system found, not tested'
   FILE_DELETE, 'one'
   return
endif
;
; a link is replaced, not the file that it points to
FILE_LINK, 'target', 'other/link'
if TFE_FAILS('FILE_MOVE', 'one', 'other/link', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_MOVE : to a link'
if ~ARRAY_EQUAL(FILE_LINES('other/'+['target','link']), [2,1]) then ERRORS_ADD, nb_errors, 'FILE_MOVE : followed a link'
if FILE_TEST('one') then ERRORS_ADD, nb_errors, 'FILE_MOVE : source remains'
;
; a link to the directory that it moves to, and one to a missing file;
; WAIT because the date of the directory has to change
FILE_LINK, [place,'missing'], ['back','lost'], /NOEXPAND_PATH
WAIT, 0.02
if TFE_FAILS('FILE_MOVE', ['back','lost'], 'other') then ERRORS_ADD, nb_errors, 'FILE_MOVE : links' $
else if ~ARRAY_EQUAL(FILE_READLINK('other/'+['back','lost']), [place,'missing']) then ERRORS_ADD, nb_errors, 'FILE_MOVE : content of links'
FILE_DELETE, ['back','lost','other/'+['back','lost']], /ALLOW_NONEXISTENT
;
; the date, and all permissions, here with the set-user-ID bit
TFE_CREATE, 'one', 1
FILE_CHMOD, 'one', '4640'o
one=FILE_INFO('one')
WAIT, 1.1
FILE_MOVE, 'one', 'other'
moved=FILE_INFO('other/one')
if moved.mode NE one.mode then ERRORS_ADD, nb_errors, 'FILE_MOVE : mode'
if moved.mtime NE one.mtime then ERRORS_ADD, nb_errors, 'FILE_MOVE : date'
FILE_DELETE, 'other/one'
;
; a tree, with a link and a protected directory
FILE_MKDIR, 'tree/sub'
TFE_CREATE, 'tree/sub/one', 1
FILE_LINK, 'sub/one', 'tree/link'
FILE_CHMOD, 'tree/sub', '555'o
FILE_COPY, 'tree', 'other/copy', /RECURSIVE, /COPY_SYMLINK
if (FILE_INFO('other/copy/sub')).mode NE '555'o then ERRORS_ADD, nb_errors, 'FILE_COPY : mode of a directory'
;
; a file or directory that cannot be removed stays, and so does
; the old file; root can remove everything
if ~FILE_TEST('tree/sub', /WRITE) then begin
   if ~TFE_FAILS('FILE_MOVE', 'tree/sub/one', 'other/target', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_MOVE : protected file'
   if ~TFE_FAILS('FILE_MOVE', 'tree', 'other') then ERRORS_ADD, nb_errors, 'FILE_MOVE : protected directory'
   if ~ARRAY_EQUAL(FILE_LINES(['other/target','tree/sub/one']), [2,1]) then ERRORS_ADD, nb_errors, 'FILE_MOVE : protected files'
   if FILE_TEST('other/tree') then ERRORS_ADD, nb_errors, 'FILE_MOVE : copy of a protected directory'
endif
; a directory does not replace a file, or a file a directory
if ~TFE_FAILS('FILE_MOVE', 'tree', 'other/target', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_MOVE : directory to a file'
TFE_CREATE, 'copy', 1
if ~TFE_FAILS('FILE_MOVE', 'copy', 'other', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_MOVE : file to a directory'
if ~ARRAY_EQUAL(FILE_LINES(['other/target','copy']), [2,1]) then ERRORS_ADD, nb_errors, 'FILE_MOVE : files and directories'
FILE_DELETE, 'copy'
;
FILE_CHMOD, 'tree/sub', '755'o
FILE_CHMOD, 'other/copy/sub', '755'o
if TFE_FAILS('FILE_MOVE', 'tree', 'other') then ERRORS_ADD, nb_errors, 'FILE_MOVE : directory'
if FILE_LINES('other/tree/link') NE 1 then ERRORS_ADD, nb_errors, 'FILE_MOVE : files in a directory'
if FILE_READLINK('other/tree/link') NE 'sub/one' then ERRORS_ADD, nb_errors, 'FILE_MOVE : link in a directory'
if FILE_TEST('tree') then ERRORS_ADD, nb_errors, 'FILE_MOVE : source directory remains'
;
; a directory that is not empty stays as it is, as in a move
; without another file system
FILE_MKDIR, 'tree'
TFE_CREATE, 'tree/two', 2
if ~TFE_FAILS('FILE_MOVE', 'tree', 'other', /OVERWRITE) then ERRORS_ADD, nb_errors, 'FILE_MOVE : directory not empty'
if ~FILE_TEST('tree/two') || FILE_TEST('other/tree/two') then ERRORS_ADD, nb_errors, 'FILE_MOVE : mixed directories'
FILE_DELETE, 'tree', /RECURSIVE
if ~ARRAY_EQUAL(FILE_BASENAME(FILE_SEARCH('other/*', /MATCH_INITIAL_DOT)), ['copy','link','target','tree']) then $
   ERRORS_ADD, nb_errors, 'FILE_MOVE : temporary files'
FILE_DELETE, place, /RECURSIVE, /NOEXPAND_PATH
FILE_DELETE, 'other'
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS_GDL_DEVICE', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
;
pro TEST_FILE_ERRORS, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_FILE_ERRORS, help=help, test=test, no_exit=no_exit'
   return
endif
;
cumul_errors=0
has_links=!version.os_family NE 'Windows'
;
work=DIRECTORY_FOR_TESTSUITE()
FILE_MKDIR, FILEPATH('dir', ROOT=work), /NOEXPAND_PATH
CD, current=old_dir
CD_FOR_TESTSUITE, work
; routines not compiled yet are in the first directory
old_path=!PATH
!PATH=old_dir+PATH_SEP(/SEARCH_PATH)+!PATH
;
TEST_FILE_ERRORS_TRANSFER, cumul_errors, test=test
TEST_FILE_ERRORS_DELETE, cumul_errors, test=test
if has_links then begin
   TEST_FILE_ERRORS_OVERWRITE, cumul_errors, test=test
   TEST_FILE_ERRORS_TREE, cumul_errors, test=test
endif
;
; IDL does something else, or was not tried
DEFSYSV, '!GDL', exists=is_gdl
if is_gdl then begin
   TEST_FILE_ERRORS_GDL_CASE, cumul_errors, has_links, test=test
   TEST_FILE_ERRORS_GDL_COPY, cumul_errors, test=test
   TEST_FILE_ERRORS_GDL_ITSELF, cumul_errors, test=test
   TEST_FILE_ERRORS_GDL_ROOT, cumul_errors, has_links, test=test
   if has_links then begin
      TEST_FILE_ERRORS_GDL_LINK_NAMES, cumul_errors, test=test
      TEST_FILE_ERRORS_GDL_SHARED, cumul_errors, test=test
      TEST_FILE_ERRORS_GDL_LINKS, cumul_errors, test=test
      TEST_FILE_ERRORS_GDL_DEVICE, cumul_errors, old_dir, test=test
   endif
endif
;
!PATH=old_path
CD_FOR_TESTSUITE, old_dir
FILE_DELETE, work, /RECURSIVE, /NOEXPAND_PATH
;
BANNER_FOR_TESTSUITE, 'TEST_FILE_ERRORS', cumul_errors
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
if KEYWORD_SET(test) then STOP
;
end
