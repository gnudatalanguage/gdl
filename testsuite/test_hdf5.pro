;
; Alain C., 16 Fev. 2016
; Very preliminary tests for HDF5 formats.
; Extensions (data (small volume) + code) very welcome
; (never forget than adding now test cases will avoid future silently
; broken functionnalities !!)
;
; Some users are already using the HDF5 functionnalities
; but it was reported that the STRING field is not well managed.
;
; -----------------------------------------------
;
; Modifications history :
; 
; - since 2021 thanks to O. Gressel for all the contributions.
;
; - 2025-04-15 : AC. adding test for h5dump and h5diff +
;   small rewriting
;
; -----------------------------------------------
;
; Pass paths as separate arguments on Unix. Windows SPAWN takes a command string.
function TEST_HDF5_TOOL_STATUS, args
   if !version.os_family eq 'Windows' then begin
      cmd = args[0]+' "'+strjoin(args[1:*], '" "')+'"'
      spawn, cmd, output, errout, exit_status=status
   endif else begin
      spawn, args, output, errout, /noshell, exit_status=status
   endelse
   return, status
end
;
; -----------------------------------------------
;
; Use a shell: its exit status is not 0 when the tool is missing. With /NOSHELL,
; IDL can return 0 in that case.
function TEST_HDF5_HAS_TOOL, tool
   cmd = tool+' -V'
   if !version.os_family eq 'Windows' then begin
      spawn, cmd, output, errout, exit_status=status
   endif else begin
      spawn, cmd, output, errout, /sh, exit_status=status
   endelse
   available = status eq 0
   if ~available then message, /continue, tool+' unavailable, skipping its checks.'
   return, available
end
;
; -----------------------------------------------
;
; /CREATE writes the reference file. Normal runs use temporary files.
function TEST_HDF5_CREATE_FILE, file_name, output_name, create=create
   if keyword_set(create) then return, h5f_create(file_name)

   prefix = 'gdl-'+file_basename(file_name, '.h5')+'_'
   for attempt=1,5 do begin
      suffix = strtrim(randomu(seed, /ulong), 2)
      output_name = filepath(prefix+suffix+'.h5', /tmp)
      if file_test(output_name) then continue

      ; Another process can create the same file between FILE_TEST and H5F_CREATE.
      catch, error
      if error eq 0 then return, h5f_create(output_name)
      catch, /cancel
      if ~file_test(output_name) then message, !error_state.msg, /noname
   endfor
   message, 'Could not get a unique temporary filename for '+file_name
end
;
; -----------------------------------------------
;
pro TEST_HDF5_COMPARE, output_name, full_file_name, errors, have_h5diff
   ; Allow individual subtests to run without the main test driver.
   if n_elements(have_h5diff) eq 0 then have_h5diff = test_hdf5_has_tool('h5diff')
   if ~have_h5diff then return

   if test_hdf5_tool_status(['h5diff', output_name, full_file_name]) ne 0 then $
      errors_add, errors, 'h5diff failed for '+output_name
end
;
; -----------------------------------------------
;
pro TEST_HDF5_BYTE_ARRAY, cumul_errors, test=test
;
errors=0
;
file='byte_array.h5'
fullfile=FILE_SEARCH_FOR_TESTSUITE(file, /warning)
if (STRLEN(fullfile) EQ 0) then begin
   ERRORS_CUMUL, cumul_errors, 1
   return
endif
;
file_id = H5F_OPEN(fullfile)
data_id = H5D_OPEN(file_id, 'g1/d1')
;
vector=0
ok=EXECUTE('vector = H5D_READ(data_id)')
H5D_CLOSE, data_id
H5F_CLOSE, file_id
;
expected=BYTE([127,1, 23])
;
; we have to test the values but also the TYPE
if ~ARRAY_EQUAL(vector, expected) then ERRORS_ADD, errors, 'Bad values ...'

