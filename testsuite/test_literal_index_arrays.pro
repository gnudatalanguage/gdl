;
; Literal index arrays (a[[0,1],[2,3]]) must give the same result as
; index arrays held in variables (a[i,j]), in every mix of subscripts.
;
; Dec 2026
;
; A literal index array compiles to CArrayIndexIndexed, a variable to
; ArrayIndexIndexed. Since 2012 the two classes are siblings, but the
; indexing code cast the first one to the second. Release builds gave
; the right result by accident (same member layout); builds with
; assertions on aborted in AllIxAllIndexedT (allix.cpp).
; LIST subscripts and the Range argument of REPLICATE_INPLACE are made
; CArrayIndexIndexed at run time, also from variables.
;
; elements a[i[p], j[q], k[r]] of a = LINDGEN(7,5,4), as an
; [n_elements(i), n_elements(j), n_elements(k)] array
function literal_ix_grid, i, j, k
  kk = n_elements(k) eq 0 ? [0] : k
  res = lonarr(n_elements(i), n_elements(j), n_elements(kk))
  for r=0, n_elements(kk)-1 do for q=0, n_elements(j)-1 do $
    res[*, q, r] = i + 7*j[q] + 35*kk[r]
  return, res
end

; got: literal subscripts, ref: the same subscripts in variables,
; expect: the values (dimensions are taken from ref)
pro literal_ix_check, errors, label, got, ref, expect
  if ~array_equal(size(got), size(ref)) then $
    errors_add, errors, label + ': size differs from variable subscripts'
  if ~array_equal(got, ref) || ~array_equal(got, expect) then $
    errors_add, errors, label + ': wrong values'
end

; got/ref: orig after assigning value with literal/variable subscripts
; to the elements at the 1-D indices expect
pro literal_ix_check_assign, errors, label, got, ref, orig, expect, value
  want = orig
  want[expect] = value
  if ~array_equal(got, ref) then $
    errors_add, errors, label + ': differs from variable subscripts'
  if ~array_equal(got, want) then $
    errors_add, errors, label + ': wrong elements assigned'
end

