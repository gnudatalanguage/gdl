; support for obsolete pro/func.
function handle_create,id,first_child=first_child,no_copy=no_copy,sibling=sibling,value=value
; note:first_child & sibling are ignored.
common gdlhandles,ids,ptrs,parentid
; without value, the handle is empty: its pointer is valid but has no data
if n_elements(value) eq 0 then ptr=ptr_new(/allocate_heap) else ptr=ptr_new(value,no_copy=no_copy)
if n_elements(ids) eq 0 then begin 
 last=1L
 ids=[last]
 ptrs=[ptr]
 if (n_params() eq 0) then parentid=[0] else parentid=[id] 
endif else begin
 last=n_elements(ids)+1L ; not ids[-1]+1: freed ids are set to -1
 ids=[ids,last]
 ptrs=[ptrs,ptr]
 if (n_params() eq 0) then parentid=[parentid,0] else parentid=[parentid,id] 
end
return,last
end

