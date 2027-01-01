;
; AC 22 Feb 2017
;
; Testing the IDLnetURL class with very basic fonctionnalies
;
; No internet connection is needed : with_http_server.py starts a
; private HTTP server on this computer and runs the test with it. In the
; build directory : ctest -V -R test_idlneturl
;
; Very very limited but working version :
; improvments needed (no outputs ...)
;
; ---------------------------------------
; Modifications history :
;
; - 2025-Dec-06 : AC. Add a super basic test ...
;  Use the external variable IDLNETURL_VERBOSE=1
;
; - 2026-Dec-29 : read from a local server instead of a remote one, work
;  in a private directory. New TEST_IDLNETURL_HTTP : status, headers,
;  redirection, binary data, POST.
;
; - 2026-Dec-31 : an empty page
;
; ---------------------------------------
;
; IDLnetURL object for a page of the local server
;
function IDLNETURL_FOR_PAGE, path
;
server=PARSE_URL(GETENV('GDL_TEST_HTTP_URL'))
oUrl = OBJ_NEW('IDLnetUrl')
oUrl->SetProperty, URL_SCHEME = server.scheme
oUrl->SetProperty, URL_HOSTNAME = server.host
oUrl->SetProperty, URL_PORT = server.port
oUrl->SetProperty, URL_PATH = path
return, oUrl
;
end
;
; ---------------------------------------
;
pro TEST_IDLNETURL_BASIC, cumul_errors, test=test, verbose=verbose
;
errors=0
;
oUrl = IDLNETURL_FOR_PAGE('idlneturl4gdl.txt')
;
; check filename
;
retrievedFilePath = oUrl->Get()
cd, cur=cur
if (cur+PATH_SEP()+'idl.dat' NE retrievedFilePath) then $
   ERRORS_ADD, errors, 'bad path & filename !'
if  KEYWORD_SET(verbose) then print, 'Path & File : ', retrievedFilePath
;
; check content
;
retrieved_content = oUrl->Get(/string_array)
if (retrieved_content NE 'AC 22 Feb 2017') then $
   ERRORS_ADD, errors, 'bad content !'