if (TYPENAME(vector) NE 'BYTE') then ERRORS_ADD, errors, 'Bad TYPE ...'
;
BANNER_FOR_TESTSUITE, 'TEST_HDF5_BYTE_ARRAY', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
if KEYWORD_SET(test) then STOP
;
end
;
; -----------------------------------------------
;
pro TEST_HDF5_STRING, cumul_errors, test=test
;
; Test provided by R. Parker (Univ. Leicester), amended by O. Gressel (AIP)
;
   errors=0

   files=['string.h5', 'vlen_strings.h5']
   names=['mystring', 'vlen_strings']

   for i=0,1 do begin
      file=files[i]
      fullfile=FILE_SEARCH_FOR_TESTSUITE(file, /warning)
      if (STRLEN(fullfile) EQ 0) then begin
         ERRORS_CUMUL, cumul_errors, 1
         return
      endif

      file_id = H5F_OPEN(fullfile)
      data_id = H5D_OPEN(file_id, names[i])

      mystring=''
      ok=EXECUTE('mystring=H5D_READ(data_id)')

      if(i eq 0) then expected='Peter is great.' $
      else expected = [ ['a','bc', 'def'], ['ghij','klmno','pqrstu'] ]

      if ~ARRAY_EQUAL(mystring, expected) then errors+=1

      H5D_CLOSE, data_id
      H5F_CLOSE, file_id

   endfor

   BANNER_FOR_TESTSUITE, 'TEST_HDF5_STRING', errors, /short
   ERRORS_CUMUL, cumul_errors, errors

   if KEYWORD_SET(test) then STOP

end
;
; -----------------------------------------------
;
pro TEST_HDF5_OBJ_INFO, cumul_errors, create=create, test=test

   errors=0

   file_name = "hdf5-obj-info-test.h5"
   full_file_name = file_search_for_testsuite(file_name, /warning)
   if (STRLEN(full_file_name) eq 0) then begin
      ERRORS_CUMUL, cumul_errors, 1
      return
   endif

   ; --- create a mock dataset (not implemented in GDL yet)

   if keyword_set(create) then begin

      a_number=123

      file_id = h5f_create(file_name)

      group_id = h5g_create(file_id, "a_group")

      type_id = h5t_idl_create(a_number)
      space_id = h5s_create_scalar()
      dset_id = h5d_create(group_id, "a_dataset", type_id, space_id)

      h5d_write, dset_id, a_number
      h5d_close, dset_id &  h5s_close, space_id &  h5t_close, type_id

      h5g_close, group_id

      h5g_link, file_id, "a_group", "a_first_hard_link"
      h5g_link, file_id, "a_group", "a_second_hard_link"

      h5g_link, file_id, "a_group", "a_soft_link", /soft

      h5f_close, file_id

      return
   endif

   ; --- check H5G_GET_OBJINFO functionality

   file_id = h5f_open(full_file_name)

   stat = h5g_get_objinfo(file_id, "/a_group")
   if (stat.nlink ne 3) then errors++
   if (stat.type ne 'GROUP') then errors++

   stat = h5g_get_objinfo(file_id, "/a_first_hard_link")
   if (stat.nlink ne 3) then errors++
   if (stat.type ne 'GROUP') then errors++

   stat = h5g_get_objinfo(file_id, "/a_group/a_dataset")
   ;;; cmd='date -r '+full_file_name+' "+%s"' & spawn, cmd, mtime
   ;;; if (stat.mtime ne mtime) then errors++
   if (stat.nlink ne 1) then errors++
   if (stat.type ne 'DATASET') then errors++


   stat = h5g_get_objinfo(file_id, "/a_soft_link")
   if (stat.nlink ne 0) then errors++
   if (stat.type ne 'LINK') then errors++
   if (stat.linklen ne 8) then errors++

   stat = h5g_get_objinfo(file_id, "/a_soft_link", /follow_link)
   if (stat.nlink ne 3) then errors++
   if (stat.type ne 'GROUP') then errors++

   h5f_close, file_id

   ; --- print banner

   BANNER_FOR_TESTSUITE, 'TEST_HDF5_OBJ_INFO', errors, /short
   ERRORS_CUMUL, cumul_errors, errors
   if KEYWORD_SET(test) then STOP

