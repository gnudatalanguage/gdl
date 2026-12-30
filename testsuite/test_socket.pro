;
; Read replies of the HTTP server of with_http_server.py through SOCKET.
;
; ---------------------------------------
;
; Request a page and read the header up to the empty line at its end.
; What READF, READU and EOF see next is the page itself.
;
function SOCKET_FOR_PAGE, path, errors
;
server=PARSE_URL(GETENV('GDL_TEST_HTTP_URL'))
SOCKET, unit, server.host, LONG(server.port), /get_lun, /swap_if_little_endian, $
        connect_timeout=10, read_timeout=10
PRINTF, unit, 'GET '+path+' HTTP/1.0'
PRINTF, unit, ''
;
; EOF must wait for the reply. The server delays the one for /steps.
if EOF(unit) then ERRORS_ADD, errors, 'EOF before the reply'
;
; the lines end with CR LF
line=''
READF, unit, line
if STRPOS(line, ' 200 ') LT 0 then ERRORS_ADD, errors, 'Bad reply : '+line
length=0
repeat begin
   READF, unit, line
   if STRPOS(line, 'Content-Length: ') EQ 0 then length=FIX(STRMID(line,16))
endrep until STRLEN(line) LE 1
if length EQ 0 then ERRORS_ADD, errors, 'Header not read'
return, unit
;
end
;
; ---------------------------------------
;
pro TEST_SOCKET_READF, cumul_errors
;
errors=0
unit=SOCKET_FOR_PAGE('/lines', errors)
;
lines=STRARR(2)
READF, unit, lines
if ~ARRAY_EQUAL(lines, ['one','two']) then ERRORS_ADD, errors, 'Bad strings'
;
; the rest of the line is skipped
number=0
READF, unit, number
if number NE 1 then ERRORS_ADD, errors, 'Bad number'
;
numbers=INTARR(2,2)
READF, unit, numbers
if ~ARRAY_EQUAL(numbers, [2,3,4,5]) then ERRORS_ADD, errors, 'Bad numbers on two lines'
;
; no line feed at the end
line=''
READF, unit, line
if line NE 'last' then ERRORS_ADD, errors, 'Bad last line : '+line
;
if ~EOF(unit) then ERRORS_ADD, errors, 'No EOF after READF'
FREE_LUN, unit
;
BANNER_FOR_TESTSUITE, 'TEST_SOCKET_READF', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; ---------------------------------------
;
; Lines, bytes and lines again, longer than the receive buffer
;
pro TEST_SOCKET_RECORDS, cumul_errors
;
errors=0
unit=SOCKET_FOR_PAGE('/records', errors)
;
; The last field of a structure must not take the next line with it.
record={n:0}
line=''
READF, unit, record
READF, unit, line
if record.n NE 41 or line NE 'next' then ERRORS_ADD, errors, 'Lost line after structure'
;
if EOF(unit) then ERRORS_ADD, errors, 'EOF before binary data'
data=BYTARR(10240)
READU, unit, data, transfer_count=count
if count NE 10240 or ~ARRAY_EQUAL(data,BINDGEN(10240)) then ERRORS_ADD, errors, 'Bad binary record'
READF, unit, line
if line NE 'last' then ERRORS_ADD, errors, 'Bad line after READU'
;
; A CR alone also ends a line.
number=0
READF, unit, number
READF, unit, line
if number NE 42 or line NE 'end' then ERRORS_ADD, errors, 'Lost line after CR'
if ~EOF(unit) then ERRORS_ADD, errors, 'No EOF after the last line'
FREE_LUN, unit
;
BANNER_FOR_TESTSUITE, 'TEST_SOCKET_RECORDS', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; ---------------------------------------
;
; The server waits for a line from us before each step, and sends the
; step in several parts, with pauses. No data are waiting when we read.
;
pro TEST_SOCKET_STEPS, cumul_errors
;
errors=0
unit=SOCKET_FOR_PAGE('/steps', errors)
;
; '7<CR>'. IDL waits for the byte after the CR, so there we have to ask for
; the next step first.
DEFSYSV, '!GDL', exists=is_gdl
PRINTF, unit, 'CR'
if ~is_gdl then PRINTF, unit, 'number'
number=0
READF, unit, number
if number NE 7 then ERRORS_ADD, errors, 'Bad number before CR'
;
; '<LF>4', '2 rest<CR>' and '<LF>'
if is_gdl then PRINTF, unit, 'number'
if EOF(unit) then ERRORS_ADD, errors, 'EOF before the number'
READF, unit, number
if number NE 42 then ERRORS_ADD, errors, 'Bad number in parts'
;
; 'ne', 'xt<CR>' and '<LF>'
PRINTF, unit, 'line'
line=''
READF, unit, line
if line NE 'next' then ERRORS_ADD, errors, 'Bad line in parts : '+line
;
; The first byte is an LF, which does not belong to the line before.
PRINTF, unit, 'bytes'
data=BYTARR(256)
READU, unit, data
if ~ARRAY_EQUAL(data, [10B,BINDGEN(255)]) then ERRORS_ADD, errors, 'Bad bytes in parts'
;
; EOF must wait until the server closes the connection.
PRINTF, unit, 'end'
if ~EOF(unit) then ERRORS_ADD, errors, 'No EOF after the last step'
FREE_LUN, unit
;
BANNER_FOR_TESTSUITE, 'TEST_SOCKET_STEPS', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; ---------------------------------------
;
; Ctrl-C must end a statement that waits for data. This stops the program, so
; it needs a second GDL, which reads its commands from a file. We do not
; request a page. The server closes the connection after 20 seconds.
;
pro TEST_SOCKET_INTERRUPT, cumul_errors
;
errors=0
server=PARSE_URL(GETENV('GDL_TEST_HTTP_URL'))
statements=['READF, unit, line', "READF, unit, line, format='(A)'", $
            'READU, unit, data', 'print, EOF(unit)']
