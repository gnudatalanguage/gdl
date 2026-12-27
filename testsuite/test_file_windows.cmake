# Copyright (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
# GNU GPL version 2 or later
#
# Create the names through CMake, independently of GDL's ANSI conversion.
# On code page 1252 the first name would be converted to name1A.txt.
cmake_minimum_required(VERSION 3.13.3)
string(RANDOM LENGTH 16 suffix)
set(work "${CMAKE_CURRENT_BINARY_DIR}/gdl_names_${suffix}")
if(EXISTS "${work}")
  message(FATAL_ERROR "Test directory already exists: ${work}")
endif()
file(MAKE_DIRECTORY "${work}/copies")
file(WRITE "${work}/name1Ā.txt" "first")
file(WRITE "${work}/name2.txt" "second")
file(WRITE "${work}/source" "new")

file(WRITE "${work}/check_names.pro" [=[
names = FILE_SEARCH('name*.txt', COUNT=n)
if n eq 2 then begin
   ; For instance, the active code page can be UTF-8.
   if total(FILE_TEST(names, /NOEXPAND_PATH)) ne 2 then exit, status=1
   print, 'BOTH_NAMES'
   exit
endif
if n ne 1 then exit, status=1
if names[0] ne 'name2.txt' then exit, status=1
if execute("a=FILE_SEARCH('name*.txt', /ISSUE_ACCESS_ERROR)") then exit, status=1
if execute("FILE_COPY, 'name*.txt', 'copies'") then exit, status=1
if execute("FILE_COPY, 'source', 'name*.txt', /OVERWRITE") then exit, status=1
if execute("FILE_COPY, 'source', 'name2*.txt', /OVERWRITE") then exit, status=1
if execute("FILE_MOVE, 'source', 'name*.txt', /OVERWRITE") then exit, status=1
if execute("SAVE, FILENAME='name*.txt'") then exit, status=1
OPENW, 1, 'name*.txt', ERROR=err
if err eq 0 then exit, status=1
OPENU, 1, 'name*.txt', ERROR=err
if err eq 0 then exit, status=1
OPENR, 1, 'name*.txt', /DELETE, ERROR=err
if err eq 0 then exit, status=1
if execute("FILE_DELETE, 'name*.txt'") then exit, status=1
; NetCDF takes the brackets literally, even in this directory.
if NCDF_EXISTS() then begin
   id=NCDF_CREATE('name[2].txt', /CLOBBER)
   NCDF_CLOSE, id
   id=NCDF_OPEN('name[2].txt')
   NCDF_CLOSE, id
   print, 'LITERAL_NCDF'
endif
print, 'REFUSED_WRITES'
exit
end
]=])
file(WRITE "${work}/commands.txt" ".run check_names\nexit, status=1\n")
execute_process(COMMAND ${GDL_BINARY} -quiet
  WORKING_DIRECTORY "${work}" INPUT_FILE "${work}/commands.txt"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)

if(NOT "${result}" STREQUAL "0" OR NOT output MATCHES "REFUSED_WRITES|BOTH_NAMES")
  message(FATAL_ERROR "Windows file name test failed in ${work}:\n${output}\n${error}")
endif()
file(READ "${work}/name1Ā.txt" first_content)
file(READ "${work}/name2.txt" second_content)
file(READ "${work}/source" source_content)
file(GLOB copied "${work}/copies/*")
if(NOT first_content STREQUAL "first" OR NOT second_content STREQUAL "second" OR
   NOT source_content STREQUAL "new" OR copied OR EXISTS "${work}/name1A.txt")
  message(FATAL_ERROR "The test files in ${work} changed")
endif()
if(output MATCHES "LITERAL_NCDF" AND NOT EXISTS "${work}/name[2].txt")
  message(FATAL_ERROR "Missing literal NetCDF file in ${work}")
endif()
file(REMOVE_RECURSE "${work}")
if(output MATCHES "BOTH_NAMES")
  message(STATUS "Both names are representable in this code page")
endif()