end
;
; -----------------------------------------------
;
pro TEST_HDF5_EXTEND, cumul_errors, create=create, test=test, have_h5diff=have_h5diff

   errors=0

   file_name = "hdf5-extend-test.h5"
   full_file_name = file_search_for_testsuite(file_name, /warning)
   if (STRLEN(full_file_name) eq 0) then begin
      ERRORS_CUMUL, cumul_errors, 1
      return
   endif

   ; --- create an extensible mock dataset

   data=[ [1,2,3,4,5,6], [7,8,9,10,11,12], [13,14,15,16,17,18] ]

   f_id = test_hdf5_create_file(file_name, output_name, create=create)

   t_id = h5t_idl_create(data)
   s_id = h5s_create_simple([4,2], max_dim=[6,-1])

   d_id = h5d_create(f_id, "chunked_dataset", t_id, s_id, chunk_dim=[2,1])

   h5d_extend, d_id, [6,3] &  h5d_write, d_id, data

   h5d_close, d_id
   h5s_close, s_id
   h5t_close, t_id
   h5f_close, f_id

   if keyword_set(create) then return

   ; --- test the result against HDF5 file created using IDL

   test_hdf5_compare, output_name, full_file_name, errors, have_h5diff
   file_delete, output_name

   ; --- print banner

   BANNER_FOR_TESTSUITE, 'TEST_HDF5_EXTEND', errors, /short
   ERRORS_CUMUL, cumul_errors, errors
   if KEYWORD_SET(test) then STOP

end
;
; -----------------------------------------------
;
pro TEST_HDF5_ATTR, cumul_errors, create=create, test=test, have_h5diff=have_h5diff

   errors=0

   file_name = "hdf5-attr-test.h5"
   full_file_name = file_search_for_testsuite(file_name, /warning)
   if (strlen(full_file_name) eq 0) then begin
      ERRORS_CUMUL, cumul_errors, 1
      return
   endif

   ; --- specify some dimensions

   some_elem_dims = list( [], [3], [2,3] )
   some_data_dims = list( [], [4], [4,3], [4,3,2] )

   ; --- create mock attribute data

   attr_data = list(123)        ; first entry is a scalar
   elem_rank = list(0)
   data_rank = list(0)

   for el_rank=0,2 do begin
      el_dims = some_elem_dims[el_rank]

      for dt_rank=0,3 do begin
         dt_dims = some_data_dims[dt_rank]

         rank = el_rank + dt_rank

         if(el_rank eq 0 and dt_rank eq 0) then continue

         dims = []
         if (el_rank gt 0) then dims = [ dims, el_dims ]
         if (dt_rank gt 0) then dims = [ dims, dt_dims ]

         ndata=1 & for i=0,n_elements(dims)-1 do ndata *= dims[i]

         fibo = lonarr( ndata ) & fibo[0:1]=[0,1]
         for i=2,ndata-1 do fibo[i]=fibo[i-1]+fibo[i-2]

         case (rank mod 4) of
            0: data = intarr( ndata )
            1: data = fltarr( ndata )
            2: data = dblarr( ndata )
            3: data = strarr( ndata )
         endcase

         if (rank mod 4 eq 3) then $
            for i=0,ndata-1 do data[i] = string(fo='(%"%08d")', fibo[i]) $
         else $
            for i=0,ndata-1 do data[i] = fibo[i]

         ; --- create lists
         attr_data.add, reform( data, dims )
         elem_rank.add, el_rank
         data_rank.add, dt_rank

      endfor

   endfor

   ; --- write mock attributes to HDF5 file (now implemented in GDL)

   f_id = test_hdf5_create_file(file_name, output_name, create=create)

   for i=0,n_elements(attr_data)-1 do begin

      elem_t_id = h5t_idl_create(attr_data[i])

      if elem_rank[i] gt 0 then begin ; non-scalar element datatype

         t_id = h5t_array_create(elem_t_id, some_elem_dims[elem_rank[i]])
         h5t_close, elem_t_id

      endif else t_id = elem_t_id

      if data_rank[i] gt 0 then $ ; non-scalar dataspace
         s_id = h5s_create_simple(some_data_dims[data_rank[i]]) $
      else s_id = h5s_create_scalar()

      a_id = h5a_create( f_id, string(i,fo='(%"attr-%02d")'), t_id, s_id )

      h5a_write, a_id, attr_data[i]

      h5a_close, a_id
      h5s_close, s_id
      h5t_close, t_id

   endfor

   h5f_close, f_id

   if keyword_set(create) then return

   ; --- test GDL output against reference file created using IDL

   test_hdf5_compare, output_name, full_file_name, errors, have_h5diff

   ; --- test 'H5F_OPEN, /write' and 'H5A_DELETE' functionality

   have_h5dump = test_hdf5_has_tool('h5dump')
   dump_args = ['h5dump', '-a', 'attr-02', output_name]
   if have_h5dump then errors += (test_hdf5_tool_status(dump_args) ne 0)

   f_id = h5f_open(output_name, /write)
   h5a_delete, f_id, "attr-02"
   h5f_close, f_id

   if have_h5dump then errors += (test_hdf5_tool_status(dump_args) eq 0)

   file_delete, output_name

   ; --- read HDF5 attributes

   f_id = h5f_open(full_file_name)

   for idx=0,n_elements(attr_data)-1 do begin

      a_id = h5a_open_idx(f_id,idx)
      read_attr_data = h5a_read(a_id)
      h5a_close, a_id

      ;;; help, attr_data[idx], read_attr_data

      if ( not array_equal(size(attr_data[idx]),size(read_attr_data)) ) then $
         errors++

      if ( not array_equal(attr_data[idx],read_attr_data,/no_typeconv) ) then $
         errors++

   endfor

   h5f_close, f_id

   BANNER_FOR_TESTSUITE, 'TEST_HDF5_ATTR', errors, /short
   ERRORS_CUMUL, cumul_errors, errors
   if KEYWORD_SET(test) then STOP

