;
; Assignments to ranges copy whole rows. The result must be the same as
; an assignment to the elements one by one.
;
; ---------------------------------------------------------------
; Modifications history :
;
; 2026-12-21 : initial version
; 2026-12-22 : what is different or not known in IDL is in BLOCK_CHECK_GDL
; 2026-12-22 : multidimensional inserts and shared memory views
; 2026-12-23 : small tags, one-element destinations and IDL 9.0 comparisons
;
; ---------------------------------------------------------------
;
pro BLOCK_CHECK, v, ranges, right, errors
; index is an array with the position of each element of v
index=LINDGEN(SIZE([v], /dimensions))
if ~EXECUTE('positions=index['+ranges+']') then begin
   ERRORS_ADD, errors, 'cannot read ['+ranges+']'
   return
endif
wanted=v
n=N_ELEMENTS(positions)
for i=0L, n-1 do wanted[positions[i]]=(N_ELEMENTS(right) EQ 1) ? right[0] : right[i]
if ~EXECUTE('v['+ranges+']=right') then ERRORS_ADD, errors, 'error for ['+ranges+']' $
else if ~ARRAY_EQUAL(v, wanted) then ERRORS_ADD, errors, TYPENAME(v)+'['+ranges+']'
end
;
; a and b use the same shared memory, c the first elements of it.
pro BLOCK_CHECK_SHARED, a, b, c, text, errors
n=N_ELEMENTS(a)
up=LINDGEN(n)
down=REVERSE(up)
a[0]=up
a[down]=b
if ~ARRAY_EQUAL(a, up < down) then ERRORS_ADD, errors, text+' : a[i]=b'
a[0]=down
a[b]=a
if ~ARRAY_EQUAL(a, up > down) then ERRORS_ADD, errors, text+' : a[b]=a'
a[0]=up
a[1:n-2]=c
if ~ARRAY_EQUAL(a, [LONARR(n-1),n-1]) then ERRORS_ADD, errors, text+' : a[1:n-2]=c'
end
;
; a block that is inserted (one index) is copied as a whole
pro BLOCK_CHECK_INSERT, a, b, c, text, errors
n=N_ELEMENTS(a)
a[0]=LINDGEN(n)
a[1]=c
if ~ARRAY_EQUAL(a, [0,LINDGEN(n-2),n-1]) then ERRORS_ADD, errors, text+' : a[1]=c'
end
;
; one file that is mapped twice : the shared memory has two addresses
pro BLOCK_CHECK_FILE, check, n, errors
name='BLOCK_ASSIGN_'+STRING(1d6*SYSTIME(1), format='(I0)')
file=FILEPATH(name+'.dat', /TMP)
OPENW, unit, file, /GET_LUN
WRITEU, unit, LONARR(n)
FREE_LUN, unit
SHMMAP, name+'_1', n, /LONG, filename=file
SHMMAP, name+'_2', n, /LONG, filename=file
a=SHMVAR(name+'_1')
b=SHMVAR(name+'_2')
c=SHMVAR(name+'_2', n-2, /LONG)
for k=1,5 do CALL_PROCEDURE, check, a, b, c, 'one file', errors
a=0
b=0
c=0
SHMUNMAP, name+'_1'
SHMUNMAP, name+'_2'
FILE_DELETE, file, /ALLOW_NONEXISTENT
end
;
; An assignment to elements of an ASSOC record : the other elements of the
; record and the other records in the file must stay. type is a type code or
; 8 for a structure.
pro BLOCK_CHECK_ASSOC, type, errors
record=(type EQ 8) ? REPLICATE({x:0L}, 3) : MAKE_ARRAY(3, type=type)
OPENW, unit, FILEPATH('BLOCK_ASSIGN_'+STRING(1d6*SYSTIME(1), format='(I0)')+'.dat', /TMP), /GET_LUN, /DELETE
a=ASSOC(unit, record)
wanted=INDGEN(3,3)*10
for k=0,2 do begin
   if type EQ 8 then record.x=wanted[*,k] else record[*]=wanted[*,k]
   a[k]=record
