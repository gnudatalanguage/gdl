;
; Address of the HTTP server started by with_http_server.py, as in
; "http://127.0.0.1:40000". Without the server the test is skipped
; (exit status 77), or '' is returned if NO_EXIT is set.
;
function HTTP_TEST_URL, no_exit=no_exit
;
url=GETENV('GDL_TEST_HTTP_URL')
if url EQ '' then begin
   MESSAGE, /continue, 'No test server. Run this test with testsuite/with_http_server.py'
   if ~KEYWORD_SET(no_exit) then EXIT, status=77
endif
return, url
;
end