end
;
; -----------------------------------------------
;
pro TEST_HDF5_DATA, cumul_errors, create=create, test=test, have_h5diff=have_h5diff

   errors=0

   file_name = "hdf5-data-test.h5"
   full_file_name = file_search_for_testsuite(file_name, /warning)
   if (strlen(full_file_name) eq 0) then begin
      ERRORS_CUMUL, cumul_errors, 1
      return
   endif

   ; --- specify some dimensions

   some_elem_dims = list( [], [3], [2,3] )
   some_data_dims = list( [], [4], [5,4], [6,5,4] )

   ; --- create mock data

   mock_data = list(123)        ; first entry is a scalar
   elem_rank = list(0)
   data_rank = list(0)

   for el_rank=0,2 do begin
      el_dims = some_elem_dims[el_rank]

      for dt_rank=0,3 do begin
         dt_dims = some_data_dims[dt_rank]

         rank = el_rank + dt_rank

         if(el_rank eq 0 and dt_rank eq 0) then continue

         dims = []
         if (el_rank gt 0) then dims = [ dims, el_dims ]
         if (dt_rank gt 0) then dims = [ dims, dt_dims ]

         ndata=1 & for i=0,n_elements(dims)-1 do ndata *= dims[i]

         fibo = lonarr( ndata ) & fibo[0:1]=[0,1]
         for i=2,ndata-1 do fibo[i]=fibo[i-1]+fibo[i-2]

         case (rank mod 4) of
            0: data = intarr( ndata )
            1: data = fltarr( ndata )
            2: data = dblarr( ndata )
            3: data = strarr( ndata )
         endcase

         if (rank mod 4 eq 3) then $
            for i=0,ndata-1 do data[i] = string(fo='(%"%08d")', fibo[i]) $
         else $
            for i=0,ndata-1 do data[i] = fibo[i]

         ; --- create lists
         mock_data.add, reform( data, dims )
         elem_rank.add, el_rank
         data_rank.add, dt_rank

      endfor

   endfor

   ; --- write mock datasets to HDF5 file (now implemented in GDL)

   f_id = test_hdf5_create_file(file_name, output_name, create=create)

   for i=0,n_elements(mock_data)-1 do begin

      elem_t_id = h5t_idl_create(mock_data[i])

      if elem_rank[i] gt 0 then begin ; non-scalar element datatype

         t_id = h5t_array_create(elem_t_id, some_elem_dims[elem_rank[i]])
         h5t_close, elem_t_id

      endif else t_id = elem_t_id

      if data_rank[i] gt 0 then $ ; non-scalar dataspace
         s_id = h5s_create_simple(some_data_dims[data_rank[i]]) $
      else s_id = h5s_create_scalar()

      d_id = h5d_create( f_id, string(i,fo='(%"dset-%02d")'), t_id, s_id )

      h5d_write, d_id, mock_data[i]

      h5d_close, d_id
      h5s_close, s_id
      h5t_close, t_id

   endfor

   h5f_close, f_id

   if keyword_set(create) then return

   ; --- test GDL output against reference file created using IDL

   test_hdf5_compare, output_name, full_file_name, errors, have_h5diff
   file_delete, output_name

   ; --- read HDF5 datasets

   f_id = h5f_open(full_file_name)

   for idx=0, n_elements(mock_data)-1 do begin

      d_id = h5d_open(f_id,string(idx, fo='(%"dset-%02d")'))

      read_mock_data = h5d_read(d_id)

      h5d_close, d_id

      ;;; help, mock_data[idx], read_mock_data

      if ( not array_equal(size(mock_data[idx]),size(read_mock_data)) ) then $
         errors++

      if ( not array_equal(mock_data[idx],read_mock_data,/no_typeconv) ) then $
         errors++

   endfor

   ; --- read full HDF5 datasets once more, using explicit data spaces

   for idx=0, n_elements(mock_data)-1 do begin

      d_id = h5d_open(f_id,string(idx, fo='(%"dset-%02d")'))

      fs_id = h5d_get_space(d_id)

      rank = h5s_get_simple_extent_ndims(fs_id)

      if(rank eq 0) then ms_id = h5s_create_scalar() $
      else begin
         dims = h5s_get_simple_extent_dims(fs_id)
         ms_id = h5s_create_simple(dims)
      endelse

      read_mock_data = h5d_read(d_id, file_space=fs_id, memory_space=ms_id)

      h5d_close, d_id
      h5s_close, fs_id
      h5s_close, ms_id

      ;;; help, mock_data[idx], read_mock_data

      if ( not array_equal(size(mock_data[idx]),size(read_mock_data)) ) then $
         ERRORS_ADD, errors, 'index mock_data[idx]'

      if ( not array_equal(mock_data[idx],read_mock_data,/no_typeconv) ) then $
         ERRORS_ADD, errors, 'read_mock_data'


   endfor

   ; --- read subsets from HDF5 datasets, using hyperslab selection

   for idx=0,n_elements(mock_data)-1 do begin

      if data_rank[idx] eq 0 then continue ; skip scalar datasets

      d_id = h5d_open(f_id,string(idx, fo='(%"dset-%02d")'))

      fs_id = h5d_get_space(d_id)

      rank = h5s_get_simple_extent_ndims(fs_id)

      if(rank gt 0) then begin
         dims = h5s_get_simple_extent_dims(fs_id)

         ; FIXME: come up with less trivial hyperslabs (+ use block/stride)

         for i=0,rank-1 do dims[i]-=2
         h5s_select_hyperslab, fs_id, replicate(1,rank), dims, /reset
         ms_id = h5s_create_simple(dims)

      endif

      read_mock_data = h5d_read(d_id, file_space=fs_id, memory_space=ms_id)

      h5d_close, d_id
      h5s_close, fs_id
      h5s_close, ms_id

      case elem_rank[idx] of
         0: begin
            case data_rank[idx] of
               1: slab = (mock_data[idx])[1:-2]
               2: slab = (mock_data[idx])[1:-2,1:-2]
               3: slab = (mock_data[idx])[1:-2,1:-2,1:-2]
            endcase
         end

         1: begin
            case data_rank[idx] of
               1: slab = (mock_data[idx])[*,1:-2]
               2: slab = (mock_data[idx])[*,1:-2,1:-2]
               3: slab = (mock_data[idx])[*,1:-2,1:-2,1:-2]
            endcase
         end

         2: begin
            case data_rank[idx] of
               1: slab = (mock_data[idx])[*,*,1:-2]
               2: slab = (mock_data[idx])[*,*,1:-2,1:-2]
               3: slab = (mock_data[idx])[*,*,1:-2,1:-2,1:-2]
            endcase
         end
      endcase

      ;;; help, slab, read_mock_data

      if ( not array_equal(size(slab),size(read_mock_data)) ) then $
         ERRORS_ADD, errors, 'size(slab),size(read_mock_data)'

      if ( not array_equal(slab,read_mock_data,/no_typeconv) ) then $
         ERRORS_ADD, errors, 'slab, read_mock_data'

   endfor

   h5f_close, f_id

   BANNER_FOR_TESTSUITE, 'TEST_HDF5_DATA', errors, /short
   ERRORS_CUMUL, cumul_errors, errors
   if KEYWORD_SET(test) then STOP