endfor
three=record
if type EQ 8 then three.x=[1,2,3] else three[*]=[1,2,3]
k=1
a[1,0]=three[0]
wanted[1,0]=1
a[k,k]=three[1]
wanted[k,k]=2
a[1:2,2]=three[1:2]
wanted[1:2,2]=[2,3]
; A single element of a record cannot start a two-element insert.
if EXECUTE('a[0,1]=three[1:2]') then ERRORS_ADD, errors, 'oversized ASSOC insert, type '+STRTRIM(type,2)
for k=0,2 do begin
   record=a[k]
   if ~ARRAY_EQUAL((type EQ 8) ? record.x : record, wanted[*,k]) then $
      ERRORS_ADD, errors, 'ASSOC, type '+STRTRIM(type,2)+', record '+STRTRIM(k,2)
endfor
if EXECUTE('a[0,0]=a') then ERRORS_ADD, errors, 'ASSOC variable assigned to itself'
FREE_LUN, unit
end
;
; Each source row reflects writes to earlier rows. Within a row an
; overlapping copy must still preserve the original values (IDL 9.0).
pro BLOCK_CHECK_VIEWS, errors
SHMMAP, '', 9, 7, 5, /LONG, get_name=name
a=SHMVAR(name)
b=SHMVAR(name, 5, 4, 3, /LONG)
; The first row can be in place while later rows still need to move.
foreach start, [0,1] do begin
   wanted=LINDGEN(9,7,5)
   a[*]=wanted
   a[start,start,start]=b
   for k=0,2 do for j=0,3 do begin
      first=5*(j+4*k)
      row=wanted[first:first+4]
      for i=0,4 do wanted[i+start,j+start,k+start]=row[i]
   endfor
   if ~ARRAY_EQUAL(a, wanted) then ERRORS_ADD, errors, 'overlapping 3D insert'
endforeach
a[*]=LINDGEN(9,7,5)
a[1]=b
wanted=LINDGEN(9,7,5)
wanted[1:5]=LINDGEN(5)
if ~ARRAY_EQUAL(a, wanted) then ERRORS_ADD, errors, 'overlapping first row'
;
; Two independent segments can be copied directly.
SHMMAP, name+'_b', 5, 4, 3, /LONG
b=SHMVAR(name+'_b')
b[*]=LINDGEN(5,4,3)
a[*]=-1L
a[1,2,1]=b
if ~ARRAY_EQUAL(a[1:5,2:5,1:3], LINDGEN(5,4,3)) || ~ARRAY_EQUAL(b, LINDGEN(5,4,3)) || $
   (TOTAL(a NE -1L) NE 60) then ERRORS_ADD, errors, 'independent shared memory insert'
a=0
b=0
SHMUNMAP, name+'_b'
SHMUNMAP, name
end
;
pro BLOCK_CHECK_GDL, errors
DEFSYSV, '!GDL', exists=is_gdl
if ~is_gdl then return
;
; In IDL a string that is assigned to itself becomes empty, also in a
; structure : the result of v[i]=v is ['a','','a']. GDL keeps the string.
i=[2,1,0]
v=['a','b','c']
v[i]=v
if ~ARRAY_EQUAL(v, ['a','b','a']) then ERRORS_ADD, errors, 'v[i]=v for strings'
s=REPLICATE({name:''}, 3)
s.name=['a','b','c']
s[i]=s
if ~ARRAY_EQUAL(s.name, ['a','b','a']) then ERRORS_ADD, errors, 's[i]=s for strings in structures'
s[0]=s
v[0]=v
if ~ARRAY_EQUAL(s.name, ['a','b','a']) || ~ARRAY_EQUAL(v, ['a','b','a']) then ERRORS_ADD, errors, 'v[0]=v for strings'
k=0
s={name:'abc'}
s[0]=s
s[k]=s
s[-1]=s
s[[0]]=s
s[*]=s
if s.name NE 'abc' then ERRORS_ADD, errors, 's[0]=s for a string in a single structure'
end
;
; Cases checked against IDL 9.0 on Linux.
pro BLOCK_CHECK_IDL9, errors
i=[2,1,0]
v=LINDGEN(600,500)
v[!NULL]=v
v[*,!NULL]=v
if ~ARRAY_EQUAL(v, LINDGEN(600,500)) then ERRORS_ADD, errors, 'ignored subscript'
; A range requires an exact element count even when the source is v.
w=v+10L
foreach op, ['v[*,1:*]=v','v[*,1:*]=w','v[*,1:*]=w[*]','v[600:*]=v'] do begin
   if EXECUTE(op) then ERRORS_ADD, errors, 'oversized source accepted for '+op
   if ~ARRAY_EQUAL(v,LINDGEN(600,500)) then ERRORS_ADD, errors, 'changed destination for '+op
