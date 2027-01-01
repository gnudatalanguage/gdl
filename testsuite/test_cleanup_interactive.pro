; Run prompt and reset checks in child sessions so RETALL and .RESET_SESSION
; cannot discard the test driver. CTest supplies the executable and timeout.
function CLEANUP_INTERACTIVE_QUOTE, value
if !VERSION.OS_FAMILY EQ 'Windows' then return, '"'+value+'"'
quote="'"
return, quote+STRJOIN(STRSPLIT(value, quote, /EXTRACT, /PRESERVE_NULL), $
                     quote+'"'+quote+'"'+quote)+quote
end

pro CLEANUP_INTERACTIVE_CHECK, context, name, commands, errors, $
                               required=required, forbidden=forbidden, diagnostics=diagnostics
OPENW, lun, context.input, /GET_LUN
PRINTF, lun, commands, FORMAT='(A)'
FREE_LUN, lun
command=context.command+' < '+CLEANUP_INTERACTIVE_QUOTE(context.input)+' 2>&1'
if !VERSION.OS_FAMILY EQ 'Windows' then begin
   SPAWN, command, output, EXIT_STATUS=status
endif else begin
   ; Keep the shell alive to translate a child's signal into an exit status.
   SPAWN, command+'; exit $?', output, /SH, EXIT_STATUS=status
endelse
log=STRJOIN(output, STRING(10b))
bad=status NE 0
for i=0,N_ELEMENTS(required)-1 do $
   if STRPOS(log, required[i]) LT 0 then bad=1
for i=0,N_ELEMENTS(forbidden)-1 do $
   if STRPOS(log, forbidden[i]) GE 0 then bad=1
if N_ELEMENTS(diagnostics) GT 0 then begin
   actual=['']
   foreach line, output do begin
      if (STRPOS(line, '% ACP_OPERATION:') EQ 0) OR $
         (STRPOS(line, '% ACP_OBJ::CLEANUP:') EQ 0) then actual=[actual, line]
   endforeach
   if ~ARRAY_EQUAL(actual, ['', diagnostics]) then bad=1
endif
if bad then begin
   ERRORS_ADD, errors, name+' (exit status '+STRTRIM(status, 2)+')'
   PRINT, log
endif
end

function CLEANUP_SHAPE_FDS, base
fds=FILE_SEARCH('/proc/self/fd/*')
count=0L
foreach ext, ['.shp', '.shx', '.dbf'] do count+=TOTAL(FILE_SAME(fds, base+ext))
return, count
end

pro TEST_CLEANUP_INTERACTIVE
errors=0
input=''
CATCH, error
if error NE 0 then begin
   CATCH, /CANCEL
   ERRORS_ADD, errors, 'test setup/execution: '+!ERROR_STATE.MSG
   GOTO, cleanup
endif
executable=GETENV('GDL_TEST_EXECUTABLE')
if executable EQ '' then executable=GET_PATH_TO_EXE()
command=CLEANUP_INTERACTIVE_QUOTE(executable)+' -quiet'
if !VERSION.OS_FAMILY EQ 'Windows' then begin
   command='set "GDL_STARTUP=" & set "IDL_STARTUP=" & '+command
endif else begin
   command='GDL_STARTUP= IDL_STARTUP= '+command
endelse
stamp=STRTRIM(STRING(SYSTIME(1), FORMAT='(F24.6)'), 2)
input=FILEPATH('gdl-cleanup-session-'+stamp+'.pro', /TMP)
context={command:command, input:input}

foreach command, [ $
   "o=OBJ_NEW('cleanup_exception_object', 0, 'interactive cleanup failure') & o=0", $
   'CLEANUP_EXCEPTION_PROMPT', 'CLEANUP_EXCEPTION_LOCAL'] do begin
   ; RETALL is read at the prompt where the error stopped inside CLEANUP.
   CLEANUP_INTERACTIVE_CHECK, context, command, [ $
      "RESOLVE_ROUTINE, 'test_cleanup_exceptions'", $
      command, $
      'RETALL', $
      'if SCOPE_LEVEL() NE 1 then EXIT, status=1', $
      'if EXECUTE(''MESSAGE, "expected error after RETALL"'') NE 0 then EXIT, status=3', $
      "if EXECUTE('value=42') NE 1 then EXIT, status=2", $
      "PRINT, 'CLEANUP_RETALL_OK'", $
      'EXIT'], errors, $
      REQUIRED=['CLEANUP_RETALL_OK', $
                'Execution halted at: CLEANUP_EXCEPTION_OBJECT::CLEANUP'], $
      FORBIDDEN=['ERROR: continued']
endforeach