end
;
; -----------------------------------------------
;
pro TEST_HDF5_GROUP, cumul_errors, create=create, test=test, have_h5diff=have_h5diff

   errors=0

   file_name = "hdf5-group-test.h5"
   full_file_name = file_search_for_testsuite(file_name, /warning)
   if (strlen(full_file_name) eq 0) then begin
      ERRORS_CUMUL, cumul_errors, 1
      return
   endif

   ; --- create group within HDF5 file

   f_id = test_hdf5_create_file(file_name, output_name, create=create)

   g1_id = h5g_create(f_id, "a_sample_group")
   h5g_set_comment, f_id,  "a_sample_group", "a_sample_comment"

   h5g_link, f_id, "a_sample_group", "hard_link_1"
   h5g_link, f_id, "a_sample_group", "soft_link_1", /soft

   g2_id = h5g_create(f_id, "a_second_group")
   h5g_link, f_id, "a_sample_group", "hard_link_2", new_loc_id=g2_id
   h5g_link, f_id, "a_sample_group", "soft_link_2", new_loc_id=g2_id, /soft

   g3_id = h5g_create(f_id, "a_third_group")
   h5g_unlink, f_id, "a_third_group"

   g4_id = h5g_create(f_id, "a_fourth_group")
   h5g_move, f_id, "a_fourth_group", "a_renamed_group"
   h5g_move, f_id, "a_renamed_group", "a_renamed_group", new_loc_id=g2_id

   h5g_close, g1_id
   h5g_close, g2_id
   h5g_close, g3_id
   h5g_close, g4_id

   h5f_close, f_id

   if keyword_set(create) then return

   ; --- test GDL output against reference file created using IDL

   test_hdf5_compare, output_name, full_file_name, errors, have_h5diff
   file_delete, output_name

   ; --- test the 'H5G_GET_COMMENT' function

   f_id = h5f_open(full_file_name)
   errors += ( strcmp( "a_sample_comment", $
                       h5g_get_comment(f_id, "a_sample_group") ) eq 0 )

   ; --- test the 'H5G_GET_NMEMBERS' and 'H5G_GET_MEMBER_NAME' functions

   errors += ( h5g_get_nmembers(f_id,"/") ne 4 )
   errors += ( strcmp("a_sample_group", h5g_get_member_name(f_id,"/",0)) eq 0 )

   ; --- test the 'H5G_GET_NUM_OBJS' and 'H5G_GET_OBJ_NAME_BY_IDX' functions

   errors += ( h5g_get_num_objs(f_id) ne 4 )
   errors += ( strcmp("a_sample_group", h5g_get_obj_name_by_idx(f_id,0)) eq 0 )

   ; --- test the 'H5G_GET_LINKVAL' function

   errors += ( strcmp("a_sample_group", $
                      h5g_get_linkval(f_id,"soft_link_1")) eq 0 )
   errors += ( strcmp("a_sample_group", $
                      h5g_get_linkval(f_id,"a_second_group/soft_link_2")) eq 0 )
   h5f_close, f_id

   ; --- output summary

   BANNER_FOR_TESTSUITE, 'TEST_HDF5_GROUP', errors, /short
   ERRORS_CUMUL, cumul_errors, errors
   if KEYWORD_SET(test) then STOP

