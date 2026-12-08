;
; GD 2023-Dec
;
; no a test, really. Just a suggestion for test, plus the fact
; that it exercises the coverage.
;
; ----------------------------------------------------
; Modifications history :
;
; 2024-Jan-26 : AC. Return 77 if no Eigen3.
; 2026-Dec-07 : dasergatskov. Exact SPRSIN/FULSTR round trip
;               (empty rows and columns, values on the threshold,
;               4-argument SPRSIN)
; 2026-Dec-08 : AC. Add a basic test on FULSTR()
;
; ----------------------------------------------------
;
pro TEST_SPARSE_NOT_READY, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
tol=1e-6
;
if (GDL_IDL_FL() EQ 'GDL') then begin
   MESSAGE,/info, 'This is just not ready for GDL !!'
   MESSAGE,/info, 'Please contribute or contact the team !!'
   return
endif
;
; in GDL, we re not ready with SPRSIN( /COLUMN)
;
A = [[ 1.0,  2.0,  0.0], $
     [ 0.0,  3.0,  4.0], $
     [ 5.0,  0.0,  6.0]]
At=TRANSPOSE(A)
; Conversion sparse : not working now in GDL
S = SPRSIN(At, /COLUMN)
; reconstruction
B = FULSTR(S)
if TOTAL(ABS(A-B)) NE 0 then ERRORS_ADD, nb_errors, 'FAIL: /column'
;
; in GDL, we do accept no square matrix ...
;
A = [[ 1.0,  2.0,  0.0,  4.0], $
     [ 0.0,  3.0,  5.0,  0.0], $
     [ 6.0,  0.0,  7.0,  8.0]]
CATCH, ERR
S = SPRSIN(A)
if err eq 0 then begin
   print, 'FAIL: rectangular matrix accepted'
endif else begin
   print, 'PASS: rectangular matrix rejected'
endelse
CATCH, /CANCEL
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_SPARSE_NOT_READY', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_set(test) then STOP
;
end
;
; ----------------------------------------------------
;
pro TEST_SPARSE_CONSISTANCY, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
tol=1e-6
;
; please note : because we are working without
; numerical operation, 0 is 0 !
;
; Empty matrix (all zeros)
A = FLTARR(4,4)
S = SPRSIN(A)
B = FULSTR(S)
if TOTAL(ABS(A-B)) NE 0 then ERRORS_ADD, nb_errors, 'FAIL: zero matrix'
;
; Identity matrix
A = IDENTITY(12)
S = SPRSIN(A)
B = FULSTR(S)
if TOTAL(ABS(A-B)) NE 0 then ERRORS_ADD, nb_errors, 'FAIL: identity matrix'
;
; Threshold handling
A = [[1.0, 0.001, 0.0], $
     [0.002, 2.0, 0.003], $
     [0.0, 0.004, 3.0]]
S = SPRSIN(A, THRESH=0.005)
B = FULSTR(S)
expected = [[1.0, 0.0, 0.0], $
            [0.0, 2.0, 0.0], $
            [0.0, 0.0, 3.0]]
if TOTAL(ABS(b-expected)) GT tol then ERRORS_ADD, nb_errors, 'FAIL: threshold'
;
; Negative values
A = [[1.0, -2.0, 0.0], $
     [-3.0, 4.0, -5.0], $
     [0.0, -6.0, 7.0]]
S = SPRSIN(A)
B = FULSTR(S)
if TOTAL(ABS(A-B)) NE 0 then ERRORS_ADD, nb_errors, 'FAIL: negative values'
;
; Double precision
A = DBLARR(3,3)
A[0,0] = 1D0
A[0,1] = 1D-12
A[1,0] = -1D-13
A[1,1] = 2D0
A[2,2] = 3D0
;
S = SPRSIN(A)
B = FULSTR(S)
;
IF TOTAL(ABS(A-B)) GT 1D-15 then ERRORS_ADD, nb_errors, 'FAIL: double precision'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_SPARSE_CONSISTANCY', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_set(test) then STOP
;
end
;
; ----------------------------------------------------
;
pro TEST_SPARSE_FULSTR, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
tol=1e-6
;
; In fact we generate a Indetity Matrix ...
cols = [0, 1, 2, 3, 4]
rows = [0, 1, 2, 3, 4]
values = [1.0, 1.0, 1.0, 1.0, 1.0]
;
sparse = SPRSIN(cols, rows, values, 5)
; Restore full matrix
res = FULSTR(sparse)
;
expected=IDENTITY(5, /double)
expsize=SIZE(expected)
;
if ~ARRAY_EQUAL(SIZE(res,/dim),SIZE(expected,/dim)) then begin
   txt='Dimensions of expanded matrix with FULSTR() is not OK'
   ERRORS_ADD, nb_errors, txt
endif
if ~ARRAY_EQUAL(SIZE(res),SIZE(expected)) then begin
   txt='One field in SIZE() of expanded matrix with FULSTR() is not OK'
   ERRORS_ADD, nb_errors, txt
endif
if (ABS(TOTAL(res-expected)) GT tol) then begin
   txt='Expanded matrix with FULSTR() is not equal (tol) to expected Identity !'
   ERRORS_ADD, nb_errors, txt
endif
if ~ARRAY_EQUAL(res,expected) then begin
   txt='Expanded matrix with FULSTR() is not equal (num) to expected Identity !'
   ERRORS_ADD, nb_errors, txt
endif
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_SPARSE_FULSTR', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_set(test) then STOP
;
end
;
; ----------------------------------------------------
;
pro TEST_SPARSE_MATRIX_MULTIPLY, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
tol=1e-6
;
a = [[ 2.0,  1.0,  1.0], $
     [ 4.0, -6.0,  0.0], $
     [-2.0,  7.0,  2.0]]