; Do not wrap these calls in EXECUTE: it would mask caller-CATCH bugs.
CLEANUP_INTERACTIVE_CHECK, context, 'automatic cleanup IDL precedence', [ $
   'TEST_CLEANUP_PRECEDENCE, /REFERENCE_ONLY', $
   "PRINT, 'CLEANUP_PRECEDENCE_OK'", $
   'EXIT'], errors, REQUIRED=['CLEANUP_PRECEDENCE_OK'], $
   FORBIDDEN=['Execution halted at:', 'Error occurred at:'], $
   DIAGNOSTICS=['% ACP_OPERATION: primary failure', '% ACP_OBJ::CLEANUP: cleanup failed: A', $
      '% ACP_OPERATION: primary failure', '% ACP_OBJ::CLEANUP: cleanup failed: A', $
      '% ACP_OBJ::CLEANUP: cleanup failed: B', $
      REPLICATE('% ACP_OBJ::CLEANUP: cleanup failed: A', 6)]

CLEANUP_INTERACTIVE_CHECK, context, 'OBJ_DESTROY IDL error cases', [ $
   'TEST_OBJ_DESTROY_ERRORS', $
   'if SCOPE_LEVEL() NE 1 then EXIT, status=2', $
   "PRINT, 'OBJ_DESTROY_ERRORS_OK'", $
   'EXIT'], errors, REQUIRED=['OBJ_DESTROY_ERRORS_OK'], $
   FORBIDDEN=['Execution halted at:', 'Error occurred at:']

for mode=-1,3 do begin
   CLEANUP_INTERACTIVE_CHECK, context, 'caller CATCH, ON_ERROR='+STRTRIM(mode, 2), [ $
      "RESOLVE_ROUTINE, 'test_cleanup_exceptions'", $
      "caught=''", $
      'CLEANUP_EXCEPTION_CALLER_CATCH, '+STRTRIM(mode, 2)+', caught', $
      "if STRPOS(caught, 'secondary cleanup failure') LT 0 then EXIT, status=1", $
      'if SCOPE_LEVEL() NE 1 then EXIT, status=2', $
      'caught=0', $
      'CLEANUP_EXCEPTION_CATCH, caught', $
      'if caught NE 1 then EXIT, status=3', $
      "PRINT, 'CLEANUP_CALLER_CATCH_OK'", $
      'EXIT'], errors, REQUIRED=['CLEANUP_CALLER_CATCH_OK'], $
      FORBIDDEN=['Execution halted at:', 'Error occurred at:', '% CLEANUP_EXCEPTION_OBJECT::CLEANUP:']
endfor

; Outside EXECUTE: only the originating routine can use ON_IOERROR.
CLEANUP_INTERACTIVE_CHECK, context, 'ON_IOERROR scope outside EXECUTE', [ $
   "RESOLVE_ROUTINE, 'test_ioerror'", $
   "path=''", $
   'IOERROR_SCOPE_CATCH, path', $
   "if path NE ' caught' then EXIT, status=1", $
   'if SCOPE_LEVEL() NE 1 then EXIT, status=2', $
   "path=''", $
   'IOERROR_SCOPE_LOCAL, path', $
   "if path NE ' local_label' then EXIT, status=3", $
   "PRINT, 'IOERROR_SCOPE_OK'", $
   'EXIT'], errors, REQUIRED=['IOERROR_SCOPE_OK'], $
   FORBIDDEN=['Execution halted at:', 'Error occurred at:']

CLEANUP_INTERACTIVE_CHECK, context, 'cleanup during unwinding', [ $
   "RESOLVE_ROUTINE, 'test_cleanup_exceptions'", $
   'ON_ERROR, 1', $
   "if EXECUTE('CLEANUP_EXCEPTION_UNWIND') NE 0 then EXIT, status=1", $
   "if STRPOS(!ERROR_STATE.MSG, 'secondary cleanup failure') LT 0 then EXIT, status=2", $
   "if EXECUTE('value=42') NE 1 then EXIT, status=3", $
   "PRINT, 'CLEANUP_UNWIND_OK'", $
   'EXIT'], errors, REQUIRED=['secondary cleanup failure', 'CLEANUP_UNWIND_OK']

CLEANUP_INTERACTIVE_CHECK, context, 'array cleanup stops at first failure', [ $
   "RESOLVE_ROUTINE, 'test_cleanup_exceptions'", $
   'ON_ERROR, 1', $
   "objects=[OBJ_NEW('cleanup_exception_object', 0, 'first deferred cleanup failure'), "+ $
      "OBJ_NEW('cleanup_exception_object', 0, 'second deferred cleanup failure')]", $
   "if EXECUTE('objects=0') NE 0 then EXIT, status=1", $
   "if STRPOS(!ERROR_STATE.MSG, 'first deferred cleanup failure') LT 0 then EXIT, status=2", $
   "if EXECUTE('value=42') NE 1 then EXIT, status=3", $
   "PRINT, 'CLEANUP_MULTIPLE_OK'", $
   'EXIT'], errors, REQUIRED=['first deferred cleanup failure', 'CLEANUP_MULTIPLE_OK'], $
   FORBIDDEN=['second deferred cleanup failure']

