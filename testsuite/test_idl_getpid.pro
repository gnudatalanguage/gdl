; Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
; GNU GPL version 2 or later
;
; Checks IDL_GETPID against the shell and ps on Unix, and SPAWN on Windows.
;
; The test runs only in GDL for now. IDL has this function since version 9.3,
; and we had no such IDL to check it. An older IDL does not even compile a
; direct call, so the calls here use CALL_FUNCTION or EXECUTE.
;
; -----------------------------------------------
;
; The number that a shell command prints. /NOSHELL makes the shell a direct
; child of this process, so $PPID in the command is our own process ID.
;
function TEST_IDL_GETPID_SHELL, command
;
SPAWN, ['/bin/sh', '-c', command], output, /NOSHELL
output=STRTRIM(output[0], 2)
if ~STREGEX(output, '^[0-9]+$', /BOOLEAN) then return, -1L
return, LONG(output)
end
;
; -----------------------------------------------
;
pro TEST_IDL_GETPID_BASIC, cumul_errors
;
errors=0
;
pid=CALL_FUNCTION('IDL_GETPID')
parent=CALL_FUNCTION('IDL_GETPID', /PARENT)
;
if SIZE(pid, /TYPE) NE 3 then ERRORS_ADD, errors, 'process ID is not LONG'
if SIZE(parent, /TYPE) NE 3 then ERRORS_ADD, errors, 'parent process ID is not LONG'
if SIZE(pid, /N_DIMENSIONS) NE 0 then ERRORS_ADD, errors, 'process ID is not a scalar'
if SIZE(parent, /N_DIMENSIONS) NE 0 then ERRORS_ADD, errors, 'parent process ID is not a scalar'
if pid LE 0 then ERRORS_ADD, errors, 'process ID is not positive'
if parent EQ pid then ERRORS_ADD, errors, 'parent has our process ID'
if CALL_FUNCTION('IDL_GETPID', PARENT=0) NE pid then ERRORS_ADD, errors, 'PARENT=0 is not ignored'
;
direct=[-1L, -1L]
if ~EXECUTE('direct=[IDL_GETPID(), IDL_GETPID(/PARENT)]') then ERRORS_ADD, errors, 'direct call failed'
if ~ARRAY_EQUAL(direct, [pid, parent]) then ERRORS_ADD, errors, 'direct call gives other process IDs'
;
BANNER_FOR_TESTSUITE, 'TEST_IDL_GETPID_BASIC', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; -----------------------------------------------
;
pro TEST_IDL_GETPID_UNIX, cumul_errors
;
errors=0
;
pid=CALL_FUNCTION('IDL_GETPID')
expected=TEST_IDL_GETPID_SHELL('echo $PPID')
if pid NE expected then ERRORS_ADD, errors, 'process ID is '+ $
   STRTRIM(pid, 2)+', the shell reports '+STRTRIM(expected, 2)
;
; Small Linux systems have no ps, or one without the option -p
parent=CALL_FUNCTION('IDL_GETPID', /PARENT)
expected=TEST_IDL_GETPID_SHELL('ps -o ppid= -p $PPID 2>/dev/null || ' + $
                               'sed -n "s/^PPid:[^0-9]*//p" /proc/$PPID/status')
if parent NE expected then ERRORS_ADD, errors, 'parent process ID is '+ $
   STRTRIM(parent, 2)+', the system reports '+STRTRIM(expected, 2)
;
BANNER_FOR_TESTSUITE, 'TEST_IDL_GETPID_UNIX', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; -----------------------------------------------
;
pro TEST_IDL_GETPID_WINDOWS, cumul_errors
;
errors=0
;
; /NOSHELL makes the second GDL our direct child. SPAWN gets its PID
; from CreateProcess, independently of the child's IDL_GETPID calls.
exe=GETENV('GDL_BUILD_EXECUTABLE')
if exe EQ '' then exe=GET_PATH_TO_EXE()
cmd='"'+exe+'" -quiet -e "print, IDL_GETPID(), IDL_GETPID(/PARENT)"'
SPAWN, cmd, output, /NOSHELL, PID=child, EXIT_STATUS=status
if status NE 0 then begin
   ERRORS_ADD, errors, 'child GDL exited with status '+STRTRIM(status, 2)
endif else begin
   expected=STRTRIM(child, 2)+' '+STRTRIM(CALL_FUNCTION('IDL_GETPID'), 2)
   actual=STRTRIM(STRCOMPRESS(STRJOIN(output, ' ')), 2)
   if actual NE expected then ERRORS_ADD, errors, $
      'child reported "'+actual+'", expected "'+expected+'"'
endelse
;
BANNER_FOR_TESTSUITE, 'TEST_IDL_GETPID_WINDOWS', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; -----------------------------------------------
;
pro TEST_IDL_GETPID, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_IDL_GETPID, help=help, test=test, no_exit=no_exit'
   return
endif
;
DEFSYSV, '!GDL', EXISTS=is_gdl
if ~is_gdl then begin
   MESSAGE, /continue, 'This test runs only in GDL.'
   return
endif
;
cumul_errors=0
;
TEST_IDL_GETPID_BASIC, cumul_errors
if !VERSION.OS_FAMILY EQ 'unix' then TEST_IDL_GETPID_UNIX, cumul_errors
if !VERSION.OS_FAMILY EQ 'Windows' then TEST_IDL_GETPID_WINDOWS, cumul_errors
;
BANNER_FOR_TESTSUITE, 'TEST_IDL_GETPID', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