pro literal_ix_read, errors
  a = lindgen(7,5,4)
  a2 = lindgen(7,5)

  ; one subscript
  i = [3,10,30]
  literal_ix_check, errors, '[i]', a2[[3,10,30]], a2[i], i
  i = [[1,2],[3,4]]
  literal_ix_check, errors, '[i] 2-D', a2[[[1,2],[3,4]]], a2[i], i
  i = [5]
  literal_ix_check, errors, '[i] 1 element', a2[[5]], a2[i], i

  ; all subscripts are arrays
  i = [0,1,2,3] & j = [1,2,3,4]
  literal_ix_check, errors, '[i,j]', a2[[0,1,2,3],[1,2,3,4]], a2[i,j], i+7*j
  literal_ix_check, errors, '[i,j var]', a2[[0,1,2,3],j], a2[i,j], i+7*j
  literal_ix_check, errors, '[i var,j]', a2[i,[1,2,3,4]], a2[i,j], i+7*j
  i = [[0,1],[2,3]] & j = [[1,2],[3,4]]
  literal_ix_check, errors, '[i,j] 2-D', a2[[[0,1],[2,3]],[[1,2],[3,4]]], $
    a2[i,j], i+7*j
  i = [0,6] & j = [1,4] & k = [2,3]
  literal_ix_check, errors, '[i,j,k]', a[[0,6],[1,4],[2,3]], a[i,j,k], $
    i+7*j+35*k
  i = [2] & j = [3]
  literal_ix_check, errors, '[i,j] 1 element', a2[[2],[3]], a2[i,j], 23
  i = [-1,0,9] & j = [1,7,2]
  literal_ix_check, errors, '[i,j] clipped', a2[[-1,0,9],[1,7,2]], $
    a2[i,j], [7,28,20]
  ; more array subscripts than dimensions
  v = lindgen(7)
  i = [1,2] & j = [0,0]
  literal_ix_check, errors, 'vector [i,j]', v[[1,2],[0,0]], v[i,j], i

  ; A scalar has rank zero but still contributes a value for every subscript.
  s = 42L
  i = [0,0] & j = i
  got = s[[0,0],[0,0]]
  literal_ix_check, errors, 'scalar [i,j]', got, s[i,j], [42L,42L]
  if ~array_equal(size(got), size([42L,42L])) then $
    errors_add, errors, 'scalar [i,j]: expected a two-element LONG vector'

  ; one array subscript, one varying dimension
  i = [0,2,4]
  literal_ix_check, errors, '[i,3]', a2[[0,2,4],3], a2[i,3], $
    literal_ix_grid(i,3)
  literal_ix_check, errors, '[2,i]', a2[2,[0,2,4]], a2[2,i], $
    literal_ix_grid(2,i)
  i = [1,5]
  literal_ix_check, errors, '[i,2,3]', a[[1,5],2,3], a[i,2,3], $
    literal_ix_grid(i,2,3)
  i = [0,4]
  literal_ix_check, errors, '[1,i,3]', a[1,[0,4],3], a[1,i,3], $
    literal_ix_grid(1,i,3)
  i = [0,3]
  literal_ix_check, errors, '[1,2,i]', a[1,2,[0,3]], a[1,2,i], $
    literal_ix_grid(1,2,i)

  ; one-element array subscripts
  i = [2]
  literal_ix_check, errors, '[[2],1:3]', a2[[2],1:3], a2[i,1:3], $
    literal_ix_grid(2,[1,2,3])
  literal_ix_check, errors, '[1:3,[2]]', a2[1:3,[2]], a2[1:3,i], $
    literal_ix_grid([1,2,3],2)
  literal_ix_check, errors, '[[2],3]', a2[[2],3], a2[i,3], 23
  i = [1] & k = [0,3]
  literal_ix_check, errors, '[[1],1:2,k]', a[[1],1:2,[0,3]], a[i,1:2,k], $
    literal_ix_grid(1,[1,2],k)

  ; arrays and ranges, 2 dimensions
  i = [0,2,4]
  literal_ix_check, errors, '[i,1:3]', a2[[0,2,4],1:3], a2[i,1:3], $
    literal_ix_grid(i,[1,2,3])
  literal_ix_check, errors, '[1:3,i]', a2[1:3,[0,2,4]], a2[1:3,i], $
    literal_ix_grid([1,2,3],i)
  i = [1,3]
  literal_ix_check, errors, '[*,i]', a2[*,[1,3]], a2[*,i], $
    literal_ix_grid(lindgen(7),i)
  literal_ix_check, errors, '[i,*]', a2[[1,3],*], a2[i,*], $
    literal_ix_grid(i,lindgen(5))
  i = [0,6]
  literal_ix_check, errors, '[i,0:4:2]', a2[[0,6],0:4:2], a2[i,0:4:2], $
    literal_ix_grid(i,[0,2,4])

  ; arrays and ranges, 3 dimensions
  i = [0,2] & k = [1,3]
  literal_ix_check, errors, '[i,1:3,k]', a[[0,2],1:3,[1,3]], a[i,1:3,k], $
    literal_ix_grid(i,[1,2,3],k)
  j = [1,3]
  literal_ix_check, errors, '[*,j,2:3]', a[*,[1,3],2:3], a[*,j,2:3], $
    literal_ix_grid(lindgen(7),j,[2,3])
  i = [0,2,4] & j = [1,3]
  literal_ix_check, errors, '[i,j,*]', a[[0,2,4],[1,3],*], a[i,j,*], $
    literal_ix_grid(i,j,lindgen(4))
end

