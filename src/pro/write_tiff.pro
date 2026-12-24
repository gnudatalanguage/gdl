;+
;
; NAME: WRITE_TIFF
;
; PURPOSE: write a tiff image from memory to a bitmap
;
; CATEGORY: Images (IO)
;
; CALLING SEQUENCE: 
;    WRITE_TIFF, filename, image, append=append, bigtiff=bigtiff, bits_per_sample=bits_per_sample,$
;   red=red, green=green, blue=blue, cmyk=cmyk, compression=compression, complex=complex, dcomplex=dcomplex, description=decription,$
;   document_name=document_name,double=double, short=short, dot_range=dot_range,float=float,geotiff=geotiff,l64=l64,long=long,icc_profile=icc_profile,$
;   orientation=ori,photoshop=photoshop,planarconfig=planarconfig,signed=signed,units=units,$
;   verbose=verbose, xposition=xpos, xresol=xres, yposition=ypos, yresol=yres
;
; KEYWORD PARAMETERS: 
;     ORDER      : 1 = top-bottom, 0 = bottom-top
;     VERBOSE    : Not Used
;
; OPTIONAL INPUTS:
;        bits_per_sample: bits per sample
;        compression: compression method (not done)
;        bigtiff: write a BigTIFF file (64-bit offsets). Used automatically when the
;                 image does not fit in a classic TIFF file (4 GB).
;        For pseudocolor only
;        red  : the Red colormap vector (for PseudoColor images)
;        green: the Green colormap vector (for PseudoColor images)
;        blue : the Blue colormap vector (for PseudoColor images)
;
; RESTRICTIONS:
;
; PROCEDURE:
;
; EXAMPLE: 
;         Currently no example is available
;
; MODIFICATION HISTORY:
;  Written by Gilles Duvert
;  2026-12-24: dasergatskov. files are little-endian on every machine (issue #2381);
;              /L64 writes unsigned and /L64, /SIGNED signed integers;
;              COMPRESSION no longer stops with an error, the file is written uncompressed.
;-
; LICENCE:
; Copyright (C) 2023: GD
; This program is free software; you can redistribute it and/or modify  
; it under the terms of the GNU General Public License as published by  
; the Free Software Foundation; either version 2 of the License, or     
; (at your option) any later version.                                   
;
; Classic TIFF tag entries are 12 bytes (tag, type, 4-byte count, 4-byte value or offset).
; BigTIFF entries are 20 bytes (tag, type, 8-byte count, 8-byte value or offset).
function WriteASimpleTag,unit,s,big
  if big then writeu,unit,s.id,s.type,ulong64(s.size) else writeu,unit,s.id,s.type,s.size
  point_lun,-unit,pos
  if s.type eq 16us then writeu,unit,ulong64(s.value[0]) else begin ; LONG8 (BigTIFF only)
     if s.type eq 3us then writeu,unit,fix(s.value) else writeu,unit,long(s.value[0])
     if big then writeu,unit,0UL ; value field is 8 bytes in BigTIFF
  endelse
  return, pos
end
pro WriteTIFFPadding,unit,big
  point_lun,-unit,current
  alignment=big ? 8 : 2
  pad=(alignment-current mod alignment) mod alignment
  if pad gt 0 then writeu,unit,bytarr(pad)
end
pro WriteEndOfIFD,unit
   writeu,unit,0ULL
end

pro AddtoTags,tags,index,id,type,size,value
  tags[index].id=fix(id)
  tags[index].type=fix(type)
  tags[index].size=long(size)
  if type eq 3us then begin
     case size of
        1: tags[index].value[0]=value ; 1 long
        2: tags[index].value=value ; 2 shrts written as long
        else: tags[index].value=0 ; will be overwritten by offset
     endcase
     endif else tags[index].value[0]=value ; 1 long 
end

pro WriteTIFFOffset,unit,offset,big
   point_lun,-unit,current
   point_lun,unit,offset
   if big then writeu,unit,ulong64(current) else writeu,unit,ulong(current)
   point_lun,unit,current
end

; Write the value of a tag whose entry was written with a placeholder at offsettable[i].
; TIFF stores a value inside the entry when it fits (4 bytes, or 8 in BigTIFF),
; otherwise at the end of the file with its offset in the entry.
pro WriteTagValue,unit,offsettable,i,value,big
   slot=big ? 8 : 4
   nb=n_bytes(value)
   if nb le slot then begin
      point_lun,-unit,current
      point_lun,unit,offsettable[i]
      writeu,unit,value
      if nb lt slot then writeu,unit,replicate(0b,slot-nb)
      point_lun,unit,current
   endif else begin
      WriteTIFFPadding,unit,big
      WriteTIFFOffset,unit,offsettable[i],big
      writeu,unit,value
   endelse
end

function check_dimension_is_2, array, name
  on_error,2
  sz=size(array)
  if sz[0] ne 2 then Message,name+" is not a 2-dim array."
  return,sz[1:2]
end
; big (output): 1 if the existing file is a BigTIFF. The appended image must use the same format.
function FindLastTIFFLink, unit, image, big
  on_error,2
  compile_opt HIDDEN
  signature=0s
  magic=0s
  readu,unit,signature,magic
  if signature ne '4949'x then message,'Cannot update big-endian TIFF files; please FIXME'
  big = magic eq '002b'x
  if big then begin
     bytesize=0us & zero=0us & offsetIFD=0ULL
     readu,unit,bytesize,zero,offsetIFD
     nexistingIFDEntries=0ULL & PointerToNextIFD=0ULL & entrysize=20
  endif else begin
     offsetIFD=0UL & readu,unit,offsetIFD
     nexistingIFDEntries=0us & PointerToNextIFD=0UL & entrysize=12
  endelse
  pointersize=big ? 8 : 4
  if ~big && (fstat(unit)).size+n_bytes(image)+65536ULL ge 2ULL^32 then $
     message,'Appending this image would make the file larger than 4 GB, which a classic TIFF file cannot hold. Write the first image with /BIGTIFF.'
;; go to first IFD0
  point_lun,unit,offsetIFD
  readu,unit,nexistingIFDEntries
;; go to last IFD if any
  skip_lun,unit,nexistingIFDEntries*entrysize
;; read the pointer to the next IFD (may be Zero)
  readu,unit,PointerToNextIFD
  while PointerToNextIFD ne 0 do begin
     offsetIFD=PointerToNextIFD
     point_lun,unit,offsetIFD
     readu,unit,nexistingIFDEntries
     skip_lun,unit,nexistingIFDEntries*entrysize
     readu,unit,PointerToNextIFD
  endwhile
;; Return the file position of the last IFD's next-directory pointer.
  point_lun,-unit,lastpos
  return, lastpos-pointersize
end

pro WRITE_TIFF, filename, imageDonotTouch, append=append, bigtiff=bigtiff, bits_per_sample=bits_per_sample,$
   red=red, green=green, blue=blue, cmyk=cmyk, compression=compression, complex=complex, dcomplex=dcomplex, description=decription,$
   document_name=document_name,double=double, short=short, dot_range=dot_range,float=float,geotiff=geotiff,l64=l64,long=long,icc_profile=icc_profile,$
   orientation=orientation,photoshop=photoshop,planarconfig=planarconfig,signed=signed,units=units,$
   verbose=verbose, xposition=xpos, xresol=xres, yposition=ypos, yresol=yres

  on_error,2
  compile_opt HIDDEN

;; compression UNSUPPORTED
  if keyword_set(compression) then Message,/informational,"Compression not supported by GDL, writing uncompressed."
  


  tiffbyte=1us & tiffascii=2us & tiffshort=3us & tifflong=4us & tiffrational=5us & tiffsbyte=6us & tiffundef=7us &$
     stiffshort=8us & stifflong=9us & stiffrational=10us & tifffloat=11us & tiffdouble=12us & tifflong8=16us
  samples=[4,1,2,2,3,3,6,4,4,6, 4, 4, 1, 1, 2, 1] ; SampleFormat for each GDL type code: 1 unsigned, 2 signed, 3 float, 6 complex

  ;;default
  PlanarConfiguration=1
  PhotometricInterpretation=1   ; GREY, Black is Zero
  
  ;;0) check sizes and image type
  ;; planarconfig and R,G,B present and dim 2 and no imageDonotTouch: create one with R,G,B thus:
  hasr= keyword_set(red)
  hasg= keyword_set(green)
  hasb= keyword_set(blue)
  tot= total(hasr+hasg+hasb)
  if tot ne 0 and tot ne 3 then Message,"RED, GREEN, and BLUE must appear together."
  hasplan= keyword_set(planarconfig)
  special=0
  if hasplan and n_elements(imageDoNotTouch) eq 0 then begin
     ;; special planarconfig case: create a [3,n,m] byte pixel image.
     if planarconfig eq 2 then begin
        szred=check_dimension_is_2( red, 'RED')
        szgreen=check_dimension_is_2( green, 'GREEN')
        szblue=check_dimension_is_2( blue, 'BLUE')
        if (szred[0] ne szgreen[0]) or (szred[0] ne szblue[0]) then   Message,"Red, Green and Blue arrays must be of same dimensions."
        if (szred[1] ne szgreen[1]) or (szred[1] ne szblue[1]) then   Message,"Red, Green and Blue arrays must be of same dimensions."
        image=[[[red]],[[green]],[[blue]]]
        ; This script does not handle "planar' configurations as output ( would need to bother writing the strip byte counts ).
        ; We just write a "Chunky" RGB array and PlanarConfiguration=1 
        image=transpose(image,[2,0,1])
        special=1
        SamplePerPixel=3
        n=szred[0]
        m=szred[1]
        PlanarConfiguration=1
        PhotometricInterpretation=2 ; RGB
        goto, image_defined
     endif
  endif

  if n_elements(imageDoNotTouch) eq 0 then Message,"Image array argument required."
  sz = size(imageDoNotTouch)
  if sz[0] eq 0 then message,"Expression must be an array in this context: "+scope_varname(imageDoNotTouch,lev=-1)
  if sz[0] le 1 or sz[0] gt 3 then message,"Image array must be [n,m] or [k,n,m] (k>3 is nonstandard)"
  SamplePerPixel=1
  n=sz[1]
  m=sz[2]
  if sz[0] eq 3 then begin
     if hasplan then begin
        case planarconfig of
           1: begin
              SamplePerPixel=sz[1]
              n=sz[2]
              m=sz[3]
              PlanarConfiguration=1
              image=imageDoNotTouch
           end
           2: begin
              n=sz[1]
              m=sz[2]
              SamplePerPixel=sz[3]
              ; This script does not handle "planar' configurations as output ( would need to bother writing the strip byte counts ).
              ; We just write a "Chunky" RGB array and PlanarConfiguration=1 and not 2
               PlanarConfiguration=1
              image=transpose(imageDoNotTouch,[2,0,1])
           end
           else: Message,"Illegal keyword value for PLANARCONFIG."
        endcase
     endif else begin
        SamplePerPixel=sz[1]
        n=sz[2]
        m=sz[3]
        PlanarConfiguration=1
        image=imageDoNotTouch
     endelse
     goto, image_defined
  endif
  
  ;; will use a local copy of image. 
  image=imageDoNotTouch; 2d-case
  ;; gets here from special cases above
