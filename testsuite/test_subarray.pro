;
; Testing subarray extraction b = a[ranges] (r-value), for all
; the "regular" subscripts: ranges, strides, '*', scalars, in 1 to 4 dims,
; small arrays and big ones (parallel path when OpenMP is on).
;
; The expected result is computed independently: the linear indices are
; built by hand (start + stride * counter, dimension by dimension), then
; a[indices] is used (index-array subscript, another code path).
;
; ------------------------------------------------
; spec[*,d] = [start, end, stride] for dimension d;
; stride = 0 means a scalar subscript (start), stride = -1 means '*'.
;
function TEST_SUBARRAY_EXPR, spec
if size(spec, /n_dim) eq 1 then ndim = 1 else ndim = (size(spec, /dim))[1]
txt = strarr(ndim)
for d = 0, ndim-1 do begin
   s = spec[0, d] & e = spec[1, d] & st = spec[2, d]
   case st of
      -1: txt[d] = '*'
      0: txt[d] = strtrim(s, 2)
      else: txt[d] = strtrim(s, 2)+':'+strtrim(e, 2)+':'+strtrim(st, 2)
   endcase
endfor
return, '['+strjoin(txt, ',')+']'
end
;
; ------------------------------------------------
;
function TEST_SUBARRAY_INDICES, dims, spec
ndim = n_elements(dims)
idx = [0L]
mult = 1L
for d = 0, ndim-1 do begin
   s = spec[0, d] & e = spec[1, d] & st = spec[2, d]
   case st of
      -1: v = lindgen(dims[d])
      0: v = [long(s)]
      else: v = s + st * lindgen((e - s) / st + 1)
   endcase
   n = n_elements(idx)
   new = lonarr(n * n_elements(v))
   for k = 0L, n_elements(v)-1 do new[k*n] = idx + v[k] * mult
   idx = new
   mult = mult * dims[d]
endfor
return, idx
end
;
; ------------------------------------------------
;
pro TEST_SUBARRAY_ONE, a, spec, nb_errors, label, verbose=verbose
;
expr = TEST_SUBARRAY_EXPR(spec)
ok = EXECUTE('b = a'+expr)
if ~ok then begin
   ERRORS_ADD, nb_errors, label+expr+' : subscript refused'
   return
endif
expected = a[TEST_SUBARRAY_INDICES(size(a, /dim), spec)]
if n_elements(b) NE n_elements(expected) then begin
   ERRORS_ADD, nb_errors, label+expr+' : wrong number of elements'
   return
endif
if ~ARRAY_EQUAL(reform(b, n_elements(b)), expected) then $
   ERRORS_ADD, nb_errors, label+expr+' : wrong values'
if KEYWORD_SET(verbose) then print, label+expr, n_elements(b)
end
;
; ------------------------------------------------
;
pro TEST_SUBARRAY_SMALL, cumul_errors, verbose=verbose
;
nb_errors = 0
;
specs1 = list([0,9,1], [2,8,1], [0,9,3], [1,8,2], [9,9,1], [-1,0,-1])
specs2 = list([[-1,0,-1],[2,0,0]], [[-1,0,-1],[1,3,1]], [[2,0,0],[-1,0,-1]], $
              [[1,5,1],[1,3,1]], [[0,6,2],[-1,0,-1]], [[1,5,2],[1,4,3]], $
              [[0,6,1],[1,3,1]], [[6,0,0],[0,4,2]], [[-1,0,-1],[-1,0,-1]])
specs3 = list([[-1,0,-1],[-1,0,-1],[2,0,0]], [[-1,0,-1],[2,0,0],[-1,0,-1]], $
              [[2,0,0],[-1,0,-1],[-1,0,-1]], [[-1,0,-1],[1,3,1],[1,2,1]], $
              [[0,5,2],[1,4,2],[0,3,3]], [[2,0,0],[3,0,0],[-1,0,-1]], $
              [[0,5,1],[0,4,1],[3,0,0]])
