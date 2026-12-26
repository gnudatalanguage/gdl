# EXECUTE compiles each literal range. Its STRING conversion should warn only
# when the range runs, including when the subsequent zero-stride check fails.
string(CONCAT probe
  "ok = execute(\"if 0 then a=['dead operand':1:0]\", 1)"
  " & bad = execute(\"a=['live operand':1:0]\", 1)"
  " & if ~ok || bad then exit, status=1")
execute_process(COMMAND ${GDL} -quiet -e "${probe}"
  RESULT_VARIABLE status ERROR_VARIABLE diagnostics)
string(REGEX MATCHALL "Unable to convert given STRING: 'live operand'" warnings "${diagnostics}")
list(LENGTH warnings count)
if(NOT status STREQUAL "0" OR diagnostics MATCHES "Unable to convert given STRING: 'dead operand'" OR NOT count EQUAL 1)
  message(FATAL_ERROR "Unexpected diagnostics for literal ranges (exit ${status}):\n${diagnostics}")
endif()