endforeach
v[*,1:*]=w[*,0:498]
if ~ARRAY_EQUAL(v[*,1:*],w[*,0:498]) then ERRORS_ADD, errors, 'exact range copy'
v=LONARR(3,2)
for k=0,1 do begin
   if k EQ 0 then col=!NULL else col=1L
   v[*,col]=7L
endfor
if ~ARRAY_EQUAL(v,[[0L,0,0],[7L,7,7]]) then ERRORS_ADD, errors, 'index after !NULL'
v=[2L,0,1]
v[v]=1000000L ; becomes an index that is out of range
if ~ARRAY_EQUAL(v, [1000000L,0,1000000L]) then ERRORS_ADD, errors, 'v[v]=1000000'
s=REPLICATE({p:PTR_NEW(1)}, 1)
s[[0,0]]=s
if ~PTR_VALID(s[0].p) then ERRORS_ADD, errors, 'pointer in a single structure lost'
q=PTRARR(3, /allocate_heap)
q[i]=q
if ~ARRAY_EQUAL(HEAP_REFCOUNT(q), [2,1,2]) then ERRORS_ADD, errors, 'reference counts of pointers'
o=OBJARR(3)
for k=0,2 do o[k]=OBJ_NEW('IDL_Container')
c=o
o[i]=o
if ~ARRAY_EQUAL(HEAP_REFCOUNT(c), [3,2,1]) then ERRORS_ADD, errors, 'reference counts of objects'
if !VERSION.OS_FAMILY NE 'Windows' then foreach n, [5L,300000L] do BLOCK_CHECK_FILE, 'BLOCK_CHECK_INSERT', n, errors
if !VERSION.OS_FAMILY NE 'Windows' then BLOCK_CHECK_VIEWS, errors
foreach type, [1,2,3,4,5,6,8,9,12,13,14,15] do BLOCK_CHECK_ASSOC, type, errors
;
; A one-element tag selection across two parent structures needs one value
; per parent, even when the selected element is the last one in the tag.
s=REPLICATE({a:REPLICATE({x:0L},3)},2)
w=s.a[2:2]
if (SIZE(w,/n_dimensions) NE 1) || (N_ELEMENTS(w) NE 2) then ERRORS_ADD, errors, 'shape of s.a[2:2]'
if EXECUTE('w.x=REFORM([42L,43L],1,2)') then ERRORS_ADD, errors, 'wrong shape for w.x'
w[0].x=42L
w[1].x=43L
if EXECUTE('s.a[2:2]=REFORM(w,1,2)') then ERRORS_ADD, errors, 'wrong shape for s.a[2:2]'
s.a[2:2]=w
if ~ARRAY_EQUAL(s.a.x, [[0L,0,42],[0L,0,43]]) then ERRORS_ADD, errors, 's.a[2:2]=w'
s.a[0]=w[*]
if ~ARRAY_EQUAL(s.a.x, [[42L,0,42],[43L,0,43]]) then ERRORS_ADD, errors, 's.a[0]=w[*]'
;
; insert with one index : the same rule for the other types
v=REPLICATE({x:0L}, 4, 2)
w=REPLICATE({x:0L}, 3, 2)
w.x=LINDGEN(3,2)+10L
v[2]=w
if ~ARRAY_EQUAL(v.x, [[0L,0,10,11],[12L,0,0,0]]) then ERRORS_ADD, errors, 'insert first row of structures at exact fit'
foreach type, [7,8,10,11] do begin
   case type of
      7: w=STRARR(3,2)
      8: w=REPLICATE({x:0},3,2)
      10: w=PTRARR(3,2)
      11: w=OBJARR(3,2)
   endcase
   v=REFORM([w[*],w[*]], 3, 4)
   one=[w[0]]
   if EXECUTE('w[1]=w') || EXECUTE('v[7]=w') || EXECUTE('one[0]=w') || ~EXECUTE('v[6]=w') then ERRORS_ADD, errors, 'insert for '+TYPENAME(w)