end
;
; -----------------------------------------------
;
pro TEST_HDF5_COMP, cumul_errors, create=create, test=test, have_h5diff=have_h5diff
  
   errors=0

   file_name = "hdf5-struct-test.h5"
   full_file_name = file_search_for_testsuite(file_name, /warning)
   if (not keyword_set(create) and strlen(full_file_name) eq 0) then begin
      ERRORS_CUMUL, cumul_errors, 1
      return
   endif

   f_id = test_hdf5_create_file(file_name, output_name, create=create)

   ; --- create some mock GDL structures

   nested = { an_integer:1, a_long:2l, a_float:1.1, a_double:1.2d, $
              a_float_arr:[1.3,1.4,1.5], $
              a_double_arr:[ [1.6d,1.7], [1.8,1.9], [2.0,2.1] ], $
              a_string:"nested compound" }

   main = { a_byte:4b, a_byte_arr:byte([5,6,7,8]), $
            sub:nested, a_string:"main compound", $
            a_string_arr:["abc","def","ghi"] }

   ; --- write mock structures to HDF5 file

   s_id = h5s_create_scalar()
   t_id = h5t_idl_create(main)
   d_id = h5d_create(f_id, "a_compund_dataset", t_id, s_id)
   a_id = h5a_create(d_id, "a_compund_attribute", t_id, s_id)

   h5d_write, d_id, main
   h5a_write, a_id, main

   h5d_close, d_id &  h5a_close, a_id
   h5t_close, t_id &  h5s_close, s_id

   ; ---

   repl = replicate( nested, 3,2 )
   for i=0,2 do $
      for j=0,1 do $
         if ( i gt 0 or j gt 0 ) then begin
            repl[i,j].a_float_arr[*] += 10.*i+100.*j
            repl[i,j].a_double_arr[*] += 20.*i+200.*j
         endif

   s_id = h5s_create_simple([3,2])
   t_id = h5t_idl_create(repl)
   d_id = h5d_create(f_id, "a_compund_dataset_array", t_id, s_id)

   h5d_write, d_id, repl

   h5d_close, d_id
   h5t_close, t_id &  h5s_close, s_id

   ; ---

   h5f_close, f_id

   if keyword_set(create) then return

   ; --- test the result against HDF5 file created using IDL

   test_hdf5_compare, output_name, full_file_name, errors, have_h5diff
   file_delete, output_name

   ; --- read HDF5 compound datasets into GDL structures

   f_id = h5f_open(full_file_name)
   d_id = h5d_open(f_id, "a_compund_dataset")
   a_id = h5a_open_name(d_id, "a_compund_attribute")

   read_data = h5d_read(d_id)
   read_attr = h5a_read(a_id)

   ;;; help, read_data, read_data.sub, main, main.sub, /st

   h5a_close, a_id
   h5d_close, d_id
   h5f_close, f_id

   ; --- check the result for errors

   tags = [ tag_names(main), "SUB."+tag_names(main.sub) ]

   foreach tag, tags do begin

      if(tag eq "SUB") then continue

      void = execute("is_string_tag=isa(MAIN."+tag+",'String')")
      test_str = (is_string_tag) ? 'STRCMP' : 'ARRAY_EQUAL'
      test_kw = (is_string_tag) ? '' : ', /no_typeconv'

      ; --- test dataset
      cmd = "result = "+test_str+"( MAIN."+tag+","+" READ_DATA."+tag+test_kw+" )"
      void=execute(cmd)

      errors += total(result eq 0)

      ; --- test attribute
      cmd = "result = "+test_str+"( MAIN."+tag+","+" READ_ATTR."+tag+test_kw+" )"
      void=execute(cmd)

      errors += total(result eq 0)

   endforeach

   ;;; FIXME: check result for reading 'a_compund_dataset_array' ;;;

   banner_for_testsuite, 'TEST_HDF5_COMP', errors, /short
   ERRORS_CUMUL, cumul_errors, errors
   if KEYWORD_SET(test) then STOP
   