;
OPENW, lun, 'interrupt.txt', /get_lun
PRINTF, lun, "SOCKET, unit, '"+server.host+"', "+server.port+", /get_lun"
PRINTF, lun, "line='' & data=BYTARR(9)"
; the parent of the shell is the second GDL
interrupt="SPAWN, '(sleep 1; kill -INT $PPID) >/dev/null 2>&1 &', /sh"
for i=0, N_ELEMENTS(statements)-1 do begin
   PRINTF, lun, 'start=SYSTIME(1) & '+interrupt+' & '+statements[i]
   PRINTF, lun, 'time=SYSTIME(1)-start'
   PRINTF, lun, "if time GT 0.9 and time LT 15 then print, 'interrupted "+STRTRIM(i,2)+"'"
endfor
FREE_LUN, lun
;
SPAWN, ['/bin/sh', '-c', 'exec "$0" -quiet < interrupt.txt 2>&1', GET_PATH_TO_EXE()], $
       result, /noshell
for i=0, N_ELEMENTS(statements)-1 do $
   if TOTAL(result EQ 'interrupted '+STRTRIM(i,2)) NE 1 then $
      ERRORS_ADD, errors, 'Ctrl-C did not end '+statements[i]
; With gdl -e this would be a crash.
if TOTAL(STRPOS(result, 'Exception') GE 0) GT 0 then $
   ERRORS_ADD, errors, 'C++ exception after Ctrl-C'
if errors GT 0 then print, result, format='(A)'
;
BANNER_FOR_TESTSUITE, 'TEST_SOCKET_INTERRUPT', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; ---------------------------------------
;
; The page holds the bytes 0 to 255.
;
pro TEST_SOCKET_READU, cumul_errors
;
errors=0
unit=SOCKET_FOR_PAGE('/bytes', errors)
;
; Several variables at once. An undefined one becomes a FLOAT (#2373).
two=BYTARR(2)
short=0
struct={b:0B, l:0L}
READU, unit, two, undefined, short, struct
;
expected=FLOAT([2B,3B,4B,5B], 0)
SWAP_ENDIAN_INPLACE, expected, /swap_if_little_endian
if ~ARRAY_EQUAL(two, [0B,1B]) then ERRORS_ADD, errors, 'Bad bytes'
if SIZE(undefined,/type) NE 4 then ERRORS_ADD, errors, 'Undefined variable is not a FLOAT' $
else if undefined NE expected then ERRORS_ADD, errors, 'Bad FLOAT'
if short NE '0607'x then ERRORS_ADD, errors, 'Bad INT'
if struct.b NE 8B or struct.l NE '090A0B0C'xl then ERRORS_ADD, errors, 'Bad structure'
;
; The next call continues where the previous one ended.
rest=BYTARR(240)
READU, unit, rest
if ~ARRAY_EQUAL(rest, BINDGEN(240)+13B) then ERRORS_ADD, errors, 'Bad remaining bytes'
;
; The peer has closed the connection : 6 bytes are requested, 3 are left.
tail=BYTARR(6)+1B
ON_IOERROR, at_end
READU, unit, tail, transfer_count=count
ERRORS_ADD, errors, 'No error at the end of the data'
at_end:
ON_IOERROR, null
if ~ARRAY_EQUAL(tail, [253B,254B,255B,0B,0B,0B]) then ERRORS_ADD, errors, 'Bad last bytes'
if count NE 0 then ERRORS_ADD, errors, 'Bad transfer count'
if ~EOF(unit) then ERRORS_ADD, errors, 'No EOF after READU'
FREE_LUN, unit
;
BANNER_FOR_TESTSUITE, 'TEST_SOCKET_READU', errors, /short
ERRORS_CUMUL, cumul_errors, errors
;
end
;
; ---------------------------------------
;
pro TEST_SOCKET, help=help, test=test, no_exit=no_exit
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_SOCKET, help=help, test=test, no_exit=no_exit'
   return
endif
;
if HTTP_TEST_URL(no_exit=no_exit) EQ '' then return
;
cumul_errors=0
TEST_SOCKET_READF, cumul_errors
TEST_SOCKET_READU, cumul_errors
TEST_SOCKET_RECORDS, cumul_errors
TEST_SOCKET_STEPS, cumul_errors
TEST_SOCKET_INTERRUPT, cumul_errors
;
BANNER_FOR_TESTSUITE, 'TEST_SOCKET', cumul_errors
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