endforeach
end
;
pro TEST_BLOCK_ASSIGN, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_BLOCK_ASSIGN, help=help, test=test, no_exit=no_exit'
   return
endif
;
errors=0
ranges=['*', '1:7', '2:*:3', '*,*', '1:3,*', '*,1:2', '2,*', '*,2', '1:*:2,0:*:2', $
        '*,*,*', '1:2,*,1', '*,1:2,*', '0,*,*', '*,0,1', '1:3,1:2,0:1', '[2,0],*,1', '*,[1,1],*']
foreach type, [1,2,3,4,5,6,7,9,12,13,14,15] do foreach range, ranges do begin
   nr=N_ELEMENTS(STRSPLIT(range, ','))
   ; the number of dimensions of the variable is not always the one of the index
   v=FIX(LINDGEN(5,4,3), type=type)
   if nr EQ 2 then v=REFORM(v, 5, 12)
   if nr EQ 1 then v=REFORM(v, 60)
   if ~EXECUTE('n=N_ELEMENTS(v['+range+'])') then begin
      ERRORS_ADD, errors, 'no size for ['+range+']'
      continue
   endif
   BLOCK_CHECK, v, range, FIX(100, type=type), errors
   BLOCK_CHECK, v, range, FIX(LINDGEN(n)+100, type=type), errors
endforeach
;
; large arrays use several threads
v=LONARR(600,500)
v[*]=LINDGEN(300000)
if ~ARRAY_EQUAL(v, LINDGEN(600,500)) then ERRORS_ADD, errors, 'large array'
v[100:399,*]=-1
if (TOTAL(v EQ -1) NE 150000) || (v[99,499] NE 299499) || (v[400,0] NE 400) then ERRORS_ADD, errors, 'large rows'
v[0,250]=LONARR(600,250)+5
if ~ARRAY_EQUAL(v[*,250:*], 5) || (v[0,249] NE 149400) then ERRORS_ADD, errors, 'large insert'
; Split a large insert over wide partial rows and multiple outer dimensions.
v=LONARR(1117,15,13)
w=LINDGEN(1099,11,9)+1L
v[9,2,3]=w
if ~ARRAY_EQUAL(v[9:1107,2:12,3:11], w) || (TOTAL(v NE 0) NE N_ELEMENTS(w)) then $
   ERRORS_ADD, errors, 'partial rows of a 3D insert'
; A leading singleton dimension leaves a strided copy.
v=LONARR(7,20)
v[3,1]=LINDGEN(1,18)+1L
if ~ARRAY_EQUAL(v[3,1:18], LINDGEN(18)+1L) || (TOTAL(v NE 0) NE 18) then $
   ERRORS_ADD, errors, 'insert a single column'
;
; Check both sides of the 256-element cutoff for tag reads, copies and fills.
foreach n, [1,3,255,256,1000] do begin
   s=REPLICATE({before:-1L, x:LONARR(n), name:STRARR(n), after:-1L}, 3)
   w=LINDGEN(n,3)+1L
   s.x=w
   s.name=STRTRIM(w,2)
   if ~ARRAY_EQUAL(s.x, w) || ~ARRAY_EQUAL(s.name, STRTRIM(w,2)) then ERRORS_ADD, errors, 'tag with one value for each element, n='+STRTRIM(n,2)
   s.x=w[*,1]
   for k=0,2 do if ~ARRAY_EQUAL(s[k].x, w[*,1]) then ERRORS_ADD, errors, 'tag with the same array for all structures, n='+STRTRIM(n,2)
   s.x=7L
   s.name='a'
   if ~ARRAY_EQUAL(s.x, 7L) || ~ARRAY_EQUAL(s.name, 'a') then ERRORS_ADD, errors, 'tag with one value, n='+STRTRIM(n,2)
   if ~ARRAY_EQUAL([s.before,s.after], -1L) then ERRORS_ADD, errors, 'tag next to the assigned one changed, n='+STRTRIM(n,2)
