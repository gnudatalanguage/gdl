include(CTest)
set(CTEST_USE_LAUNCHERS 1)

set(BASE_SOURCE ${CMAKE_SOURCE_DIR})
set(BASE_BINARY ${CMAKE_BINARY_DIR})

if (GDLDEV)
  file(GLOB TESTLIST "${BASE_SOURCE}/testsuite/test_*.pro")
else()
  file(READ "${BASE_SOURCE}/testsuite/LIST" TESTLIST)
endif()

add_library(test_ce SHARED EXCLUDE_FROM_ALL libtest_ce.cpp)
add_test(NAME test_build_libtest_ce COMMAND "${CMAKE_COMMAND}"
  --build "${CMAKE_BINARY_DIR}"
  --config "$<CONFIG>"
  --target test_ce
)
# Ninja does not lock its build tree, so test library builds share a lock.
set_tests_properties(test_build_libtest_ce PROPERTIES FIXTURES_SETUP call_external_library
  RESOURCE_LOCK gdl_build_tree)
file(COPY ${CMAKE_SOURCE_DIR}/testsuite/example.grib DESTINATION ${CMAKE_BINARY_DIR}/testsuite/)

set(GDL_BINARY "${GDL_BUILD_LAUNCHER}")
set(PATH_SEP ":")
if(WIN32 AND NOT CYGWIN)
  # The build-tree launcher is a POSIX shell script (MSYS/MinGW builds).
  find_program(GDL_TEST_SHELL NAMES sh bash)
  if(NOT GDL_TEST_SHELL)
    message(FATAL_ERROR "Build-tree tests require a POSIX shell (e.g. MSYS sh).")
  endif()
  set(GDL_BINARY "${GDL_TEST_SHELL}" "${GDL_BUILD_LAUNCHER}")
  set(PATH_SEP "\\;")
endif()

string(REGEX MATCHALL "test[_a-zA-Z0-9]+\\.pro" TESTS ${TESTLIST})
if(WIN32 OR NOT HAVE_EXT_STDIO_FILEBUF_H)
  # SPAWN, UNIT uses the POSIX pipe implementation and GNU stdio_filebuf.
  list(REMOVE_ITEM TESTS test_spawn_unit.pro)
endif()
foreach(TEST ${TESTS})
  string(REGEX REPLACE "\\.pro$" "" TESTNAME ${TEST})
  add_test(NAME ${TEST} COMMAND ${GDL_BINARY} -quiet -e "if execute('${TESTNAME}') ne 1 then exit, status=1")
  if(TESTNAME STREQUAL "test_call_external")
    set_tests_properties(${TEST} PROPERTIES
      FIXTURES_REQUIRED call_external_library
      WORKING_DIRECTORY "$<TARGET_FILE_DIR:test_ce>")
  endif()
endforeach(TEST TESTS)

set_tests_properties(${TESTS} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120) # autoconf's setting
if(TEST test_finite.pro)
  set_tests_properties(test_finite.pro PROPERTIES TIMEOUT 300)
endif()
set_tests_properties(${TESTS} PROPERTIES ENVIRONMENT "LC_COLLATE=C;GDL_PATH=${BASE_SOURCE}/testsuite/${PATH_SEP}${BASE_SOURCE}/src/pro/${PATH_SEP}${BASE_SOURCE}/src/pro/CMprocedures/${PATH_SEP}${BASE_SOURCE}/src/pro/dicom/${PATH_SEP}${BASE_SOURCE}/src/pro/utilities/;GDL_STARTUP=;IDL_STARTUP=")
if(TEST test_run_recompile.pro)
  set_property(TEST test_run_recompile.pro APPEND PROPERTY ENVIRONMENT
    "GDL_TEST_EXECUTABLE=$<TARGET_FILE:gdl>")
endif()
if(TEST test_cleanup_interactive.pro)
  set_property(TEST test_cleanup_interactive.pro APPEND PROPERTY ENVIRONMENT
    "GDL_TEST_EXECUTABLE=$<TARGET_FILE:gdl>")
endif()

add_test(NAME test_interpreter_compilation
  COMMAND "${CMAKE_COMMAND}"
    "-DGDL_BINARY=${GDL_BINARY}"
    "-DTEST_DIR=${BASE_BINARY}/testsuite/interpreter_compilation"
    -P "${BASE_SOURCE}/testsuite/test_interpreter_compilation.cmake")
set_tests_properties(test_interpreter_compilation PROPERTIES TIMEOUT 120
  ENVIRONMENT "GDL_PATH=${BASE_SOURCE}/src/pro/${PATH_SEP}${BASE_SOURCE}/src/pro/utilities/;GDL_STARTUP=;IDL_STARTUP=")

