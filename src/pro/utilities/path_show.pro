;
; Alain C.
; 2015-Oct-07
; Under GNU GPL 3+
;
; Current limitation : redundancy not managed !
;  (a dir. can be added/show many times)
;
; purpose : simplest way to display a *smart* list of the paths.
; an equivalent of HELP, /path_cache as is in GDL
; Unfortunatelly, the IDL HELP, /path_cache does not take
; into account change in !PATH
;
; Modifications history :
; - 2026 : dasergatskov : count the files in the directories that GDL
;   uses, also in a directory like 'project[1]'
;
; -----------------------------------------------
;
; the number of files that match "pattern". The name of the directory is
; not a pattern: quote it for FILE_SEARCH, backslashes first
;
function PATH_SHOW_COUNT, directory, pattern
;
COMPILE_OPT hidden
;
name=directory
foreach c, ['\', '$', '~', '*', '?', '[', '{'] do $
   if STRPOS(name, c) GE 0 then $
      name=STRJOIN(STRSPLIT(name, c, /EXTRACT, /PRESERVE_NULL), '\'+c)
files=FILE_SEARCH(name+'/'+pattern, /QUOTE, COUNT=count)
return, count
;
end
;
; -----------------------------------------------
;
pro PATH_SHOW, count=count, full_count=full_count, help=help, test=test
;
if KEYWORD_SET(help) then begin
    print, 'pro PATH_SHOW, count=count, full_count=full_count, help=help, test=test'
    return
endif
;
path_sep=PATH_SEP(/search)
;
list_of_paths=STRSPLIT(!path, path_sep, /extract)
if KEYWORD_SET(count) OR KEYWORD_SET(full_count) then begin
    directories=PATH_DIRECTORIES(!path)
    ; /FOLD_CASE would count the files in 'LIB' for 'lib' too
    pro_files='*.[pP][rR][oO]'
    sav_files='*.[sS][aA][vV]'
endif else begin
    print, 'Without counting files per Directories :'
    print, TRANSPOSE(list_of_paths)
endelse
;
if KEYWORD_SET(full_count) then begin
    print, 'Count .pro and .sav files per Directories :'
    for ii=0, N_ELEMENTS(list_of_paths)-1 do begin
        count1=PATH_SHOW_COUNT(directories[ii], pro_files)
        count2=PATH_SHOW_COUNT(directories[ii], sav_files)
        print, list_of_paths[ii]+' ('+STRCOMPRESS(STRING(count1+count2),/remove_all)+' files)'
    endfor
endif else begin
    if KEYWORD_SET(count) then begin
        print, 'Count .pro files per Directories :'
        for ii=0, N_ELEMENTS(list_of_paths)-1 do begin
            count=PATH_SHOW_COUNT(directories[ii], pro_files)
            print, list_of_paths[ii]+' ('+STRCOMPRESS(STRING(count),/remove_all)+' files)'
        endfor
    endif
endelse
print, STRING(N_ELEMENTS(list_of_paths))+'PATHs defined'
;
if KEYWORD_SET(test) then STOP
;
end