endforeach
;
; insert with one index : the whole right side has to fit into the variable,
; but only its first row is inserted (as in IDL)
w=LINDGEN(3,2)+10
v=LONARR(4,2)
v[1]=w
if ~ARRAY_EQUAL(v, [[0,10,11,12],[0,0,0,0]]) then ERRORS_ADD, errors, 'insert (3,2) into (4,2)'
v=LONARR(3,3)
v[1]=w
if ~ARRAY_EQUAL(v, [[0,10,11],[12,0,0],[0,0,0]]) then ERRORS_ADD, errors, 'insert (3,2) into (3,3)'
v=LONARR(3,2)
if EXECUTE('v[1]=w') then ERRORS_ADD, errors, 'no error for insert (3,2) into (3,2)'
if EXECUTE('w[1]=w') then ERRORS_ADD, errors, 'no error for v[1]=v'
v=LONARR(4,2)
w=LINDGEN(3,3)
if EXECUTE('v[1]=w') then ERRORS_ADD, errors, 'no error for insert (3,3) into (4,2)'
if ~ARRAY_EQUAL(v, 0) then ERRORS_ADD, errors, 'insert that does not fit'
v=0L
if EXECUTE('v[0]=[1L,2,3]') || (v NE 0) then ERRORS_ADD, errors, 'no error for v[0]=[1,2,3], v scalar'
foreach sub, ['0','0:0','*'] do begin
   v=LONARR(1)
   if EXECUTE('v['+sub+']=[1L,2,3]') || (v[0] NE 0L) then $
      ERRORS_ADD, errors, 'oversized insert into one-element array at ['+sub+']'
endforeach
;
; the right side or the index can be the variable itself : the elements are
; assigned one after the other, first to last, as in IDL (2026-12-22).
; Strings that are assigned to themselves differ, see BLOCK_CHECK_GDL.
i=[2,1,0]
foreach type, [1,2,3,4,5,6,9,12,13,14,15] do begin
   v=FIX([1,2,3], type=type)
   v[i]=v
   if ~ARRAY_EQUAL(v, FIX([1,2,1], type=type)) then ERRORS_ADD, errors, 'v[i]=v for '+TYPENAME(v)
   v=FIX([1,2,3], type=type)
   v[i]=v[*]
   if ~ARRAY_EQUAL(v, FIX([3,2,1], type=type)) then ERRORS_ADD, errors, 'v[i]=v[*] for '+TYPENAME(v)
endforeach
v=['a','b','c']
v[i]=v[*]
if ~ARRAY_EQUAL(v, ['c','b','a']) then ERRORS_ADD, errors, 'v[i]=v[*] for strings'
v=INDGEN(3,3)
v[*,i]=v
if ~ARRAY_EQUAL(v, [[0,1,2],[3,4,5],[0,1,2]]) then ERRORS_ADD, errors, 'v[*,i]=v'
v=INDGEN(3,3)
v[i,*]=v
if ~ARRAY_EQUAL(v, [[0,1,0],[3,4,3],[6,7,6]]) then ERRORS_ADD, errors, 'v[i,*]=v'
v=INDGEN(3,3)
v[0]=v
v[0,0]=v
v[*,*]=v
if ~ARRAY_EQUAL(v, INDGEN(3,3)) then ERRORS_ADD, errors, 'v[0]=v'
p=PTR_NEW([1,2,3])
(*p)[i]=*p
if ~ARRAY_EQUAL(*p, [1,2,1]) then ERRORS_ADD, errors, '(*p)[i]=*p'
;
foreach type, [1,2,3,4,5,12,13,14,15] do begin
   v=FIX([2,0,1], type=type)
   v[v]=v
   if ~ARRAY_EQUAL(v, [0,0,2]) then ERRORS_ADD, errors, 'v[v]=v for '+TYPENAME(v)
   v=FIX([2,0,1], type=type)
   v[v]=2
   if ~ARRAY_EQUAL(v, [2,0,2]) then ERRORS_ADD, errors, 'v[v]=2 for '+TYPENAME(v)
   v=FIX([2,0,1], type=type)
   v[v]=INDGEN(3)
   if ~ARRAY_EQUAL(v, [2,0,0]) then ERRORS_ADD, errors, 'v[v]=INDGEN(3) for '+TYPENAME(v)
