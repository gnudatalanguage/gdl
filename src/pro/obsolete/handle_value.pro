; support for obsolete pro/func.
pro handle_value,id,value,no_copy=no_copy,set=set
common gdlhandles
if n_params() ne 2 then return
w=where(ids eq id, count)
if count ne 1 then return
if keyword_set(set) then begin
    ptr_free,ptrs[w]
    ptrs[w]=ptr_new(value,no_copy=no_copy)
endif else begin
    ptr=ptrs[w[0]]
    if n_elements(*ptr) gt 0 then begin
        if keyword_set(no_copy) then value=temporary(*ptr) else value=*ptr
    endif else begin
        ; empty handle: value becomes undefined
        if n_elements(value) gt 0 then void=temporary(value)
    endelse
endelse
end