resolve_objects="RESOLVE_ROUTINE, 'test_cleanup_exceptions'"
post_reset=['p=PTR_VALID(COUNT=n_ptr) & o=OBJ_VALID(COUNT=n_obj)', $
   'if n_ptr NE 0 OR n_obj NE 0 then EXIT, status=6', resolve_objects, $
   "o=OBJ_NEW('cleanup_exception_object', 2, 'ordinary cleanup after reset', /TRACE)", $
   'o=0', 'EXIT']
foreach reset, ['.RESET_SESSION', '.FULL_RESET_SESSION'] do begin
   foreach mode, [0, 2] do begin ; failing and successful CLEANUP
      for on_error=0,1 do begin
         name=reset+', mode='+STRTRIM(mode, 2)+', ON_ERROR='+STRTRIM(on_error, 2)
         CLEANUP_INTERACTIVE_CHECK, context, name, [ $
            resolve_objects, $
            'reset_sentinel=42', $
            "reset_object=OBJ_NEW('cleanup_exception_object', "+STRTRIM(mode, 2)+ $
               ", 'cleanup of main variable', /TRACE)", $
            'if ~OBJ_VALID(reset_object) then EXIT, status=5', $
            'ON_ERROR, '+STRTRIM(on_error, 2), $
            reset, $
            'if N_ELEMENTS(reset_sentinel) NE 0 then EXIT, status=1', $
            'if N_ELEMENTS(reset_object) NE 0 then EXIT, status=2', $
            'if SCOPE_LEVEL() NE 1 then EXIT, status=3', $
            "if EXECUTE('value=42') NE 1 then EXIT, status=4", $
            "PRINT, 'CLEANUP_RESET_OK'", $
            post_reset], errors, REQUIRED=['CLEANUP_RESET_OK', 'ordinary cleanup after reset'], $
            FORBIDDEN=['cleanup of main variable']
      endfor
   endforeach
   CLEANUP_INTERACTIVE_CHECK, context, reset+' from STOP', [ $
      resolve_objects, 'reset_sentinel=42', 'CLEANUP_EXCEPTION_STOP, /CHAIN', reset, $
      'if SCOPE_LEVEL() NE 1 then EXIT, status=1', $
      'if N_ELEMENTS(reset_sentinel) NE 0 then EXIT, status=2', $
      post_reset], errors, REQUIRED=['Stop encountered', 'ordinary cleanup after reset'], $
      FORBIDDEN=['cleanup of stopped local', 'cleanup of COMMON object']
endforeach

DEFSYSV, '!GDL_MAPS_DIR', EXISTS=has_maps
if has_maps && FILE_TEST('/proc/self/fd', /DIRECTORY) then begin
   fixture=FILEPATH('ne_110m_lakes.shp', ROOT_DIR=!GDL_MAPS_DIR, SUBDIRECTORY='low')
   if CALL_FUNCTION('SHAPELIB_EXISTS') && FILE_TEST(fixture, /REGULAR) then begin
      setup=["RESOLVE_ROUTINE, 'test_cleanup_interactive'", $
         "base=FILEPATH('ne_110m_lakes', ROOT_DIR=!GDL_MAPS_DIR, SUBDIRECTORY='low')"]
      foreach reset, ['.RESET_SESSION', '.FULL_RESET_SESSION'] do begin
         CLEANUP_INTERACTIVE_CHECK, context, reset+' closes shapefiles', [setup, $
            "a=OBJ_NEW('IDLffShape', base+'.shp')", $
            'one=CLEANUP_SHAPE_FDS(base)', 'if one LT 2 then EXIT, status=1', $
            "b=OBJ_NEW('IDLffShape')", "if ~b->OPEN(base+'.shp') then EXIT, status=2", $
            'if CLEANUP_SHAPE_FDS(base) NE 2*one then EXIT, status=3', $
            'b->CLOSE', 'if CLEANUP_SHAPE_FDS(base) NE one then EXIT, status=4', $
            "if ~b->OPEN(base+'.shp') then EXIT, status=5", reset, setup, $
            'if CLEANUP_SHAPE_FDS(base) NE 0 then EXIT, status=6', $
            "PRINT, 'SHAPE_RESET_OK'", 'EXIT'], errors, REQUIRED=['SHAPE_RESET_OK'], $
            FORBIDDEN=['Execution halted at:', 'Error occurred at:']
      endforeach
   endif
endif

CLEANUP_INTERACTIVE_CHECK, context, 'RETALL from STOP', [ $
   resolve_objects, 'CLEANUP_EXCEPTION_STOP', 'RETALL', $
   'if SCOPE_LEVEL() NE 1 then EXIT, status=1', 'EXIT'], errors, $
   REQUIRED=['Stop encountered', 'cleanup of stopped local']

cleanup:
CATCH, /CANCEL
if input NE '' then begin
   if FILE_TEST(input) then FILE_DELETE, input, /NOEXPAND_PATH
endif
BANNER_FOR_TESTSUITE, 'TEST_CLEANUP_INTERACTIVE', errors
if errors GT 0 then EXIT, status=1
end