image_defined:
  
  ;; image type options:
  dosigned  = keyword_set(signed)
  doshort   = keyword_set(short)
  dolong    = keyword_set(long)
  dol64     = keyword_set(l64)
  dofloat   = keyword_set(float)
  dodouble  = keyword_set(double)
  docomplex = keyword_set(complex)
  dodcomplex= keyword_set(dcomplex)
  dobyte = ~(doshort or dolong or dol64 or dofloat or dodouble or docomplex or dodcomplex)
  
  ;; check non-byte option
if dodcomplex then begin & image=fix(temporary(image),type=9) & bps=128 & endif else $ 
   if docomplex  then begin & image=fix(temporary(image),type=6) & bps=64 & endif else $
      if dodouble   then begin & image=fix(temporary(image),type=5) & bps=64 & endif else $
         if dofloat    then begin & image=fix(temporary(image),type=4) & bps=32 & endif else $
            if dol64      then begin & if dosigned then image=fix(temporary(image),type=14) else image=fix(temporary(image),type=15) & bps=64 & endif else $
               if dolong     then begin & if dosigned then image=fix(temporary(image),type=3) else image=fix(temporary(image),type=13) & bps=32 & endif else $
                  if doshort    then begin & if dosigned then image=fix(temporary(image),type=2) else image=fix(temporary(image),type=12) & bps=16 & endif else $
                     if dobyte     then begin & image=fix(temporary(image),type=1) & bps=8 & endif
   if dobyte and (not special) then begin
      if keyword_set(bits_per_sample) then bps=bits_per_sample
      if ~ISA(image,"Byte") then Message,"internal error, please report."
      bps=fix(bps)
      if bps ne 8 and bps ne 4 and bps ne 1 then Message,"Illegal keyword value for BITS_PER_SAMPLE."
      if bps lt 8 then begin
         ;; Pack 8/bps samples per byte, first sample in the high bits.
         ;; Each row starts on a byte boundary, so pad every row with zeros.
         per=8/bps
         rowSamples=long64(SamplePerPixel)*n
         rowBytes=(rowSamples+per-1)/per
         if bps eq 1 then image=image gt 0 else image=image and 15b
         if rowSamples mod per ne 0 then begin
            padded=bytarr(per*rowBytes,m)
            padded[0,0]=reform(temporary(image),rowSamples,m)
            image=temporary(padded)
         endif
         image=reform(image,per,rowBytes*m,/overwrite)
         packed=bytarr(rowBytes*m)
         for k=0,per-1 do packed or= ishft(reform(image[k,*]),bps*(per-1-k))
         image=temporary(packed)
      endif
   endif

   ;;image OK, open file, write it
   ;; A classic TIFF file uses 32-bit offsets, so it cannot exceed 4 GB. Use BigTIFF when asked,
   ;; or automatically when the image and its tags would not fit (64 kB covers the tags written here).
   tagbytes=65536ULL+n_elements(icc_profile)+n_elements(photoshop)+n_elements(document_name)
   big=keyword_set(bigtiff) || (ulong64(n_bytes(image))+tagbytes ge 2ULL^32)
   doAppend=keyword_set(append)
   ;; The header says little-endian ('4949'x), so swap everything on a big-endian machine.
   if (doAppend) then begin
      if query_tiff(filename) ne 1 then message,filename+" is not existing or is not a TIFF file!"
      openu,unit,filename,/get_lun,/swap_if_big_endian
      ifdLink=FindLastTIFFLink(unit,image,big)
      point_lun,unit,(fstat(unit)).size
      WriteTIFFPadding,unit,big
   endif else begin
      openw,unit,filename,/get_lun,/swap_if_big_endian
      if big then begin
         writeu,unit,'4949'xus,'002b'xus,8us,0us,0ULL
         ifdLink=8
      endif else begin
         writeu,unit,'4949'xus,'002a'xus,0UL
         ifdLink=4
      endelse
   endelse
   point_lun,-unit,StartOfData
   writeu,unit,image
   ;; Alignment after the strip is separate from its StripByteCounts.
   WriteTIFFPadding,unit,big
   point_lun,-unit,ifdStart
   offsettype=big ? tifflong8 : tifflong

   ;; BitsPerSample: single or vector ?
   if SamplePerPixel eq 1 then BitsPerSample=bps else BitsPerSample=replicate(bps,SamplePerPixel)
   ;; PhotometricInterpretation
   case SamplePerPixel of
      1:   PhotometricInterpretation=1    ; Black is Zero
      else:   PhotometricInterpretation=2 ; RGB
   endcase
   ;; Palette Image?
   doPalette=0
   if tot eq 3 and SamplePerPixel eq 1  then begin
      if n_elements(red) ne  n_elements(green) then Message,"RED, GREEN, and BLUE must be the same size."
      if n_elements(red) ne  n_elements(blue) then Message,"RED, GREEN, and BLUE must be the same size."
      p=2^BitsPerSample
      nn=n_elements(red)<p
      colormap=bytarr(3*p)
      colormap[0:nn-1]=red
      colormap[p:p+nn-1]=green
      colormap[2*p:-1]=blue
      PhotometricInterpretation=3
      doPalette=1
   endif

   ;;Misc. options
   ;; xposition
   hasxpos = keyword_set(xpos)
   hasypos = keyword_set(ypos)
   if n_elements(xres) eq 0 then xres=100
   if n_elements(yres) eq 0 then yres=100
   ;; dot_range: 2 elements
   dotrange= keyword_set(dot_range)
   if dotrange then begin
      if n_elements(dot_range) ne 2 then Message,"Keyword array parameter DOT_RANGE must have 2 elements."
   endif

   ;; ICC PROFILE must be byte 1
   hasicc= keyword_set(icc_profile)
   if hasicc then begin
      if size(icc_profile,/type) ne 1 then  Message,"Illegal keyword value for ICC_PROFILE: must be a byte array."
   endif
   ;; PHOTOSHOP must be byte 1
   hasphotoshop= keyword_set(photoshop)
   if hasphotoshop then begin
      if size(photoshop,/type) ne 1 then  Message,"Illegal keyword value for PHOTOSHOP: must be a byte array."
   endif
   
   ;; orientation
   if (n_elements(orientation) eq 0 ) then orientation=1 else orientation=fix(orientation[0]) ; We write TIFF files with "real" orientation 4
   if orientation eq 0 then orientation = 4
   if orientation lt 1 or orientation gt 8 then message,"Illegal keyword value for ORIENTATION."
   ;; sampleformat
   sampleformat=replicate(samples[size(image,/type)],SamplePerPixel)
   ;; document_name
   if (n_elements(document_name) eq 0 ) then document_name=filename 
   prop={id:0s, type:3s, size:1l, value:[0ll,0ll]} ; beware, passed value may be only 1 element and value must be short if 2 elements passed.
   ntags=100
   tags=replicate(prop,ntags)

   i=0 & AddtoTags,tags,i,256,tifflong,1s,n ; ImageWidth
   i++ & AddtoTags,tags,i,257,tifflong,1s,m ; ImageHeight

   if SamplePerPixel le 2 then begin
      i++ & AddtoTags,tags,i,258,tiffshort,SamplePerPixel,BitsPerSample ; BitsPerSample one-liner
      endif
   if SamplePerPixel gt 2 then begin
      i++ & AddtoTags,tags,i,258,tiffshort,SamplePerPixel,0 ; BitsPerSample
      BitsPerSampleIndex=i
   endif
   
   i++ & AddtoTags,tags,i,259,tiffshort,1,1                         ; Compression
   i++ & AddtoTags,tags,i,262,tiffshort,1,PhotometricInterpretation ; PhotometricInterpretation
   i++ & AddtoTags,tags,i,266,tiffshort,1,1                         ; FillOrder
   
   i++ & AddtoTags,tags,i,269,tiffascii,n_bytes(document_name)+1,0 ; DocumentName
   DocumentNameIndex=i
   imagedescription="GDL Tiff file"
   i++ & AddtoTags,tags,i,270,tiffascii,n_bytes(imagedescription)+1,0 ; ImageDescription
   ImageDescriptionIndex=i
   ;;data location
   i++ & AddtoTags,tags,i,273,offsettype,1s,StartofData  ; StripOffsets (fixed)
   i++ & AddtoTags,tags,i,274,tiffshort,1s,orientation   ; Orientation
   i++ & AddtoTags,tags,i,277,tiffshort,1,SamplePerPixel ; SamplePerPixel
   i++ & AddtoTags,tags,i,278,tifflong,1s,m              ; RowsPerStrip
   i++ & AddtoTags,tags,i,279,offsettype,1s,n_bytes(image) ; StripByteCounts
   i++ & AddtoTags,tags,i,282,tiffrational,1s,0          ; XResolution
   Xresolution=i
   i++ & AddtoTags,tags,i,283,tiffrational,1s,0 ; YResolution
   Yresolution=i
   i++ & AddtoTags,tags,i,284,tiffshort,1s,PlanarConfiguration                    ; PlanarConfiguration
