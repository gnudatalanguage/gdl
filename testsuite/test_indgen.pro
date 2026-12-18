;
; Testing *INDGEN family with keywords
;
; Note by AC 2026 : Yes, some tests seems to be "trivial" but
; experience shows even very basic/stupid test may help
; to trigger and locate a regression
;
; ----------------------------------------------------
; Modifications history :
;
; 2018-Jun-15 : AC: some rewriting
; 2026-Dec-07 : AC:
;   1. was not working when not in testsuite dir.
;   2. RANDOM was not the good one ... test was KO on IDL and in FL
;
; ----------------------------------------------------
;
pro TEST_INDGEN_BY_NAME, cumul_errors, test=test
;
nerr=0
;
;; Type specialised functions 
;
if TYPENAME(BINDGEN(5)) ne "BYTE" then ERRORS_ADD, nerr, 'BINDGEN does not yield a BYTE array'
if TYPENAME(CINDGEN(5)) ne "COMPLEX" then ERRORS_ADD, nerr, 'CINDGEN does not yield a COMPLEX array'
if TYPENAME(DCINDGEN(5)) ne "DCOMPLEX" then ERRORS_ADD, nerr, 'DCINDGEN does not yield a DCOMPLEX array'
if TYPENAME(DINDGEN(5)) ne "DOUBLE" then ERRORS_ADD, nerr, 'DINDGEN does not yield a DOUBLE array'
if TYPENAME(FINDGEN(5)) ne "FLOAT" then ERRORS_ADD, nerr, 'FINDGEN does not yield a FLOAT array'
if TYPENAME(INDGEN(5)) ne "INT" then ERRORS_ADD, nerr, 'INDGEN does not yield an INT array'
if TYPENAME(LINDGEN(5)) ne "LONG" then ERRORS_ADD, nerr, 'LINDGEN does not yield a LONG array'
if TYPENAME(L64INDGEN(5)) ne "LONG64" then ERRORS_ADD, nerr, 'L64INDGEN does not yield a LONG64 array'
if TYPENAME(SINDGEN(5)) ne "STRING" then ERRORS_ADD, nerr, 'SINDGEN does not yield a STRING array'
if TYPENAME(UINDGEN(5)) ne "UINT" then ERRORS_ADD, nerr, 'UINDGEN does not yield an UINT array'
if TYPENAME(ULINDGEN(5)) ne "ULONG" then ERRORS_ADD, nerr, 'ULINDGEN does not yield an ULONG array'
if TYPENAME(UL64INDGEN(5)) ne "ULONG64" then ERRORS_ADD, nerr, 'UL64INDGEN does not yield an ULONG64 array'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_BY_NAME', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_BY_KEYWORD, cumul_errors, test=test
;
nerr=0
;
;; INDGEN with explicit type keywords
;;
if TYPENAME(INDGEN(5, /BYTE)) ne "BYTE" then ERRORS_ADD, nerr, 'INDGEN(/BYTE) does not yield a BYTE array'
if TYPENAME(INDGEN(5, /COMPLEX)) ne "COMPLEX" then ERRORS_ADD, nerr, 'INDGEN(/COMPLEX) does not yield a COMPLEX array'
if TYPENAME(INDGEN(5, /DCOMPLEX)) ne "DCOMPLEX" then ERRORS_ADD, nerr, 'INDGEN(/DCOMPLEX) does not yield a DCOMPLEX array'
if TYPENAME(INDGEN(5, /DOUBLE)) ne "DOUBLE" then ERRORS_ADD, nerr, 'INDGEN(/DOUBLE) does not yield a DOUBLE array'
if TYPENAME(INDGEN(5, /FLOAT)) ne "FLOAT" then ERRORS_ADD, nerr, 'INDGEN(/FLOAT) does not yield a FLOAT array'
if TYPENAME(INDGEN(5, /L64)) ne "LONG64" then ERRORS_ADD, nerr, 'INDGEN(/L64) does not yield a LONG64 array'
if TYPENAME(INDGEN(5, /LONG)) ne "LONG" then ERRORS_ADD, nerr, 'INDGEN(/LONG) does not yield a LONG array'
if TYPENAME(INDGEN(5, /STRING)) ne "STRING" then ERRORS_ADD, nerr, 'INDGEN(/STRING) does not yield a STRING array'
if TYPENAME(INDGEN(5, /UINT)) ne "UINT" then ERRORS_ADD, nerr, 'INDGEN(/UINT) does not yield an UINT array'
if TYPENAME(INDGEN(5, /UL64)) ne "ULONG64" then ERRORS_ADD, nerr, 'INDGEN(/UL64) does not yield an ULONG64 array'
if TYPENAME(INDGEN(5, /ULONG)) ne "ULONG" then ERRORS_ADD, nerr, 'INDGEN(/ULONG) does not yield an ULONG array'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_BY_KEYWORD', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_N_ELEMENTS, cumul_errors, test=test
;;
nerr=0
;
;; Check correct number of elements in 1-dimensional arrays
;;
if SIZE(BINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'BINDGEN(5) does not yield a 5-element array'
if SIZE(CINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'CINDGEN(5) does not yield a 5-element array'
if SIZE(DCINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'DCINDGEN(5) does not yield a 5-element array'
if SIZE(DINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'DINDGEN(5) does not yield a 5-element array'
if SIZE(FINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'FINDGEN(5) does not yield a 5-element array'
if SIZE(INDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'INDGEN(5) does not yield a 5-element array'
if SIZE(LINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'LINDGEN(5) does not yield a 5-element array'
if SIZE(L64INDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'L64INDGEN(5) does not yield a 5-element array'
if SIZE(SINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'SINDGEN(5) does not yield a 5-element array'
if SIZE(UINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'UINDGEN(5) does not yield a 5-element array'
if SIZE(ULINDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'ULINDGEN(5) does not yield a 5-element array'
if SIZE(UL64INDGEN(5), /N_ELEMENTS) ne 5 then ERRORS_ADD, nerr, 'UL64INDGEN(5) does not yield a 5-element array'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_N_ELEMENTS', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_INCREMENT, cumul_errors, test=test
;
nerr=0
;
;; Various IDL 8.2.1 START and IDL 8.3 INCREMENT tests
;;
if not ARRAY_EQUAL(INDGEN(6, start=5, increment=0.5), [5,5,6,6,7,7]) then ERRORS_ADD, nerr, 'INDGEN(START=5, INCREMENT=0.5) yields wrong result' 
if not ARRAY_EQUAL(FINDGEN(6, start=5, increment=0.5), [5.0,5.5,6.0,6.5,7.0,7.5]) then ERRORS_ADD, nerr, 'FINDGEN(START=5, INCREMENT=0.5) yields wrong result'
if not ARRAY_EQUAL(BINDGEN(6, start=5, increment=4), [5,9,13,17,21,25]) then ERRORS_ADD, nerr, 'BINDGEN(START=5, INCREMENT=4) yields wrong result'
if not ARRAY_EQUAL(UINDGEN(2, start=2018), [2018, 2019]) then ERRORS_ADD, nerr, 'UINDGEN(START=2018) yields wrong result'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_INCREMENT', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_INLINE, cumul_errors, test=test
;
nerr=0
; The same with new inline syntax, a few tricks
;
a=[22:22:0.1]
if not ARRAY_EQUAL(a, [22]) then $
   ERRORS_ADD, nerr, 'a=[22:22:0.1] yields wrong result' 
;
a=[22:32.3:0.2]
if not ARRAY_EQUAL(a, FINDGEN(52,start=22,increment=0.2)) then $
   ERRORS_ADD, nerr, "a=[22:32.3:0.2] yields wrong result" 
;
a=[22:32]
if not ARRAY_EQUAL(a, FINDGEN(11,start=22,increment=1)) then $
   ERRORS_ADD, nerr, "a=[22:32] yields wrong result" 
;
a=[32:22]
if not ARRAY_EQUAL(a, FINDGEN(11,start=32,increment=-1)) then $
   ERRORS_ADD, nerr, "a=[32:22] yields wrong result" 
;
a=['22':32.3:0.2]
if not ARRAY_EQUAL(a, SINDGEN(52,start=22,increment=0.2)) then $
   ERRORS_ADD, nerr, "a=['22':32.3:0.2] yields wrong result" 
;
a=[22:32.3:complex(0.2,0)]
if not ARRAY_EQUAL(a, CINDGEN(52,start=22,increment=0.2)) then $
   ERRORS_ADD, nerr, "a=[22:32.3:complex(0.2,0)] yields wrong result"
;
a=[(3 gt 2) ? 10:20 :100:1] 
if not ARRAY_EQUAL(a, INDGEN(91,start=10,increment=1)) then $
   ERRORS_ADD, nerr, "a=[(3 gt 2) ? 10:20 :100:1] yields wrong result"
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_INLINE', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_SAMPLE_CHECK, cumul_errors, test=test
;
nerr=0
;
input_file=FILE_SEARCH_FOR_TESTSUITE('indgen_sample.sav', /quiet)
if ~FILE_TEST(input_file) then begin
   ERRORS_ADD, nerr, 'the mandatory file <<indgen_sample.sav>> was not found'
   goto, file_not_found
endif
;
;; Is our parallel indgen generation robust? Compare with sample.
RESTORE, input_file             ; defines "sampleSIZE".
;
; to prepare further tests ...
if ISA(made_by) then print, 'File made by : ', made_by
;
; TBC AC 261207 something is broken in the logic of swithcing GDL
; Random ...
; /RAN1 for compatiblity wit IDL8+ random numbers. See dSFMT
if (GDL_IDL_FL() EQ 'GDL') then begin
   b_gdl=RANDOMU(33,1000,/RAN1)*sampleSIZE
endif else begin
   b_gdl=RANDOMU(33,1000)*sampleSIZE
endelse
;
byt_gdl=BINDGEN(sampleSIZE,start=33.122,incr=0.017)
f_gdl=FINDGEN(sampleSIZE,start=33.122,incr=0.017)
i_gdl=INDGEN(sampleSIZE,start=33.122,incr=0.017)
d_gdl=DINDGEN(sampleSIZE,start=33.122,incr=0.017)
u_gdl=UINDGEN(sampleSIZE,start=33.122,incr=0.017)
c_gdl=CINDGEN(sampleSIZE,start=33.122,incr=0.017)
dc_gdl=DCINDGEN(sampleSIZE,start=33.122,incr=0.017)
;
; Compare every element so that errors cannot cancel. Indices and integers
; must match exactly. Floating-point results may differ by one relative
; machine epsilon because fused and separate multiply/add round differently.
eps_f=DOUBLE((MACHAR()).eps)
eps_d=(MACHAR(/DOUBLE)).eps
if ~ARRAY_EQUAL(b, b_gdl) then ERRORS_ADD, nerr, 'Internal logic error, RANDOMU values not equal with IDL'
if ~ARRAY_EQUAL(byt_gdl[b], byt) then ERRORS_ADD, nerr, 'parallel large BINDGEN yields wrong results'
if ~ARRAY_EQUAL(i_gdl[b], i) then ERRORS_ADD, nerr, 'parallel large indgen yields wrong results'
if ~ARRAY_EQUAL(u_gdl[b], u) then ERRORS_ADD, nerr, 'parallel large uindgen yields wrong results'
; Evaluate FLOAT differences in double precision. Requiring LE (rather than
; looking for GT) also rejects unexpected NaNs in these finite samples.
if ~ARRAY_EQUAL(ABS(DOUBLE(f_gdl[b])-DOUBLE(f)) le eps_f*ABS(DOUBLE(f)), 1b) then $
   ERRORS_ADD, nerr, 'parallel large FINDGEN yields wrong results'
if ~ARRAY_EQUAL(ABS(d_gdl[b]-d) le eps_d*ABS(d), 1b) then $
   ERRORS_ADD, nerr, 'parallel large dindgen yields wrong results'
; Check complex components separately; a zero reference component must stay zero.
if ~ARRAY_EQUAL(ABS(DOUBLE(c_gdl[b])-DOUBLE(c)) le eps_f*ABS(DOUBLE(c)), 1b) or $
   ~ARRAY_EQUAL(ABS(DOUBLE(IMAGINARY(c_gdl[b]))-DOUBLE(IMAGINARY(c))) le $
                eps_f*ABS(DOUBLE(IMAGINARY(c))), 1b) then $
   ERRORS_ADD, nerr, 'parallel large CINDGEN yields wrong results'
if ~ARRAY_EQUAL(ABS(DOUBLE(dc_gdl[b])-DOUBLE(dc)) le eps_d*ABS(DOUBLE(dc)), 1b) or $
   ~ARRAY_EQUAL(ABS(IMAGINARY(dc_gdl[b])-IMAGINARY(dc)) le $
                eps_d*ABS(IMAGINARY(dc)), 1b) then $
   ERRORS_ADD, nerr, 'parallel large dCINDGEN yields wrong results'
;
; ----- final ----
;
file_not_found :
BANNER_FOR_TESTSUITE, 'TEST_INDGEN_SAMPLE_CHECK', nerr, /status
ERRORS_CUMUL, cumul_errors, nerr
if KEYWORD_set(test) then STOP
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN_SAMPLE_GENERATE, test=test
;
; for the record: how the sample is made:
;
sampleSIZE=10000000LL
;
; with and without dSFMT, /ran1 in GDL gives same value that default
; in IDL and FL (as tested by AC, 2026-12-07)
if (GDL_IDL_FL() EQ 'GDL') then begin
   b=RANDOMU(33,1000,/RAN1)*sampleSIZE
endif else begin
   b=RANDOMU(33,1000)*sampleSIZE
endelse
;
b_idl=BINDGEN(sampleSIZE,start=33.122,incr=0.017)
f_idl=FINDGEN(sampleSIZE,start=33.122,incr=0.017)
i_idl=INDGEN(sampleSIZE,start=33.122,incr=0.017)
d_idl=DINDGEN(sampleSIZE,start=33.122,incr=0.017)
u_idl=UINDGEN(sampleSIZE,start=33.122,incr=0.017)
c_idl=CINDGEN(sampleSIZE,start=33.122,incr=0.017)
dc_idl=DCINDGEN(sampleSIZE,start=33.122,incr=0.017)
;
byt=b_idl[b]
i=i_idl[b]
d=d_idl[b]
f=f_idl[b]
u=u_idl[b]
c=c_idl[b]
dc=dc_idl[b]
;
made_by=GDL_IDL_FL()
;
SAVE, sampleSIZE, byt,f,d,i,u,c,dc,b, made_by, file="indgen_sample.sav"
;
if KEYWORD_SET(test) then stop
;
end
;
; --------------------------------------------------
;
pro TEST_INDGEN, help=help, test=test, no_exit=no_exit
;
cumul_errors=0
;
TEST_INDGEN_BY_KEYWORD, cumul_errors
TEST_INDGEN_BY_NAME, cumul_errors
TEST_INDGEN_N_ELEMENTS, cumul_errors
TEST_INDGEN_INCREMENT, cumul_errors
TEST_INDGEN_INLINE, cumul_errors
TEST_INDGEN_SAMPLE_CHECK, cumul_errors
;
;TEST_INDGEN_SAMPLE_GENERATE, cumul_errors
;
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_INDGEN', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
