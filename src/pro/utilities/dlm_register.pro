function gdl_get_dlm_info, file
COMPILE_OPT idl2, HIDDEN  
;  print,file
  nlines=FILE_LINES(file, /NOEXPAND_PATH)
  if nlines lt 1 then return,""
  lines=strarr(nlines)
  openr,lun,file,/get, /NOEXPAND_PATH
  readf,lun,lines
  free_lun,lun
  
  return, lines
end

pro decipher_dlm_line,subline,rtname,entry,minargs,maxargs,option,gdl_kw
  COMPILE_OPT idl2, HIDDEN
  blank=string([32b,9b])
;  print,"subline: "+subline
  z=strsplit(subline,blank,/extract)
  nn=n_elements(z)
  entry=z[0]       ; no lowcase or upcase
  rtname=strupcase(entry)
  minargs=0
  maxargs=0
  option=""
  if nn gt 1 then reads,z[1],minargs
  ; maxargs can be IDL_MAXPARAMS (65535) or IDL_MAX_ARRAY_DIM (8)
  if nn gt 2 then begin
     if z[2] eq 'IDL_MAXPARAMS' then maxargs=65535 else $
     if z[2] eq 'IDL_MAX_ARRAY_DIM' then maxargs=8 else reads,z[2],maxargs
  endif
  if nn gt 3 then if z[3] ne 'OBSOLETE' then option=z[3]
  if nn gt 4 then begin
     gdl_kw=strarr(nn-4)
     for k=4,nn-1 do gdl_kw[k-4]=z[k]
  endif
