;
; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; under GNU GPL 2 or later
;
; ---------------------------------------
; Modifications history :
;
; - 2026 : dasergatskov : initial version
;
; ---------------------------------------
;
; Purpose : creates a new empty directory and returns its name.
; A test can delete it at the end with all its content: it never is
; a directory that existed before, or the one of another test.
;
; FILE_MKDIR accepts a directory that exists. "mktemp" and "mkdir" do
; not, also if another test has created it at the same time.
;
; "parent" is the directory for temporary files by default.
;
; CD_FOR_TESTSUITE goes to a directory whose name is used as it is.
;
; ---------------------------------------
;
; CD expands its argument: the characters that have a meaning there get
; a '\'. IDL may not know this, but usual names do not contain them.
; On Windows the backslash is a separator. GDL quotes the directory
; substituted for a plain tilde, including any $, brackets or braces.
;
pro CD_FOR_TESTSUITE, directory
;
if !version.os_family EQ 'Windows' then begin
   DEFSYSV, '!GDL', EXISTS=is_gdl
   if is_gdl && (STRPOS(directory, '$') GE 0 || STRPOS(directory, '[') GE 0 || $
                 STRPOS(directory, '{') GE 0 || STRPOS(directory, '~') EQ 0) then begin
      saved=GETENV('HOME')
      CATCH, err
      if err NE 0 then begin
         CATCH, /CANCEL
         reason=!ERROR_STATE.MSG
         SETENV, 'HOME='+saved
         MESSAGE, reason, /NONAME
      endif
      SETENV, 'HOME='+directory
      CD, '~'
      CATCH, /CANCEL
      SETENV, 'HOME='+saved
   endif else CD, directory
   return
endif
;
name=''
for ii=0, STRLEN(directory)-1 do begin
   letter=STRMID(directory, ii, 1)
   if (STRPOS('\*?[]{}$~', letter) GE 0) then name+='\'
   name+=letter
endfor
CD, name
;
end
;
; ---------------------------------------
;
function DIRECTORY_FOR_TESTSUITE, parent, help=help
;
if KEYWORD_SET(help) then begin
   print, 'function DIRECTORY_FOR_TESTSUITE, parent, help=help'
   return, ''
endif
;
if N_PARAMS() EQ 0 then prefix=FILEPATH('gdl_test_', /TMP) $
else prefix=FILEPATH('gdl_test_', ROOT_DIR=parent)
;
if !version.os_family EQ 'Windows' then begin
   for ii=1, 100 do begin
      name=prefix+STRING(SYSTIME(1)*1d6, format='(I0)')
      SPAWN, 'mkdir "'+name+'"', output, errors, /HIDE, EXIT_STATUS=status
      if status EQ 0 then return, name
   endfor
   MESSAGE, 'Unable to create '+name
endif
;
SPAWN, ['mktemp','-d',prefix+'XXXXXXXX'], name, /NOSHELL, EXIT_STATUS=status
if status NE 0 then MESSAGE, 'Unable to create '+prefix+'XXXXXXXX'
return, name[0]
;
end
