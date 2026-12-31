pro test_widget_event_nowait
  if !version.os_family eq 'unix' and getenv('DISPLAY') eq '' then exit, status=77
  top = widget_base()
  a = widget_button(top, value='A')
  b = widget_button(top, value='B')
  widget_control, top, /realize
  widget_control, a, send_event={id:long(a), top:long(top), handler:0L, seq:1L}
  event = widget_event(b, /nowait)
  if event.id ne 0 then message, 'Expected no event for B'
  widget_control, b, send_event={id:long(b), top:long(top), handler:0L, seq:2L}
  widget_control, a, send_event={id:long(a), top:long(top), handler:0L, seq:3L}
  event = widget_event(b, /nowait)
  if event.id ne b or event.seq ne 2 then message, 'Missed event for B'
  first = widget_event(a, /nowait)
  last = widget_event(a, /nowait)
  if first.seq ne 1 or last.seq ne 3 then message, 'Events for A were lost or reordered'
  widget_control, top, /destroy
end