end
;
; -----------------------------------------------
;
pro TEST_HDF5_INTER, cumul_errors, test=test

   errors=0

   f_id = test_hdf5_create_file("hdf5-interface-test.h5", output_name)
   g_id = h5g_create(f_id,"a_sample_group")
   t_id = h5t_idl_create(errors)
   s_id = h5s_create_scalar()
   d_id = h5d_create(g_id,"a_sample_dataset",t_id,s_id)
   a_id = h5a_create(g_id,"a_sample_attribute",t_id,s_id)

   ; --- test function 'H5I_GET_TYPE' ---

   errors += ( strcmp("FILE", h5i_get_type(f_id)) eq 0 )
   errors += ( strcmp("GROUP", h5i_get_type(g_id)) eq 0 )
   errors += ( strcmp("DATATYPE", h5i_get_type(t_id)) eq 0 )
   errors += ( strcmp("DATASPACE", h5i_get_type(s_id)) eq 0 )
   errors += ( strcmp("DATASET", h5i_get_type(d_id)) eq 0 )
   errors += ( strcmp("ATTR", h5i_get_type(a_id)) eq 0 )
   errors += ( strcmp("BADID", h5i_get_type(123)) eq 0 )

   ; --- test function 'H5I_GET_FILE_ID' ---

   errors += ( h5i_get_file_id(g_id) ne f_id )
   errors += ( h5i_get_file_id(d_id) ne f_id )
   errors += ( h5i_get_file_id(a_id) ne f_id )

   ; --- 'H5F_CLOSE' also closes the objects in the file ---

   ; Neither they nor H5I_GET_FILE_ID may keep the file open: Windows cannot
   ; delete an open file. The datatype and dataspace do not belong to the file.
   h5f_close, f_id
   errors += ( strcmp("BADID", h5i_get_type(f_id)) eq 0 )
   errors += ( strcmp("BADID", h5i_get_type(g_id)) eq 0 )
   errors += ( strcmp("BADID", h5i_get_type(d_id)) eq 0 )
   errors += ( strcmp("BADID", h5i_get_type(a_id)) eq 0 )
   errors += ( strcmp("DATATYPE", h5i_get_type(t_id)) eq 0 )
   errors += ( strcmp("DATASPACE", h5i_get_type(s_id)) eq 0 )

   h5s_close, s_id
   h5t_close, t_id

   ; --- 'H5F_CLOSE' keeps what was opened through another ID of the same file ---

   f_id = h5f_open(output_name)
   g_id = h5g_open(f_id, "a_sample_group")
   other_f_id = h5f_open(output_name)
   other_g_id = h5g_open(other_f_id, "a_sample_group")

   h5f_close, f_id
   errors += ( strcmp("BADID", h5i_get_type(g_id)) eq 0 )
   errors += ( strcmp("FILE", h5i_get_type(other_f_id)) eq 0 )
   errors += ( strcmp("GROUP", h5i_get_type(other_g_id)) eq 0 )

   h5f_close, other_f_id
   errors += ( strcmp("BADID", h5i_get_type(other_g_id)) eq 0 )

   file_delete, output_name

   BANNER_FOR_TESTSUITE, 'TEST_HDF5_INTER', errors, /short
   ERRORS_CUMUL, cumul_errors, errors
   if KEYWORD_SET(test) then STOP