if(UNIX AND USE_EIGEN)
  add_library(test_eigen_maps MODULE EXCLUDE_FROM_ALL eigen_maps.cpp)
  target_compile_definitions(test_eigen_maps PRIVATE "$<TARGET_PROPERTY:gdl,COMPILE_DEFINITIONS>")
  target_include_directories(test_eigen_maps PRIVATE "$<TARGET_PROPERTY:gdl,INCLUDE_DIRECTORIES>")
  target_compile_options(test_eigen_maps PRIVATE "$<TARGET_PROPERTY:gdl,COMPILE_OPTIONS>")
  if(APPLE)
    target_link_options(test_eigen_maps PRIVATE "-undefined" "dynamic_lookup")
  endif()
  add_test(NAME test_build_eigen_maps COMMAND "${CMAKE_COMMAND}"
    --build "${CMAKE_BINARY_DIR}" --config "$<CONFIG>" --target test_eigen_maps)
  set_tests_properties(test_build_eigen_maps PROPERTIES FIXTURES_SETUP eigen_maps_library
    RESOURCE_LOCK gdl_build_tree)
  string(CONCAT check_eigen_maps
    "linkimage, 'CHECK_EIGEN_MAPS', '$<TARGET_FILE:test_eigen_maps>', 1, 'check_eigen_maps', /native"
    " & if call_function('CHECK_EIGEN_MAPS') eq 1 then print, 'Eigen maps passed'")
  add_test(NAME test_eigen_maps COMMAND ${GDL_BINARY} -quiet -e "${check_eigen_maps}")
  set_tests_properties(test_eigen_maps PROPERTIES FIXTURES_REQUIRED eigen_maps_library
    ENVIRONMENT "GDL_STARTUP=;IDL_STARTUP=" PASS_REGULAR_EXPRESSION "(^|[\r\n])Eigen maps passed[\r\n]")
endif()

find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME test_save_restore_offsets
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_save_restore_offsets.py" ${GDL_BINARY})
  set_tests_properties(test_save_restore_offsets PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120
    ENVIRONMENT "GDL_STARTUP=;IDL_STARTUP=")
endif()

