pro test_spawn_shell_keywords
  ; SH is a Unix-only keyword.
  if !version.os_family eq 'Windows' then exit, status=77

  catch, error
  if error ne 0 then begin
    catch, /cancel
    if !error_state.msg eq 'SPAWN: Conflicting keywords.' then return
    print, !error_state.msg
  endif else begin
    spawn, ['/bin/echo', 'unexpected'], output, /sh, /noshell
    catch, /cancel
    print, 'SPAWN accepted both /SH and /NOSHELL.'
  endelse
  exit, status=1
end