endforeach
;
; pointers and objects
q=PTRARR(3)
for k=0,2 do q[k]=PTR_NEW(k+1)
q[i]=q ; the last pointer is not used any more
if ~ARRAY_EQUAL(PTR_VALID(q), 1) then ERRORS_ADD, errors, 'pointer lost' $
else if ~ARRAY_EQUAL([*q[0],*q[1],*q[2]], [1,2,1]) then ERRORS_ADD, errors, 'v[i]=v for pointers'
o=OBJARR(3)
for k=0,2 do o[k]=OBJ_NEW('IDL_Container')
c=o
o[i]=o
if ~ARRAY_EQUAL(o, c[[0,1,0]]) then ERRORS_ADD, errors, 'v[i]=v for objects'
;
; structures : nothing was assigned, and pointers were freed (2026-12-22)
s=REPLICATE({x:0, name:'', inner:{y:0L}}, 3)
s.x=[1,2,3]
s.name=['a','b','c']
s.inner.y=[4,5,6]
c=s
s[i]=s
if ~ARRAY_EQUAL(s.x, [1,2,1]) || ~ARRAY_EQUAL(s.inner.y, [4,5,4]) then ERRORS_ADD, errors, 's[i]=s for structures'
c[i]=c[*]
if ~ARRAY_EQUAL(c.x, [3,2,1]) || ~ARRAY_EQUAL(c.name, ['c','b','a']) || ~ARRAY_EQUAL(c.inner.y, [6,5,4]) then $
   ERRORS_ADD, errors, 's[i]=s[*] for structures'
s=REPLICATE({p:PTR_NEW()}, 3)
for k=0,2 do s[k].p=PTR_NEW(k+1)
s[i]=s
if ~ARRAY_EQUAL(PTR_VALID(s.p), 1) then ERRORS_ADD, errors, 'pointer in a structure lost' $
else if ~ARRAY_EQUAL([*s[0].p,*s[1].p,*s[2].p], [1,2,1]) then ERRORS_ADD, errors, 's[i]=s for structures with pointers'
;
; a single structure, and system variables that are assigned to themselves :
; an assertion failed, and the pointers in the system variable were freed
k=0
s={a:[1,2], inner:{y:3}, p:PTR_NEW(1)}
s[0]=s
s[k]=s
s[-1]=s
s[[0]]=s
s[*]=s
if ~ARRAY_EQUAL(s.a, [1,2]) || (s.inner.y NE 3) || ~PTR_VALID(s.p) then ERRORS_ADD, errors, 's[0]=s for a single structure'
; EXECUTE, because IDL has to know a system variable when it compiles a routine
t=REPLICATE({x:0, p:PTR_NEW()}, 3)
t.x=[1,2,3]
t.p=PTRARR(3, /allocate_heap)
DEFSYSV, '!TEST_BLOCK_ASSIGN', t
t=0 ; now only the system variable has the pointers
if ~EXECUTE('!TEST_BLOCK_ASSIGN=!TEST_BLOCK_ASSIGN') || ~EXECUTE('t=!TEST_BLOCK_ASSIGN') then $
   ERRORS_ADD, errors, 'error for a system variable assigned to itself' $
else if ~ARRAY_EQUAL(t.x, [1,2,3]) || ~ARRAY_EQUAL(PTR_VALID(t.p), 1) then $
   ERRORS_ADD, errors, 'system variable assigned to itself'
p=!P
!P=!P
if ~ARRAY_EQUAL(p.multi, !P.multi) || (p.color NE !P.color) then ERRORS_ADD, errors, '!P=!P'
;
; shared memory (no SHMMAP on Windows) : one segment, and one file mapped
; twice. The large size uses several threads.
if !VERSION.OS_FAMILY NE 'Windows' then foreach n, [5L,300000L] do begin
   SHMMAP, '', n, /LONG, get_name=name ; the default name is different for each session
   a=SHMVAR(name)
   b=SHMVAR(name)
   c=SHMVAR(name, n-2, /LONG)
   for k=1,5 do begin
      BLOCK_CHECK_SHARED, a, b, c, 'one segment', errors
      BLOCK_CHECK_INSERT, a, b, c, 'one segment', errors
   endfor
   a=0
   b=0
   c=0
   SHMUNMAP, name
   BLOCK_CHECK_FILE, 'BLOCK_CHECK_SHARED', n, errors
endforeach
;
BLOCK_CHECK_IDL9, errors
BLOCK_CHECK_GDL, errors
;
BANNER_FOR_TESTSUITE, 'TEST_BLOCK_ASSIGN', errors
if (errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
if KEYWORD_SET(test) then STOP
end