# These isolated build-system tests need no optional GDL libraries. Their C
# executable fixture uses POSIX APIs, so register them on POSIX hosts only.
if(UNIX)
  find_program(GDL_TEST_NINJA NAMES ninja ninja-build)
  if(Python3_Interpreter_FOUND AND GDL_TEST_NINJA)
    add_test(NAME test_build_helpers
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/test_build_helpers.py")
    set_tests_properties(test_build_helpers PROPERTIES TIMEOUT 180 LABELS build
      ENVIRONMENT "CMAKE_COMMAND=${CMAKE_COMMAND};CTEST_COMMAND=${CMAKE_CTEST_COMMAND}")
  endif()
endif()

if(UNIX)
  set_property(TEST test_build_libtest_ce PROPERTY RESOURCE_LOCK gdl_build_tree)
  add_library(test_dlm_memory MODULE EXCLUDE_FROM_ALL dlm/memory_api.cpp)
  target_compile_definitions(test_dlm_memory PRIVATE "$<TARGET_PROPERTY:gdl,COMPILE_DEFINITIONS>")
  target_include_directories(test_dlm_memory PRIVATE "$<TARGET_PROPERTY:gdl,INCLUDE_DIRECTORIES>")
  target_compile_options(test_dlm_memory PRIVATE "$<TARGET_PROPERTY:gdl,COMPILE_OPTIONS>")
  if(APPLE)
    target_link_options(test_dlm_memory PRIVATE "-undefined" "dynamic_lookup")
  endif()
  string(CONCAT check_dlm_keywords
    "linkimage, 'CHECK_DLM_KEYWORDS', '$<TARGET_FILE:test_dlm_memory>', 1, 'check_dlm_keywords', dlm_info=['memory_api']"
    " & linkimage, 'CHECK_DLM_NAMED', '$<TARGET_FILE:test_dlm_memory>', 1, 'check_dlm_named', dlm_info=['memory_api'], max_args=1"
    " & s = {a: 1L}"
    " & if call_function('CHECK_DLM_KEYWORDS') eq 0 && call_function('CHECK_DLM_NAMED', s) then print, 'DLM keywords passed'")
  add_test(NAME test_dlm_keywords COMMAND ${GDL_BINARY} -quiet -e "${check_dlm_keywords}")
  set_tests_properties(test_dlm_keywords PROPERTIES FIXTURES_REQUIRED dlm_memory_library
    ENVIRONMENT "GDL_STARTUP=;IDL_STARTUP=" PASS_REGULAR_EXPRESSION "% No argument\\.[\r\n]+% Value 5 given\\.[\r\n]+(.*[\r\n])?DLM keywords passed[\r\n]")
  add_test(NAME test_build_dlm_memory COMMAND "${CMAKE_COMMAND}"
    --build "${CMAKE_BINARY_DIR}" --config "$<CONFIG>" --target test_dlm_memory)
  set_tests_properties(test_build_dlm_memory PROPERTIES FIXTURES_SETUP dlm_memory_library
    RESOURCE_LOCK gdl_build_tree)
  string(CONCAT check_dlm_undefined
    "linkimage, 'CHECK_DLM_UNDEFINED', '$<TARGET_FILE:test_dlm_memory>', 1, 'check_dlm_undefined', dlm_info=['memory_api'], /keywords"
    " & if call_function('CHECK_DLM_UNDEFINED', value=5) eq 5 && call_function('CHECK_DLM_UNDEFINED') eq -1"
    " && call_function('CHECK_DLM_UNDEFINED', value=undefined) eq -1 then print, 'DLM undefined keyword passed'")
  add_test(NAME test_dlm_undefined COMMAND ${GDL_BINARY} -quiet -e "${check_dlm_undefined}")
  set_tests_properties(test_dlm_undefined PROPERTIES FIXTURES_REQUIRED dlm_memory_library
    ENVIRONMENT "GDL_STARTUP=;IDL_STARTUP=" PASS_REGULAR_EXPRESSION "(^|[\r\n])DLM undefined keyword passed[\r\n]")
  string(CONCAT check_dlm_memory
    "linkimage, 'CHECK_DLM_MEMORY', '$<TARGET_FILE:test_dlm_memory>', 1, 'check_dlm_memory', dlm_info=['memory_api']"
    " & linkimage, 'CHECK_DLM_TAG_ERROR', '$<TARGET_FILE:test_dlm_memory>', 1, 'check_dlm_tag_error', dlm_info=['memory_api']"
    " & caught = execute('unused = call_function(\"CHECK_DLM_TAG_ERROR\")') eq 0"
    " & result = call_function('CHECK_DLM_MEMORY')"
    " & if caught then if n_elements(result) eq 81 then if total(result ne bindgen(81)) eq 0 then "
    "if call_external('$<TARGET_FILE:test_dlm_memory>', 'check_external_noargs') eq 1 then "
    "print, 'DLM memory passed'")
  add_test(NAME test_dlm_memory COMMAND ${GDL_BINARY} -quiet -e "${check_dlm_memory}")
  set_tests_properties(test_dlm_memory PROPERTIES FIXTURES_REQUIRED dlm_memory_library
    ENVIRONMENT "GDL_STARTUP=;IDL_STARTUP=" PASS_REGULAR_EXPRESSION "(^|[\r\n])DLM memory passed[\r\n]"
    FAIL_REGULAR_EXPRESSION "AddressSanitizer|LeakSanitizer|runtime error:")
  string(CONCAT check_dlm_varcopy
    "linkimage, 'CHECK_DLM_VARCOPY', '$<TARGET_FILE:test_dlm_memory>', 1, 'check_dlm_varcopy', dlm_info=['memory_api'], min_args=6, max_args=6"
    " & a = [1, 2, 3] & b = [4., 5.] & c = 6d & d = 'text' & z = !null"
    " & s = replicate({x: {values: ['one', 'two']}, y: 2d}, 1, 2)"
    " & ok = call_function('CHECK_DLM_VARCOPY', a, b, c, d, s, z)"
    " & if ok && array_equal(a, [1, 2, 3], /no_typeconv) && array_equal(b, [99, 2, 3], /no_typeconv)"
    " && array_equal(a, c, /no_typeconv) && array_equal(a, d, /no_typeconv)"
    " && array_equal(a, s, /no_typeconv) && array_equal(size(z, /dimensions), [1, 2])"
    " && array_equal(z[0].x.values, ['one', 'Xwo']) && z[1].x.values[1] eq 'two' && z[1].y eq 2d then print, 'DLM copy passed'")
  add_test(NAME test_dlm_varcopy COMMAND ${GDL_BINARY} -quiet -e "${check_dlm_varcopy}")
  set_tests_properties(test_dlm_varcopy PROPERTIES FIXTURES_REQUIRED dlm_memory_library
    ENVIRONMENT "GDL_STARTUP=;IDL_STARTUP=" PASS_REGULAR_EXPRESSION "(^|[\r\n])DLM copy passed[\r\n]"
    FAIL_REGULAR_EXPRESSION "AddressSanitizer|LeakSanitizer|runtime error:")
  string(CONCAT check_dlm_realloc
    "linkimage, 'CHECK_MEM_REALLOC', '$<TARGET_FILE:test_dlm_memory>', 1, 'check_mem_realloc', dlm_info=['memory_api']"
    " & if call_function('CHECK_MEM_REALLOC') eq 1 then print, 'DLM realloc passed'")
  add_test(NAME test_dlm_realloc COMMAND ${GDL_BINARY} -quiet -e "${check_dlm_realloc}")
  set_tests_properties(test_dlm_realloc PROPERTIES FIXTURES_REQUIRED dlm_memory_library
    ENVIRONMENT "GDL_STARTUP=;IDL_STARTUP=" PASS_REGULAR_EXPRESSION "(^|[\r\n])DLM realloc passed[\r\n]"
    FAIL_REGULAR_EXPRESSION "AddressSanitizer|LeakSanitizer|runtime error:")
endif()

## set(ARM_XFAIL_TESTS
## #    test_byte_conversion.pro
## #    test_formats.pro
## )
## foreach(test ${ARM_XFAIL_TESTS})
##   set_tests_properties(${test} PROPERTIES WILL_FAIL $<STREQUAL:${CMAKE_SYSTEM_PROCESSOR},aarch64>)
## endforeach()
## 