if (hasxpos) then begin & i++ & AddtoTags,tags,i,286,tiffrational,1s,0 & endif    ; XPosition
   xposIndex=i
if (hasypos) then begin & i++ & AddtoTags,tags,i,287,tiffrational,1s,0 & endif ; YPosition
   yposIndex=i



   i++ & AddtoTags,tags,i,296,tiffshort,1s,2 ; ResolutionUnits
   ;;software
   software = "GDL, version "+!GDL.RELEASE
   i++ & AddtoTags,tags,i,305,tiffascii,n_bytes(software)+1,0 ; Software
   softwareIndex=i                                            ; memo
; not what IDL does.   modifydate=systime()
   modifydate=string(systime(/jul),format='(C(CYI4,":",CMOI02,":",CDI02," ",CHI02, ":", CMI02, ":", CSI02))')

   i++ & AddtoTags,tags,i,306,tiffascii,n_bytes(modifydate)+1,0 ; ModifyDate
   modifydateIndex=i                                            ; memo
   if (doPalette) then begin
      i++ & AddtoTags,tags,i,320,tiffshort,3*2^BitsPerSample,0 ; colormap
      colormapindex=i
   endif
   
   if (dotrange) then begin & i++ & AddtoTags,tags,i,336,tiffshort,2,dot_range & endif ; DotRange
   if SamplePerPixel le 2 then begin
      i++ & AddtoTags,tags,i,339,tiffshort,SamplePerPixel,sampleformat  ; SampleFormat
      endif
   if SamplePerPixel gt 2 then begin
      i++ & AddtoTags,tags,i,339,tiffshort,SamplePerPixel,0 ; SampleFormat
      sampleformatindex=i
   endif
   
   ;;photoshop
   if (hasphotoshop) then begin & i++ & AddtoTags,tags,i,34377US,tiffbyte,n_elements(photoshop),0 & endif ; PHOTOSHOP
   if (hasphotoshop) then photoshopindex=i

   ;;icc_profile
   if (hasicc) then begin & i++ & AddtoTags,tags,i,34675US,tiffundef,n_elements(icc_profile),0 & endif ; ICC_PROFILE
   if (hasicc) then iccIndex=i
   
   ntags=i+1
   if big then writeu,unit,ulong64(ntags) else writeu,unit,fix(ntags)
   pos=replicate(0ULL,ntags)
   for i=0,ntags-1 do pos[i]=writeAsimpletag(unit,tags[i],big)
   WriteEndOfIFD,unit
   if SamplePerPixel gt 2 then begin
      WriteTagValue,unit,pos,BitsPerSampleIndex,fix(BitsPerSample),big ; BitsPerSample
      WriteTagValue,unit,pos,sampleformatindex,fix(sampleformat),big   ; SampleFormat
   endif
   WriteTagValue,unit,pos,XResolution,[long(xres),1L],big ; Xresolution
   WriteTagValue,unit,pos,YResolution,[long(yres),1L],big ; Yresolution
   if (hasxpos) then WriteTagValue,unit,pos,xposIndex,[100L,long(xpos),1L],big ; Xposition
   if (hasypos) then WriteTagValue,unit,pos,yposIndex,[100L,long(ypos),1L],big ; Yposition

   WriteTagValue,unit,pos,documentnameIndex,[byte(document_name),0b],big
   WriteTagValue,unit,pos,ImageDescriptionIndex,[byte(imagedescription),0b],big
   WriteTagValue,unit,pos,softwareIndex,[byte(software),0b],big
   WriteTagValue,unit,pos,modifydateIndex,[byte(modifydate),0b],big

   if (doPalette) then WriteTagValue,unit,pos,colormapindex,fix(colormap),big
   if (hasphotoshop) then WriteTagValue,unit,pos,photoshopIndex,photoshop,big
   if (hasicc) then WriteTagValue,unit,pos,iccIndex,icc_profile,big

   ;; end & special geotiff treatment
   ;; Link the new directory after all of its entries and values have been written.
   point_lun,unit,ifdStart
   WriteTIFFOffset,unit,ifdLink,big
   flush,unit
   close,unit
   free_lun,unit
   ;; fortunately geotiff tags have a tag number greater than all the others, including photoshop & icc
   if keyword_set(geotiff) then updategeotagsinimage,filename,geotiff
end
