; Under GNU GPL v2+
;
; READ from the standard input, when it is not a terminal. A second GDL or
; IDL reads our lines.
;
; ---------------------------------------
;
; The commands come from the standard input too. Each reader has to continue
; exactly where the one before it ended.
;
pro TEST_READ_STDIN_COMMANDS, cumul_errors
;
errors=0
;
; Several tests can run at the same time.
commands='test_read_stdin_'+STRTRIM(RANDOMU(seed,/ulong),2)+'.txt'
CD, FILEPATH('', /tmp), current=cur
;
; The lines with the numbers end with CR LF.
cr=STRING(13B)
OPENW, lun, commands, /get_lun
PRINTF, lun, "number=0 & line='old'"
formats=['', ", format='(I2)'"]
for i=0, N_ELEMENTS(formats)-1 do begin
   PRINTF, lun, "READ, number, prompt=''"+formats[i]
   PRINTF, lun, '4'+STRTRIM(i,2)+cr
   PRINTF, lun, "print, 'number', number, format='(A,1X,I0)'"
   PRINTF, lun, "READ, line, prompt=''"
   PRINTF, lun, ''
   PRINTF, lun, "print, 'line', line, number, format='(A,1X,""<"",A,"">"",1X,I0)'"
endfor
PRINTF, lun, 'at_end=EOF(0)'
PRINTF, lun, "print, 'EOF', at_end, format='(A,1X,I0)'"
expected=['number 40', 'line <> 40', 'number 41', 'line <> 41', 'EOF 0']
;
; In IDL the input of GET_KBRD must be a terminal.
DEFSYSV, '!GDL', exists=is_gdl
if is_gdl then begin
   PRINTF, lun, "READ, number, prompt='' & key=GET_KBRD(0)"
   PRINTF, lun, '42'+cr
   PRINTF, lun, 'X'
   PRINTF, lun, "print, 'key', BYTE(key), format='(A,1X,I0)'"
   expected=[expected, 'key 88']
endif
PRINTF, lun, 'EXIT'
FREE_LUN, lun
;
SPAWN, ['/bin/sh', '-c', 'exec "$0" -quiet < "$1" 2>&1', GET_PATH_TO_EXE(), commands], $
       result, /noshell
FILE_DELETE, commands
CD, cur
;
for i=0, N_ELEMENTS(expected)-1 do $
   if TOTAL(STRPOS(result, expected[i]) GE 0) NE 1 then ERRORS_ADD, errors, 'Missing : '+expected[i]
if errors GT 0 then print, result, format='(A)'
;
BANNER_FOR_TESTSUITE, 'TEST_READ_STDIN_COMMANDS', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; ---------------------------------------
;
; A program can send us a line that ends with CR, and wait for our reply
; before it sends more. READ must not wait to see if an LF follows the CR.
;
; The second GDL reads a number with the given statement. As its reply, it
; creates a file. Then it gets the LF after the CR, and the next line.
;
pro TEST_READ_STDIN_REPLY, statement, cumul_errors
;
errors=0
;
suffix='_'+STRTRIM(RANDOMU(seed,/ulong),2)
commands='test_read_stdin_commands'+suffix+'.pro'
reply='test_read_stdin_reply'+suffix+'.txt'
CD, FILEPATH('', /tmp), current=cur
;
OPENW, lun, commands, /get_lun
PRINTF, lun, "number=0 & line=''"
PRINTF, lun, statement
PRINTF, lun, "OPENW, lun, '"+reply+"', /get_lun & FREE_LUN, lun"
PRINTF, lun, "READ, line, prompt=''"
PRINTF, lun, "print, number, line, EOF(0), format='(I0,1X,A,1X,I0)'"
PRINTF, lun, "EXIT"
FREE_LUN, lun
;
; Without a reply in 20 seconds the rest is not sent.
send='printf "42\r"; n=0; '+ $
     'while [ ! -f "$2" ] && [ $n -lt 200 ]; do sleep 0.1; n=$((n+1)); done; '+ $
     '[ ! -f "$2" ] || printf "\nnext\r"'
SPAWN, ['/bin/sh', '-c', '('+send+') | "$0" -quiet "$1" 2>&1', GET_PATH_TO_EXE(), commands, reply], $
       result, /noshell
FILE_DELETE, [commands, reply], /allow_nonexistent
CD, cur
;
if TOTAL(result EQ '42 next 1') NE 1 then begin
   ERRORS_ADD, errors, 'Waits after CR : '+statement
   print, result, format='(A)'
endif
;
BANNER_FOR_TESTSUITE, 'TEST_READ_STDIN_REPLY', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; ---------------------------------------
;
pro TEST_READ_STDIN, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_READ_STDIN, help=help, test=test, no_exit=no_exit'
   return
endif
;
if !version.os_family EQ 'Windows' then begin
   MESSAGE, 'Needs the shell sh : skipping', /continue
   if ~KEYWORD_SET(no_exit) then EXIT, status=77
   return
endif
;
cumul_errors=0
TEST_READ_STDIN_COMMANDS, cumul_errors
;
; IDL waits for the byte after the CR, so there it would never reply.
DEFSYSV, '!GDL', exists=is_gdl
if is_gdl then TEST_READ_STDIN_REPLY, "READ, number, prompt=''", cumul_errors
;
BANNER_FOR_TESTSUITE, 'TEST_READ_STDIN', cumul_errors
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
