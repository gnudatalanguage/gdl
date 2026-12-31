pro test_widget_clear_events
  if !version.os_family eq 'unix' and getenv('DISPLAY') eq '' then begin
    print, 'test_widget_clear_events: no display, skipped'
    exit, status=77
  endif
  top = widget_base()
  base = widget_base(top)
  button = widget_button(base, value='A')
  sibling = widget_button(base, value='B')
  inner = widget_base(base)
  nested = widget_button(inner, value='C')
  widget_control, top, /realize
  widget_control, button, /destroy
  widget_control, top, /clear_events
  event = {id:long(nested), top:long(top), handler:0L}
  widget_control, nested, send_event=event
  received = widget_event(top, /nowait)
  if received.id ne nested then message, 'Nested event was not queued'
  widget_control, nested, send_event=event
  widget_control, top, /clear_events
  received = widget_event(top, /nowait)
  if received.id ne 0 then message, 'Nested event survived CLEAR_EVENTS'
  children = widget_info(base, /all_children)
  if n_elements(children) ne 2 or children[0] ne sibling or children[1] ne inner then $
    message, 'Destroyed button still listed among children'
  widget_control, inner, /destroy
  widget_control, top, /clear_events
  children = widget_info(base, /all_children)
  if n_elements(children) ne 1 or children[0] ne sibling then $
    message, 'Destroyed container still listed among children'
  widget_control, sibling, /destroy
  widget_control, top, /clear_events
  widget_control, top, /destroy
end
