;+
; NAME:  PATH_DIRECTORIES
;
; PURPOSE:
; Returns the absolute names of the directories in a search path like
; !PATH, as GDL uses them when it looks for a routine: a '~' or '~user' at
; the start is replaced, and all other characters are ordinary ones. '~user'
; is an ordinary name if there is no such user.
;
; Do not expand the result again: use /NOEXPAND_PATH, or quote it for
; FILE_SEARCH. Otherwise 'project[1]' can become 'project1'.
;
; SYNTAX:
; directories=PATH_DIRECTORIES(!PATH)
;
; MODIFICATION HISTORY:
; - 2026 : dasergatskov : initial version
;
; LICENCE:
; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; under GNU GPL 2 or later
;-
;
function PATH_DIRECTORIES, path
;
COMPILE_OPT hidden
ON_ERROR, 2
;
if path EQ '' then return, ['']
directories=STRSPLIT(path, PATH_SEP(/SEARCH_PATH), /EXTRACT)
for ii=0, N_ELEMENTS(directories)-1 do begin
   ; FILE_INFO replaces the '~', but it must not see any other special character
   start=STRSPLIT(directories[ii], '/'+PATH_SEP(), LENGTH=length)
   home=STRMID(directories[ii], 0, length[0])
   if STREGEX(home, '^~[^][*?${\]*$', /BOOLEAN) then $
      directories[ii]=(FILE_INFO(home)).name+STRMID(directories[ii], length[0])
endfor
;
first=STRMID(directories, 0, 1)
relative=WHERE(first NE '/' AND first NE PATH_SEP() AND $
               (!version.os_family NE 'Windows' OR STRMID(directories, 1, 1) NE ':'), count)
if count GT 0 then begin
   CD, current=here
   directories[relative]=here+PATH_SEP()+directories[relative]
endif
return, directories
;
end