pro literal_ix_assign, errors
  a = lindgen(7,5,4)
  a2 = lindgen(7,5)

  b = 42L & c = b
  i = [0,0] & j = i
  b[[0,0],[0,0]] = [100L,101L]
  c[i,j] = [100L,101L]
  if b ne 101L || c ne 101L then $
    errors_add, errors, 'scalar [i,j]=: expected the last assigned value'

  i = [3,10,30]
  b = a2 & b[[3,10,30]] = -1
  c = a2 & c[i] = -1
  literal_ix_check_assign, errors, '[i]=', b, c, a2, i, -1

  i = [0,1,2,3] & j = [1,2,3,4]
  b = a2 & b[[0,1,2,3],[1,2,3,4]] = -1
  c = a2 & c[i,j] = -1
  literal_ix_check_assign, errors, '[i,j]=', b, c, a2, i+7*j, -1

  b = a2 & b[[0,1,2,3],[1,2,3,4]] = [-1,-2,-3,-4]
  c = a2 & c[i,j] = [-1,-2,-3,-4]
  literal_ix_check_assign, errors, '[i,j]=array', b, c, a2, i+7*j, [-1,-2,-3,-4]

  i = [0,6] & j = [1,4] & k = [2,3]
  b = a & b[[0,6],[1,4],[2,3]] = -1
  c = a & c[i,j,k] = -1
  literal_ix_check_assign, errors, '[i,j,k]=', b, c, a, i+7*j+35*k, -1

  i = [0,2,4]
  b = a2 & b[[0,2,4],3] = [-1,-2,-3]
  c = a2 & c[i,3] = [-1,-2,-3]
  literal_ix_check_assign, errors, '[i,3]=', b, c, a2, literal_ix_grid(i,3), $
    [-1,-2,-3]

  b = a2 & b[[0,2,4],1:3] = -1
  c = a2 & c[i,1:3] = -1
  literal_ix_check_assign, errors, '[i,1:3]=', b, c, a2, $
    literal_ix_grid(i,[1,2,3]), -1

  b = a2 & b[1:3,[0,2,4]] = -1
  c = a2 & c[1:3,i] = -1
  literal_ix_check_assign, errors, '[1:3,i]=', b, c, a2, $
    literal_ix_grid([1,2,3],i), -1

  i = [2]
  b = a2 & b[[2],1:3] = -1
  c = a2 & c[i,1:3] = -1
  literal_ix_check_assign, errors, '[[2],1:3]=', b, c, a2, $
    literal_ix_grid(2,[1,2,3]), -1

  i = [0,2] & k = [1,3]
  b = a & b[[0,2],1:3,[1,3]] = -1
  c = a & c[i,1:3,k] = -1
  literal_ix_check_assign, errors, '[i,1:3,k]=', b, c, a, $
    literal_ix_grid(i,[1,2,3],k), -1
end

pro literal_ix_struct, errors
  a2 = lindgen(7,5)
  i = [0,1,2,3] & j = [1,2,3,4]

  s = {t: a2}
  literal_ix_check, errors, 's.t[i,j]', s.t[[0,1,2,3],[1,2,3,4]], s.t[i,j], $
    i+7*j
  s.t[[0,1,2,3],[1,2,3,4]] = -1
  c = a2 & c[i,j] = -1
  literal_ix_check_assign, errors, 's.t[i,j]=', s.t, c, a2, i+7*j, -1

  sa = replicate({x: 0L}, 7, 5)
  sa.x = a2
  literal_ix_check, errors, 'sa[i,j].x', sa[[0,1,2,3],[1,2,3,4]].x, $
    sa[i,j].x, i+7*j
  sa[[0,1,2,3],[1,2,3,4]].x = -1
  literal_ix_check_assign, errors, 'sa[i,j].x=', sa.x, c, a2, i+7*j, -1
end

pro literal_ix_assoc, errors
  ; IDL can return the wrong bytes on repeated reads of Saturn.jpg (?!),
  ; even with POINT_LUN and READU alone.
  ; Write three 7x5 LONG records with each value equal to its linear index.
  stamp = strtrim(string(systime(1), format='(F24.6)'), 2)
  path = filepath('literal_ix_' + stamp + '.bin', /tmp)
  if file_test(path) then message, 'Temporary file already exists: ' + path
  openw, lun, path, /get_lun, /delete
  catch, err
  if err ne 0 then begin
    catch, /cancel
    msg = !error_state.msg
    free_lun, lun
    errors_add, errors, 'assoc: ' + msg
    return
  endif

  writeu, lun, lindgen(7,5,3)
  point_lun, lun, 0
  r = assoc(lun, lonarr(7,5))
  i = [1,4] & j = [1,2]
  literal_ix_check, errors, 'assoc [i,1]', r[[1,4],1], r[i,1], 35L+i
  literal_ix_check, errors, 'assoc [i,j,1]', r[[1,4],[1,2],1], r[i,j,1], $
    35L+i+7*j
  literal_ix_check, errors, 'assoc [i,2:3,2]', r[[1,4],2:3,2], r[i,2:3,2], $
    literal_ix_grid(i,[2,3],2)
  catch, /cancel
  free_lun, lun
end