;
z=SPRSIN(a, thresh=0.5)
zz=SPRSTP(z)
q=FULSTR(z)
;
if (ABS(TOTAL(a-q)) gt tol) then ERRORS_ADD, nb_errors, 'Relicat 1 is too large'
;;
res=SPRSAB(z,zz)
result=FULSTR(res)
;
if (ABS(TOTAL(result)-29.) GT tol) then $
   ERRORS_ADD, nb_errors, 'Relicat 2 is too large'
if (ABS(TOTAL(sprsax(z,[1,1,1]))-9.) GT tol) then $
   ERRORS_ADD, nb_errors, 'Relicat 3 is too large'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_SPARSE_MATRIX_MULTIPLY', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_set(test) then STOP
;
end
;
; ----------------------------------------------------
;
; Exact round trip: empty first/last rows, an empty column,
; and values equal to and below the threshold.
;
pro TEST_SPARSE_MATRIX_SPRSIN, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
;
a = [[ 0.0, 0.0, 0.0,  0.0,  0.0], $
     [ 0.0, 1.5, 0.0,  0.25, 3.0], $
     [ 0.5, 0.0, 0.0,  0.0, -7.0], $
     [ 0.0, 0.0, 0.0, -0.5,  0.0], $
     [ 0.0, 0.0, 0.0,  0.0,  0.0]]
expected = a * (ABS(a) GE 0.5)
z = SPRSIN(a, thresh=0.5)
if ~ARRAY_EQUAL(FULSTR(z), expected) then $
   ERRORS_ADD, nb_errors, 'SPRSIN/FULSTR with thresh=0.5'
x = [1., 2, 3, 4, 5]
if ~ARRAY_EQUAL(SPRSAX(z, x), REFORM(expected ## TRANSPOSE(x))) then $
   ERRORS_ADD, nb_errors, 'SPRSAX after SPRSIN with thresh=0.5'
;
if ~ARRAY_EQUAL(FULSTR(SPRSIN(FLTARR(4, 4))), FLTARR(4, 4)) then $
   ERRORS_ADD, nb_errors, 'SPRSIN of a zero matrix'
;
; larger matrix, last rows empty
n = 300
b = FLTARR(n, n)
i = LINDGEN(n)
b[(7 * i) MOD n, i] = -(i + 1) / 2.
b[i, i] = i + 1
b[*, n - 10:*] = 0
if ~ARRAY_EQUAL(FULSTR(SPRSIN(b)), b) then $
   ERRORS_ADD, nb_errors, 'SPRSIN/FULSTR of a 300x300 matrix'
;
; 4-argument form, rows with different numbers of elements
expected = FLTARR(2, 2)
expected[0, 0] = 1
if ~ARRAY_EQUAL(FULSTR(SPRSIN([0], [0], [1.], 2)), expected) then $
   ERRORS_ADD, nb_errors, 'FULSTR of 4-argument SPRSIN, 2x2'
cols = [0, 2, 1, 3, 0]
rows = [0, 0, 1, 1, 3]
vals = [1., 2, 3, 4, 5]
expected = FLTARR(4, 4)
expected[cols, rows] = vals
if ~ARRAY_EQUAL(FULSTR(SPRSIN(cols, rows, vals, 4)), expected) then $
   ERRORS_ADD, nb_errors, 'FULSTR of 4-argument SPRSIN, 4x4'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_SPARSE_MATRIX_SPRSIN', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_set(test) then STOP
;
end
;
; ----------------------------------------------------
;
pro TEST_SPARSE_MATRIX_SOLVE, cumul_errors, test=test, verbose=verbose
;
nb_errors=0
tol=1e-6
;
a = [[ 2.0,  1.0,  1.0], $
     [ 4.0, -6.0,  0.0], $
     [-2.0,  7.0,  2.0]]
  
aludc=a
LUDC, aludc, index
b = [3,-8.0,10]
x = LUSOL(aludc, index, b)
r= LINBCG(SPRSIN(a), B, X)
;
if (ABS(TOTAL(r-x)) GT tol) then $
   ERRORS_ADD, nb_errors, 'Relicat Mat. Solve is too large'
;
; ----- final ----
;
BANNER_FOR_TESTSUITE, 'TEST_SPARSE_MATRIX_SOLVE', nb_errors, /short
ERRORS_CUMUL, cumul_errors, nb_errors
if KEYWORD_set(test) then STOP
;
end
;
; ----------------------------------------------------
;
pro TEST_SPARSE_MATRIX, help=help, test=test, no_exit=no_exit, verbose=verbose
;
FORWARD_FUNCTION EIGEN_EXISTS
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_SPARSE_MATRIX, help=help, test=test, $'
   print, '                        no_exit=no_exit, verbose=verbose'
   return
endif
;
DEFSYSV, '!gdl', exists=is_it_gdl
if (is_it_gdl) then begin 
   if ~EIGEN_EXISTS() then begin
      MESSAGE, /continue, 'This test cannot be run because'
      MESSAGE, /continue, 'GDL was compiled without EIGEN3 support'
      EXIT, status=77
   endif
endif
;
cumul_errors=0
;
TEST_SPARSE_NOT_READY, cumul_errors, test=test, verbose=verbose
TEST_SPARSE_CONSISTANCY, cumul_errors, test=test, verbose=verbose
TEST_SPARSE_FULSTR, cumul_errors, test=test, verbose=verbose
TEST_SPARSE_MATRIX_MULTIPLY, cumul_errors, test=test, verbose=verbose
TEST_SPARSE_MATRIX_SPRSIN, cumul_errors, test=test, verbose=verbose
TEST_SPARSE_MATRIX_SOLVE, cumul_errors, test=test, verbose=verbose
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_SPARSE_MATRIX', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;

end