if  KEYWORD_SET(verbose) then print, 'File content : ', retrieved_content
OBJ_DESTROY, oUrl
;
; --------------
;
BANNER_FOR_TESTSUITE, "TEST_IDLNETURL_BASIC", errors, /short, verb=verbose
ERRORS_CUMUL, cumul_errors, errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
pro INTERNAL_SEP, indice, debut=debut, fin=fin
separateur='=-=-=-=-=-=-=-'
if KEYWORD_SET(debut) then txt=separateur+' begin '+STRING(indice)
if KEYWORD_SET(fin) then txt=separateur+' end '+STRING(indice)
print, STRCOMPRESS(txt+' '+separateur)
end
; ---------------------------------------
;
pro TEST_IDLNETURL_FULL, cumul_errors, test=test, no_exit=no_exit, verbose=verbose
;
separateur='=-=-=-=-=-=-=-'
;
errors=0
;
FileName='idlneturl4gdl.txt'
;
expected_content='AC 22 Feb 2017'
;
CD, current=cur
localPaths=['','','SubDirNetUrl/','../'+FILE_BASENAME(cur)+'/SubDirNetUrl/']
;
for ii=0, N_ELEMENTS(localPaths)-1 do begin
   if KEYWORD_SET(verbose) then INTERNAL_SEP, ii, /debut
   localFullPath=localPaths[ii]+FileName
   ;;
   if ii GT 0 then begin
      localFullPath=localFullPath+'_'+GDL_IDL_FL()+'_'+STRTRIM(ii,2)
   endif
   ;; cleaning local file
   if FILE_TEST(localFullPath) then begin
      print, 'Removing pre-existing file : '+localFullPath
      FILE_DELETE, localFullPath
   endif
   if STRLEN(localPaths[ii]) GT 0 then begin
      if ~FILE_TEST(localPaths[ii],/dir) then begin
         print, 'Path not found : ', localPaths[ii]
         FILE_MKDIR, localPaths[ii]
         if ~FILE_TEST(localPaths[ii],/dir) then begin
            ERRORS_ADD, errors, 'Path not created : '+localPaths[ii]
            break
         endif
         print, 'Path created : ', localPaths[ii]
      endif
   endif
   ;;
   oUrl = IDLNETURL_FOR_PAGE(FileName)
   oUrl->SetProperty, URL_USERNAME = ''
   oUrl->SetProperty, URL_PASSWORD = ''
   if (ii GT 0) then begin
      retrievedFilePath = oUrl->Get(FILENAME=localFullPath)
   endif else begin
      retrievedFilePath = oUrl->Get() ;; only the basic one
      ;;
      ;; AC 2018-sep-20 : something is not clear here :((
      ;; IDL return undocumented "idl.dat" if we use:
      ;; string=content
      retrieved_content = oUrl->Get(/string_array)
      if (expected_content NE retrieved_content) then $
         ERRORS_ADD, errors, 'Bad content with /string_array'
   endelse
   oUrl->CloseConnections
   OBJ_DESTROY, oUrl
   ;;
   ;; is the file really arrived ?!
   ;;
   if KEYWORD_SET(verbose) then begin
      print, "step      : ", ii
      print, "Input file name     :", localFullPath
      print, "Full retrieved file :", retrievedFilePath
   endif
   ;;
   if FILE_TEST(retrievedFilePath) then begin
      ;;
      ;; reading back the file
      ;;
      tmp=''
      OPENR, lun, retrievedFilePath, /get_lun
      READF, lun, tmp
      CLOSE, lun
      FREE_lun, lun
      ;;
      ;; is the content as expected ?
      if (expected_content NE tmp) then ERRORS_ADD, errors, 'Bad content in file'
   endif else begin
      ERRORS_ADD, errors, 'Missing file : '+retrievedFilePath
   endelse
   if KEYWORD_SET(verbose) then INTERNAL_SEP, ii, /fin
endfor
; --------------
;
BANNER_FOR_TESTSUITE, "TEST_IDLNETURL_FULL", errors, /short, verb=verbose
ERRORS_CUMUL, cumul_errors, errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
;
; IDL may throw an error for a page that does not exist
;
function IDLNETURL_STATUS, path
;
oUrl = IDLNETURL_FOR_PAGE(path)
CATCH, error
if error EQ 0 then content = oUrl->Get(/buffer) else CATCH, /cancel
oUrl->GetProperty, RESPONSE_CODE = status
OBJ_DESTROY, oUrl
return, status
;
end
;
; ---------------------------------------
;
pro TEST_IDLNETURL_HTTP, cumul_errors, test=test, verbose=verbose
;
errors=0
;
if IDLNETURL_STATUS('idlneturl4gdl.txt') NE 200 then ERRORS_ADD, errors, 'Bad status, page exists'
if IDLNETURL_STATUS('missing') NE 404 then ERRORS_ADD, errors, 'Bad status, page is missing'
;
; every byte value must survive
;
oUrl = IDLNETURL_FOR_PAGE('bytes')
content = oUrl->Get(/buffer)
if ~ARRAY_EQUAL(content, BINDGEN(256)) then ERRORS_ADD, errors, 'Bad content with /buffer'
oUrl->GetProperty, CONTENT_TYPE = type, RESPONSE_HEADER = header
if STRPOS(type, 'application/octet-stream') NE 0 then ERRORS_ADD, errors, 'Bad content type'
if STRPOS(header, 'Content-Length: 256') LT 0 then ERRORS_ADD, errors, 'Bad response header'
OBJ_DESTROY, oUrl
;
oUrl = IDLNETURL_FOR_PAGE('redirect')
content = oUrl->Get(/string_array)
if (content[0] NE 'AC 22 Feb 2017') then ERRORS_ADD, errors, 'Bad content after redirection'
OBJ_DESTROY, oUrl
;
; an empty page
;
oUrl = IDLNETURL_FOR_PAGE('empty')
content = oUrl->Get(/string_array)
if (N_ELEMENTS(content) NE 1 or content[0] NE '') then ERRORS_ADD, errors, 'Bad content of an empty page'
OBJ_DESTROY, oUrl
;
; the server sends the request back
;
oUrl = IDLNETURL_FOR_PAGE('request')
oUrl->SetProperty, HEADERS = ['X-First: one','X-Second: two']
content = oUrl->Get(/string_array)
if KEYWORD_SET(verbose) then print, content
if TOTAL(content EQ 'X-First: one') NE 1 then ERRORS_ADD, errors, 'First header not sent'
if TOTAL(content EQ 'X-Second: two') NE 1 then ERRORS_ADD, errors, 'Second header not sent'
OBJ_DESTROY, oUrl
;
; the server sends the text back. Put encloses it in '', which are not
; quotes for Windows
;
if !version.os_family NE 'Windows' then begin
   oUrl = IDLNETURL_FOR_PAGE('post')
   filename = oUrl->Put('some text', /buffer, /post)
   content=''
   OPENR, lun, filename, /get_lun
   READF, lun, content
   FREE_LUN, lun
   if (content NE 'POST some text') then ERRORS_ADD, errors, 'Bad POST'
   OBJ_DESTROY, oUrl
endif
;
BANNER_FOR_TESTSUITE, "TEST_IDLNETURL_HTTP", errors, /short, verb=verbose
ERRORS_CUMUL, cumul_errors, errors
if KEYWORD_SET(test) then STOP
;
end
;
; ---------------------------------------
;
pro TEST_IDLNETURL, help=help, test=test, no_exit=no_exit, verbose=verbose
;
if KEYWORD_SET(help) then begin
   print, 'pro TEST_IDLNETURL, help=help, test=test, no_exit=no_exit'
   return
endif
;
if HTTP_TEST_URL(no_exit=no_exit) EQ '' then return
;
; the GDL version of IDLnetURL runs the command "curl"
;
if GDL_IDL_FL() EQ 'GDL' then begin
   SPAWN, 'curl --version', result, error_result
   if STRMID(result[0], 0, 5) NE 'curl ' then begin
      MESSAGE, /continue, 'The command curl was not found'
      if ~KEYWORD_SET(no_exit) then EXIT, status=77
      return
   endif
endif
;
; The files are written into the current directory, which is the private
; directory of with_http_server.py.
;
; AC 2025 : to activate internal verbosity in IDLnetURL
; (without the keyword, the external variable is used as it is)
old_verbosity=GETENV('IDLNETURL_VERBOSE')
if KEYWORD_SET(verbose) then SETENV, 'IDLNETURL_VERBOSE=1'
;
cumul_errors=0

TEST_IDLNETURL_BASIC, cumul_errors, test=test, verbose=verbose
TEST_IDLNETURL_FULL, cumul_errors, test=test, verbose=verbose
TEST_IDLNETURL_HTTP, cumul_errors, test=test, verbose=verbose
;
if KEYWORD_SET(verbose) then SETENV, 'IDLNETURL_VERBOSE='+old_verbosity
;
; ----------------- final message ----------
;
BANNER_FOR_TESTSUITE, 'TEST_IDLNETURL', cumul_errors
;
if (cumul_errors GT 0) AND ~KEYWORD_SET(no_exit) then EXIT, status=1
;
if KEYWORD_SET(test) then STOP
;
end