end
  

 
; used either with a single file, a file list or nothing
; silent is a GDL extension
pro dlm_register,filein,silent=silent,verbose=verbose
;  COMPILE_OPT idl2, HIDDEN
  if n_elements(filein) eq 0 then begin ; default search is also the local directory
     searchpath="."+ PATH_SEP(/SEARCH_PATH) +!DLM_PATH
     ; !DLM_PATH already contains directory names. Quote them for FILE_SEARCH
     ; so that only the appended *.dlm is a pattern. Quote backslashes first.
     foreach c, ['\', '$', '~', '*', '?', '[', '{'] do begin
        if STRPOS(searchpath, c) ge 0 then $
           searchpath=STRJOIN(STRSPLIT(searchpath, c, /EXTRACT, /PRESERVE_NULL), '\'+c)
     endforeach
     directories=STRSPLIT(searchpath, PATH_SEP(/SEARCH_PATH), /EXTRACT)
     ; /FULLY_QUALIFY_PATH would cancel a leading link/.. before the search.
     filelist=FILE_SEARCH(directories+'/*.dlm', /QUOTE)
     if n_elements(filelist) eq 1 and filelist[0] eq "" then return
  endif else begin
     ; As in IDL, these names are literal, and a missing file is only reported
     found=where(file_test(filein, /REGULAR, /NOEXPAND_PATH), count, complement=missing, ncomplement=nmissing)
     if ~keyword_set(silent) then for i=0,nmissing-1 do $
        message, /informational, 'Error opening file. File: '+filein[missing[i]]
     if count eq 0 then return
     filelist=filein[found]
  endelse

  ; Prefix relative names literally so link/.. still follows the link.
  first=strmid(filelist,0,1)
  relative=where(first ne '/' and first ne PATH_SEP() and $
                 (!version.os_family ne 'Windows' or strmid(filelist,1,1) ne ':'), count)
  if count gt 0 then begin
     CD, current=here
     filelist[relative]=here+PATH_SEP()+filelist[relative]
  endif

  nfiles=n_elements(filelist)

  case !version.os of
     "linux": ext=".so"
     "darwin": ext=".so"
     "Windows": ext=".dll"
  endcase

  for ifile=0,nfiles-1 do begin
     file=filelist[ifile]
     sl=strlen(file)-4 ; .dlm
     image=strmid(file,0,sl)+ext
	 info=file_info(image, /NOEXPAND_PATH)
	 if info.exists eq 0 or info.size lt 40 then begin 
		if keyword_set(verbose)  then      print,'image: '+image+" is invalid."
        continue
	  endif
     if keyword_set(verbose)  then      print,'image: '+image
     s=gdl_get_dlm_info(file)
     n=n_elements(s)
     ; check if this is a GDL-native DLL
     findpos=strpos(s , "#%GDL_DLM")
     is_gdl = findpos[0] gt -1
     ; trim # comments
     findpos=strpos(s , "#")
     w=where(findpos eq -1, /null)
     theend=findpos
     theend[w]=1000000                          ; just to make it simple
     for j=0,n-1 do s[j]=strmid(s[j],0,theend[j]) ; s is without comments

     ; module   
     findpos=strpos(s , "MODULE")
     w=where(findpos gt -1, count)
     if (count ne 1) then begin
        message,"dlm file "+file+" is not a dlm file."
        break
     endif

     ; find module name
     modulename=strtrim(strmid(s[w],findpos[w]+7,strlen(s[w])),2)
     if keyword_set(verbose)  then      print,"module name: "+modulename
     ; prepare dlm_info to pass to linkimage
     dlm_info=strarr(4)
     dlm_info[0]=modulename
     ; description
     findpos=strpos(s , "DESCRIPTION")
     w=where(findpos gt -1, count)
     if (count ge 1) then begin
        info=strtrim(strmid(s[w[0]],findpos[w[0]]+12,strlen(s[w[0]])),2)
        dlm_info[1]=info
     endif
     ; version
     findpos=strpos(s , "VERSION")
     w=where(findpos gt -1, count)
     if (count ge 1) then begin
        version=strtrim(strmid(s[w[0]],findpos[w[0]]+8,strlen(s[w[0]])),2)
        dlm_info[2]="Version: "+version
     endif
     ; build
     findpos=strpos(s , "BUILD")
     w=where(findpos gt -1, count)
     if (count ge 1) then begin
        build=strtrim(strmid(s[w[0]],findpos[w[0]]+6,strlen(s[w[0]])),2)
        dlm_info[2]+=", Build_Date: "+build
     endif
     ; source
     findpos=strpos(s , "SOURCE")
     w=where(findpos gt -1, count)
     if (count ge 1) then begin
        source=strtrim(strmid(s[w[0]],findpos[w[0]]+7,strlen(s[w[0]])),2)
        dlm_info[2]+=", Source: "+source
     endif
     dlm_info[3]="Path: "+image

; find eventual structures defined
     findpos=strpos(s , "STRUCTURE")
     w=where(findpos gt -1, count)
     if (count ge 1) then begin
        for istruct=0,count-1 do begin
           iline=w[istruct]
           structname=strtrim(strmid(s[iline],findpos[iline]+9,strlen(s[iline])),2)
           if n_elements(structlist) eq 0 then structlist=structname else structlist=[structlist,structname] 
        endfor
     endif
     
     ;get functions or procedures
     findpos=strpos(s , "PROCEDURE")
     w=where(findpos gt -1, count)
     if (count ge 1) then begin
        for ipro=0,count-1 do begin
     if not keyword_set(verbose) then begin
           CATCH, Error_status
           IF Error_status NE 0 THEN BEGIN
              CATCH, /CANCEL
			  Message,/REISSUE,/INFO
              BREAK ; a problem occured, this file has problems
           ENDIF
endif
           iline=w[ipro]
           isfunct=0
           subline=strmid(s[iline],findpos[iline]+10,strlen(s[iline]))
           decipher_dlm_line,subline,rtname,entry,minargs,maxargs,option,gdl_kw
          if keyword_set(verbose)  then print,"linkimage,""",rtname,""",""",image,'",',strtrim(isfunct,2),',"',entry,""",min_args=",strtrim(minargs,2),",max_args=",strtrim(maxargs,2)
           if (is_gdl) then begin
              linkimage,rtname,image,isfunct,entry,min_args=minargs,max_args=maxargs,keywords=gdl_kw,dlm_info=dlm_info,/NATIVE
           endif else linkimage,rtname,image,isfunct,entry,min_args=minargs,max_args=maxargs,keywords=strlen(option),dlm_info=dlm_info,DEFINE_STRUCTURE=structlist
nextpro:
        endfor
     endif
     
     findpos=strpos(s , "FUNCTION")
     w=where(findpos gt -1, count)
     if (count ge 1) then begin
        for ifun=0,count-1 do begin
if not keyword_set(verbose) then begin
           CATCH, Error_status
           IF Error_status NE 0 THEN BEGIN
              CATCH, /CANCEL
			  Message,/REISSUE,/INFO
              BREAK ; a problem occured, this file has problems
           ENDIF
endif
           iline=w[ifun]
           isfunct=1
           subline=strmid(s[iline],findpos[iline]+9,strlen(s[iline]))
           decipher_dlm_line,subline,rtname,entry,minargs,maxargs,option,gdl_kw
          if keyword_set(verbose)  then print,"linkimage,""",rtname,""",""",image,'",',strtrim(isfunct,2),',"',entry,""",min_args=",strtrim(minargs,2),",max_args=",strtrim(maxargs,2)
          if (is_gdl) then begin
           linkimage,rtname,image,isfunct,entry,min_args=minargs,max_args=maxargs,keywords=gdl_kw,dlm_info=dlm_info,/NATIVE
        endif else linkimage,rtname,image,isfunct,entry,min_args=minargs,max_args=maxargs,keywords=strlen(option),dlm_info=dlm_info,DEFINE_STRUCTURE=structlist
nextfunc:
        endfor
     endif
  endfor
end

