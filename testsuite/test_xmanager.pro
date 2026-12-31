pro test_xmanager
  if !version.os_family eq 'unix' and getenv('DISPLAY') eq '' then exit, status=77
  top = widget_base()
  row = widget_base(top)
  child = widget_base(row)
  original = child
  xmanager, 'child_registration', child, /no_block
  if child ne original then message, 'XMANAGER changed the child ID'
  if lookupmanagedwidget('child_registration') ne top then message, 'Wrong registered base'
  widget_control, top, /destroy
  if xregistered('child_registration', /noshow) then message, 'Destroyed base still registered'
end