specs4 = list([[-1,0,-1],[-1,0,-1],[-1,0,-1],[1,0,0]], $
              [[1,2,1],[-1,0,-1],[2,4,1],[-1,0,-1]], $
              [[0,3,2],[-1,0,-1],[1,4,2],[0,0,0]])
all_specs = list(specs1, specs2, specs3, specs4)
all_dims = list([10], [7,5], [6,5,4], [4,3,5,2])
;
types = [1, 2, 3, 4, 5, 6, 7, 9, 12, 13, 14, 15]
foreach t, types do begin
   for r = 0, 3 do begin
      dims = all_dims[r]
      v = lindgen(dims) mod 97 + 3
      if t eq 7 then a = reform(string(v, format='(I0)'), dims) else a = fix(v, type=t)
      foreach spec, all_specs[r] do $
         TEST_SUBARRAY_ONE, a, spec, nb_errors, 'type '+strtrim(t,2)+' ', verbose=verbose
   endfor
endforeach
;
; size-1 dimensions (merged/dropped internally)
c = lindgen(1, 5, 1, 3)
TEST_SUBARRAY_ONE, c, [[-1,0,-1],[1,3,1],[-1,0,-1],[2,0,0]], nb_errors, '1x5x1x3 ', verbose=verbose
TEST_SUBARRAY_ONE, c, [[0,0,0],[-1,0,-1],[0,0,0],[-1,0,-1]], nb_errors, '1x5x1x3 ', verbose=verbose
;
BANNER_FOR_TESTSUITE, 'TEST_SUBARRAY_SMALL', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
end
;
; ------------------------------------------------
; more than 100000 elements: parallel path when GDL uses OpenMP
;
pro TEST_SUBARRAY_BIG, cumul_errors, verbose=verbose
;
nb_errors = 0
;
a = lindgen(1000, 400)
TEST_SUBARRAY_ONE, a, [[-1,0,-1],[100,299,1]], nb_errors, 'big ', verbose=verbose
TEST_SUBARRAY_ONE, a, [[100,899,1],[-1,0,-1]], nb_errors, 'big ', verbose=verbose
TEST_SUBARRAY_ONE, a, [[1,997,2],[-1,0,-1]], nb_errors, 'big ', verbose=verbose
TEST_SUBARRAY_ONE, a, [[-1,0,-1],[0,399,2]], nb_errors, 'big ', verbose=verbose
;
a = float(lindgen(100, 100, 30))
TEST_SUBARRAY_ONE, a, [[-1,0,-1],[-1,0,-1],[5,25,1]], nb_errors, 'big3d ', verbose=verbose
TEST_SUBARRAY_ONE, a, [[10,89,1],[-1,0,-1],[0,29,2]], nb_errors, 'big3d ', verbose=verbose
TEST_SUBARRAY_ONE, a, [[-1,0,-1],[0,99,3],[-1,0,-1]], nb_errors, 'big3d ', verbose=verbose
;
; one long strided run
a = lindgen(1000000)
TEST_SUBARRAY_ONE, a, [3,999999,3], nb_errors, 'big1d ', verbose=verbose
;
BANNER_FOR_TESTSUITE, 'TEST_SUBARRAY_BIG', nb_errors, /status
ERRORS_CUMUL, cumul_errors, nb_errors
end
;
; ------------------------------------------------
;
pro TEST_SUBARRAY, help=help, verbose=verbose, no_exit=no_exit, test=test
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_SUBARRAY, help=help, verbose=verbose, $'
   print, '                   no_exit=no_exit, test=test'
   return
endif
;
nb_errors = 0
;
TEST_SUBARRAY_SMALL, nb_errors, verbose=verbose
TEST_SUBARRAY_BIG, nb_errors, verbose=verbose
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_SUBARRAY', nb_errors
;
if (nb_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