end
;
; -----------------------------------------------
;
; 'H5I_GET_FILE_ID' for an object reached through an external link: HDF5 makes a
; new file ID, which has to stay valid until it is closed.
; The file has a group "group" and an external link "external" to that group in
; the same file, made with H5Lcreate_external() from the HDF5 library.
pro TEST_HDF5_EXTERNAL_LINK, cumul_errors, test=test

   errors=0

   full_file_name = file_search_for_testsuite("hdf5-external-link-test.h5", /warning)

   if (strlen(full_file_name) EQ 0) then begin
      ERRORS_CUMUL, cumul_errors, 1
      return
   endif

   f_id = h5f_open(full_file_name)
   g_id = h5g_open(f_id, "external")
   new_id = h5i_get_file_id(g_id)

   errors += ( new_id eq f_id )
   errors += ( h5i_get_file_id(g_id) ne new_id )

   h5g_close, g_id
   errors += ( strcmp("FILE", h5i_get_type(new_id)) eq 0 )

   h5f_close, new_id
   errors += ( strcmp("BADID", h5i_get_type(new_id)) eq 0 )
   errors += ( strcmp("FILE", h5i_get_type(f_id)) eq 0 )

   h5f_close, f_id

   BANNER_FOR_TESTSUITE, 'TEST_HDF5_EXTERNAL_LINK', errors, /short
   ERRORS_CUMUL, cumul_errors, errors
   if KEYWORD_SET(test) then STOP

end
;
; -----------------------------------------------
;
pro TEST_HDF5, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_HDF5, help=help, test=test, no_exit=no_exit'
   return
endif
;
; Do we have access to HDF5 functionnalities ??
;
DEFSYSV, '!gdl', exists=is_it_gdl
;
if (is_it_gdl EQ 1) then begin
   ok=EXECUTE('resu=HDF5_EXISTS()')
   if (resu EQ 0) then begin
      MESSAGE, /continue, "GDL was compiled without HDF5 support."
      MESSAGE, /con, "You must have HDF5 support to use this functionaly."
      EXIT, status=77
   endif
endif
;
; Only the external comparisons need h5diff (part of hdf5-tools).
have_h5diff = test_hdf5_has_tool('h5diff')
cumul_errors=0
;
TEST_HDF5_BYTE_ARRAY, cumul_errors
;
TEST_HDF5_STRING, cumul_errors
;
TEST_HDF5_EXTEND, cumul_errors, have_h5diff=have_h5diff
;
TEST_HDF5_ATTR, cumul_errors, have_h5diff=have_h5diff
;
TEST_HDF5_DATA, cumul_errors, have_h5diff=have_h5diff
;
TEST_HDF5_GROUP, cumul_errors, have_h5diff=have_h5diff
;
TEST_HDF5_OBJ_INFO, cumul_errors
;
TEST_HDF5_COMP, cumul_errors, have_h5diff=have_h5diff
;
TEST_HDF5_INTER, cumul_errors
;
; not checked in IDL
if (is_it_gdl EQ 1) then TEST_HDF5_EXTERNAL_LINK, cumul_errors
;
BANNER_FOR_TESTSUITE, 'TEST_HDF5', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end