pro literal_ix_list, errors
  a2 = lindgen(7,5)

  ; list elements
  l = list(10,11,12,13,14)
  i = [0,2,4]
  x = l[[0,2,4]]
  y = l[i]
  if n_elements(x) ne 3 || ~array_equal(x.toarray(), [10,12,14]) || $
    ~array_equal(x.toarray(), y.toarray()) then errors_add, errors, 'list[i]'
  z = l[[3]]
  if ~obj_isa(z, 'LIST') || n_elements(z) ne 1 || z[0] ne 13 then $
    errors_add, errors, 'list[[3]]'
  obj_destroy, [l, x, y, z]

  ; subscripts of an array element (ref: the same on the array itself)
  l = list(a2, 'a')
  i = [0,2,4]
  literal_ix_check, errors, 'list[0,i,3]', l[0,[0,2,4],3], a2[i,3], $
    literal_ix_grid(i,3)
  literal_ix_check, errors, 'list[0,3,i]', l[0,3,[0,2,4]], a2[3,i], $
    literal_ix_grid(3,i)
  literal_ix_check, errors, 'list[0,i,1:3]', l[0,[0,2,4],1:3], a2[i,1:3], $
    literal_ix_grid(i,[1,2,3])
  i = [1,3]
  literal_ix_check, errors, 'list[0,i,*]', l[0,[1,3],*], a2[i,*], $
    literal_ix_grid(i,lindgen(5))
  i = [[1,2],[3,4]]
  literal_ix_check, errors, 'list[0,i] 2-D', l[0,[[1,2],[3,4]]], a2[i], i
  i = [0,1,2,3] & j = [1,2,3,4]
  literal_ix_check, errors, 'list[0,i,j]', l[0,[0,1,2,3],[1,2,3,4]], $
    a2[i,j], i+7*j
  literal_ix_check, errors, 'list[0,i,j] variables', l[0,i,j], a2[i,j], i+7*j

  l[0,[0,1,2,3],[1,2,3,4]] = -1
  c = a2 & c[i,j] = -1
  literal_ix_check_assign, errors, 'list[0,i,j]=', l[0], c, a2, i+7*j, -1
  i = [0,2,4]
  l[0,[0,2,4],1:3] = -2
  c[i,1:3] = -2
  want = a2 & want[[0,1,2,3]+7*[1,2,3,4]] = -1
  literal_ix_check_assign, errors, 'list[0,i,1:3]=', l[0], c, want, $
    literal_ix_grid(i,[1,2,3]), -2
  obj_destroy, l
end

pro literal_ix_replicate_inplace, errors
  ; the Range subscript is checked strictly
  a = lonarr(7,5)
  replicate_inplace, a, 9L, 1, [0,0], 2, [1,3]
  want = lonarr(7,5) & want[literal_ix_grid(lindgen(7),[1,3])] = 9
  if ~array_equal(a, want) then errors_add, errors, 'replicate_inplace D2=2'

  a = lonarr(7,5)
  replicate_inplace, a, 9L, 2, [0,0], 1, [2,5]
  want = lonarr(7,5) & want[literal_ix_grid([2,5],lindgen(5))] = 9
  if ~array_equal(a, want) then errors_add, errors, 'replicate_inplace D2=1'

  a = lonarr(7,5,4)
  replicate_inplace, a, 9L, 2, [1,0,2], 3, [0,3]
  want = lonarr(7,5,4) & want[literal_ix_grid(1,lindgen(5),[0,3])] = 9
  if ~array_equal(a, want) then errors_add, errors, 'replicate_inplace 3-D'

  a = lonarr(7,5)
  msg = ''
  catch, err
  if err eq 0 then replicate_inplace, a, 9L, 1, [0,0], 2, [1,7] $
  else msg = !error_state.msg
  catch, /cancel
  if strpos(msg, 'out of range') lt 0 then $
    errors_add, errors, 'replicate_inplace Range out of range: ' + msg
end

pro test_literal_index_arrays, help=help, no_exit=no_exit, test=test
  if keyword_set(help) then begin
    print, 'pro TEST_LITERAL_INDEX_ARRAYS, help=help, no_exit=no_exit, test=test'
    return
  endif
  errors = 0
  literal_ix_read, errors
  literal_ix_assign, errors
  literal_ix_struct, errors
  literal_ix_assoc, errors
  literal_ix_list, errors
  literal_ix_replicate_inplace, errors
  banner_for_testsuite, 'TEST_LITERAL_INDEX_ARRAYS', errors
  if errors gt 0 && ~keyword_set(no_exit) then exit, status=1
  if keyword_set(test) then stop
end
