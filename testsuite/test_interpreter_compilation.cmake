# Interpreter compilation regressions: autoload, RESOLVE_ROUTINE, COMMON,
# suspended execution, and compiler ownership.
#
# Exercise .RUN through stdin: -e/EXECUTE alone does not own a running $MAIN$
# tree and therefore does not reproduce the use-after-free during autoload.
file(MAKE_DIRECTORY "${TEST_DIR}")

file(WRITE "${TEST_DIR}/autoload_ok_pro.pro" [=[
pro autoload_ok_pro, value
  value = 17
end
]=])
file(WRITE "${TEST_DIR}/autoload_ok_fun.pro" [=[
function autoload_ok_fun
  return, 23
end
]=])
file(WRITE "${TEST_DIR}/autoload_class__define.pro" [=[
pro autoload_class__define
  dummy = {autoload_class, value:0}
end
]=])
file(WRITE "${TEST_DIR}/autoload_class__set.pro" [=[
pro autoload_class::set, value
  self.value = value
end
]=])
file(WRITE "${TEST_DIR}/autoload_class__get.pro" [=[
function autoload_class::get
  return, self.value
end
]=])
file(WRITE "${TEST_DIR}/autoload_recovery.pro" [=[
pro autoload_recovery
autoload_ok_pro, value
if value ne 17 then exit, status=1
if autoload_ok_fun() ne 23 then exit, status=1
obj = obj_new('autoload_class')
obj->set, 42
if obj->get() ne 42 then exit, status=1
obj_destroy, obj
print, 'AUTOLOAD_RECOVERY_OK'
end
]=])

function(check_autoload name expected_error)
  set(command ".run ${name}")
  if(ARGC GREATER 2)
    set(command "${ARGV2}")
  endif()
  if(ARGC GREATER 3)
    string(APPEND command "\n${ARGV3}")
  endif()
  file(WRITE "${TEST_DIR}/commands.txt"
    "${command}\nif execute('autoload_recovery') ne 1 then exit, status=1\nexit\n")
  execute_process(COMMAND ${GDL_BINARY} -quiet
    WORKING_DIRECTORY "${TEST_DIR}"
    INPUT_FILE "${TEST_DIR}/commands.txt"
    OUTPUT_VARIABLE output ERROR_VARIABLE error
    RESULT_VARIABLE result TIMEOUT 20)
  if(NOT "${result}" STREQUAL "0" OR
      NOT "${error}" MATCHES "${expected_error}" OR
      NOT "${output}" MATCHES "AUTOLOAD_RECOVERY_OK" OR
      "${output}" MATCHES "UNEXPECTED_SUCCESS")
    message(FATAL_ERROR "${name} failed (${result}):\n${output}\n${error}")
  endif()
endfunction()

# The filename matches the call, but the file contains a main program instead
# of a procedure/function declaration. Autoload must leave the running tree
# intact, report the missing routine, and allow further commands afterwards.
file(WRITE "${TEST_DIR}/autoload_main_pro.pro" [=[
autoload_main_pro
a = float([1, 2])
print, 'UNEXPECTED_SUCCESS'
end
]=])
check_autoload(autoload_main_pro "undefined procedure: AUTOLOAD_MAIN_PRO")
check_autoload(autoload_main_pro "undefined procedure: AUTOLOAD_MAIN_PRO" "autoload_main_pro")

file(WRITE "${TEST_DIR}/autoload_main_fun.pro" [=[
a = autoload_main_fun()
print, 'UNEXPECTED_SUCCESS'
end
]=])
check_autoload(autoload_main_fun "undefined function: AUTOLOAD_MAIN_FUN")

# A top-level COMMON declaration must not replace the running main tree.
file(WRITE "${TEST_DIR}/autoload_main_common.pro" [=[
common autoload_main_block, value
autoload_main_common
print, 'UNEXPECTED_SUCCESS'
end
]=])
check_autoload(autoload_main_common "undefined procedure: AUTOLOAD_MAIN_COMMON")

# Successful compilation is insufficient if the requested routine type is
# absent. In particular, a function must not satisfy a procedure lookup.
file(WRITE "${TEST_DIR}/autoload_wrong_pro.pro" [=[
function autoload_wrong_pro
  return, 1
end
]=])
file(WRITE "${TEST_DIR}/autoload_wrong_kind.pro" [=[
autoload_wrong_pro
print, 'UNEXPECTED_SUCCESS'
end
]=])
check_autoload(autoload_wrong_kind "undefined procedure: AUTOLOAD_WRONG_PRO")

file(WRITE "${TEST_DIR}/autoload_wrong_fun.pro" [=[
pro autoload_wrong_fun
end
]=])
file(WRITE "${TEST_DIR}/autoload_wrong_kind.pro" [=[
a = autoload_wrong_fun()
print, 'UNEXPECTED_SUCCESS'
end
]=])
check_autoload(autoload_wrong_kind "undefined function: AUTOLOAD_WRONG_FUN")

# Failed lookup should still compile the other routines in a misnamed file,
# including when those routines are followed by a main program.
file(WRITE "${TEST_DIR}/autoload_misnamed.pro" [=[
pro autoload_misnamed_helper
end
]=])
set(helper_check "if total(routine_info() eq 'AUTOLOAD_MISNAMED_HELPER') ne 1 then exit, status=1")
check_autoload(autoload_misnamed "undefined procedure: AUTOLOAD_MISNAMED"
  "autoload_misnamed" "${helper_check}")
file(APPEND "${TEST_DIR}/autoload_misnamed.pro" "print, 'UNEXPECTED_SUCCESS'\nend\n")
check_autoload(autoload_misnamed "undefined procedure: AUTOLOAD_MISNAMED"
  "autoload_misnamed" "${helper_check}")

function(check_session name commands expected_output expected_error)
  file(WRITE "${TEST_DIR}/${name}.commands" "${commands}\nexit\n")
  execute_process(COMMAND ${GDL_BINARY} -quiet
    WORKING_DIRECTORY "${TEST_DIR}"
    INPUT_FILE "${TEST_DIR}/${name}.commands"
    OUTPUT_VARIABLE output ERROR_VARIABLE error
    RESULT_VARIABLE result TIMEOUT 20)
  if(NOT "${result}" STREQUAL "0" OR
      NOT "${output}" MATCHES "${expected_output}" OR
      "${output}" MATCHES "UNEXPECTED_SUCCESS")
    message(FATAL_ERROR "${name} failed (${result}):\n${output}\n${error}")
  endif()
  if(ARGC GREATER 4 AND "${error}" MATCHES "${ARGV4}")
    message(FATAL_ERROR "${name} unexpectedly printed ${ARGV4}:\n${error}")
  endif()
  if(expected_error STREQUAL "")
    if("${error}" MATCHES "Execution halted|Syntax error|Cannot compile")
      message(FATAL_ERROR "${name} had unexpected errors:\n${error}")
    endif()
  elseif(NOT "${error}" MATCHES "${expected_error}")
    message(FATAL_ERROR "${name} missed expected error:\n${error}")
  endif()
endfunction()

# Issue 2292: a function lookup can leave a variable slot named DIST. A later
# procedure call must report the lookup failure both at the prompt and in EXECUTE.
check_session(dist_prompt
  "a = dist(5)\ndist, 5\nif n_elements(dist(5)) ne 25 then exit, status=1\nprint, 'DIST_OK'"
  "DIST_OK" "Attempt to call undefined procedure: DIST")
check_session(dist_execute
  "a = dist(5)\nprint, execute('dist, 5')\nprint, 'DIST_OK'"
  "0[\r\n]+DIST_OK" "Attempt to call undefined procedure: DIST")
check_session(implied_print
  "left = 'LEFT'\nright = 'RIGHT'\nleft, right" "LEFT[\r\n]+RIGHT" "")

# RESOLVE_ROUTINE must respect both the requested type and the compilation
# boundary. /EITHER overrides /IS_FUNCTION and stops at either definition.
foreach(kind pro fun)
  set(target "rr_${kind}")
  if(kind STREQUAL "pro")
    set(definition "pro ${target}\nend\n")
    set(type_keywords "")
    set(info_keywords "")
  else()
    set(definition "function ${target}\nreturn, 42\nend\n")
    set(type_keywords ", /is_function")
    set(info_keywords "/functions")
  endif()
  file(WRITE "${TEST_DIR}/${target}.pro"
    "${definition}pro ${target}_tail\nend\n")
  string(TOUPPER "${target}" upper_target)
  foreach(mode typed either either_function)
    set(keywords "${type_keywords}")
    if(mode STREQUAL "either")
      set(keywords ", /either")
    elseif(mode STREQUAL "either_function")
      set(keywords ", /either, /is_function")
    endif()
    foreach(full 0 1)
      set(full_keyword "")
      if(full)
        set(full_keyword ", /compile_full_file")
      endif()
      file(WRITE "${TEST_DIR}/rr_driver.pro"
        "resolve_routine, '${target}'${keywords}${full_keyword}\n"
        "if total(routine_info(${info_keywords}) eq '${upper_target}') ne 1 then exit, status=1\n"
        "if total(routine_info() eq '${upper_target}_TAIL') ne ${full} then exit, status=1\n"
        "print, 'RESOLVE_ROUTINE_OK'\nend\n")
      check_session("${target}_${mode}_${full}" ".run rr_driver" "RESOLVE_ROUTINE_OK" "")
    endforeach()
  endforeach()
endforeach()

# Main-only files must not replace the active main tree, whether reached
# through a failed routine lookup or through whole-file compilation.
file(WRITE "${TEST_DIR}/rr_target.pro" "a = float([1, 2])\nend\n")
file(WRITE "${TEST_DIR}/rr_recovery_main.pro" "print, 'MAIN_RECOVERY_OK'\nend\n")
foreach(full 0 1)
  set(full_keyword "")
  set(expected_error "Attempt to call undefined")
  if(full)
    set(full_keyword ", /compile_full_file")
    set(expected_error "Cannot compile \\$MAIN\\$ while it is active")
  endif()
  file(WRITE "${TEST_DIR}/rr_driver.pro"
    "resolve_routine, 'rr_target'${full_keyword}\n"
    "print, 'UNEXPECTED_SUCCESS'\nend\n")
  # Return to the top level after the error before starting another program.
  check_session("rr_main_${full}"
    ".run rr_driver\nretall\n.run rr_recovery_main\n.run rr_recovery_main"
    "MAIN_RECOVERY_OK" "${expected_error}")
endforeach()

# A rejected compilation is catchable, and the original catch/continuation
# nodes remain alive. Successful completion must also release the guard.
file(WRITE "${TEST_DIR}/rr_catch.pro" [=[
catch, error
if error ne 0 then begin
  catch, /cancel
  print, 'MAIN_CATCH_OK'
endif else begin
  resolve_routine, 'rr_target', /compile_full_file
  exit, status=1
endelse
end
]=])
check_session(rr_catch ".run rr_catch\n.run rr_recovery_main"
  "MAIN_CATCH_OK[\r\n]+MAIN_RECOVERY_OK" "Cannot compile \\$MAIN\\$ while it is active")

# Whole-file compilation with no active main program remains supported.
check_session(rr_inactive ".compile rr_target\n.run rr_recovery_main"
  "MAIN_RECOVERY_OK" "")

# Keep the previously accepted filename/path arguments. Paths retain their
# case while routine lookup uses the uppercase basename without the suffix.
file(MAKE_DIRECTORY "${TEST_DIR}/MixedCase")
foreach(kind pro fun)
  set(target "rr_${kind}")
  set(type_keywords "")
  set(info_keywords "")
  if(kind STREQUAL "fun")
    set(type_keywords ", /is_function")
    set(info_keywords "/functions")
  endif()
  file(COPY "${TEST_DIR}/${target}.pro" DESTINATION "${TEST_DIR}/MixedCase")
  string(TOUPPER "${target}" upper_target)
  foreach(argument "${target}.pro" "./${target}.pro"
      "${TEST_DIR}/${target}" "${TEST_DIR}/MixedCase/${target}.pro"
      "MixedCase/${target}" "${upper_target}")
    file(WRITE "${TEST_DIR}/rr_filename_driver.pro"
      "resolve_routine, '${argument}'${type_keywords}\n"
      "if total(routine_info(${info_keywords}) eq '${upper_target}') ne 1 then exit, status=1\n"
      "print, 'FILENAME_OK'\nend\n")
    check_session(rr_filename ".run rr_filename_driver" "FILENAME_OK" "")
  endforeach()
endforeach()

# /NO_RECOMPILE must use the normalized routine name too. Recompiling the
# currently executing routine would abort before reaching the success marker.
file(WRITE "${TEST_DIR}/rr_no_recompile.pro" [=[
pro rr_no_recompile
  resolve_routine, './rr_no_recompile.pro', /no_recompile
  print, 'NO_RECOMPILE_OK'
end
]=])
check_session(rr_no_recompile "rr_no_recompile" "NO_RECOMPILE_OK" "")

# A method filename uses __ where its registry entry uses ::. Double
# underscores can also be part of a class, method, or ordinary routine name.
file(WRITE "${TEST_DIR}/rr_method__class__define.pro" [=[
pro rr_method__class__define
  dummy = {rr_method__class, value: 0L}
end
]=])
file(WRITE "${TEST_DIR}/rr_method__class__set.pro" [=[
pro rr_method__class::set, value
  resolve_routine, './rr_method__class__set.pro', /no_recompile
  self.value = value
end
]=])
file(WRITE "${TEST_DIR}/rr_method__class__get__value.pro" [=[
function rr_method__class::get__value
  return, self.value
end
]=])
file(WRITE "${TEST_DIR}/rr_methods.pro" [=[
resolve_routine, 'rr_method__class__define'
resolve_routine, 'rr_method__class__set', /either
resolve_routine, './rr_method__class__get__value.pro', /is_function, /compile_full_file
obj = obj_new('rr_method__class')
obj->set, 42
if obj->get__value() ne 42 then exit, status=1
obj_destroy, obj
print, 'METHODS_OK'
end
]=])
check_session(rr_methods ".run rr_methods" "METHODS_OK" "")
check_session(rr_method_wrong_kind
  "if execute(\"resolve_routine, 'rr_method__class__set', /is_function\") ne 0 then exit, status=1\nprint, 'WRONG_KIND_OK'"
  "WRONG_KIND_OK" "Attempt to call undefined")

# Explicit .sav arguments and extensionless save-file fallback share the
# same basename normalization as .pro arguments.
file(WRITE "${TEST_DIR}/rr_save_definition.pro" [=[
function rr_saved
  return, 17
end
]=])
check_session(rr_save_create
  ".compile rr_save_definition\nsave, 'rr_saved', /routines, filename='rr_saved.sav'\nprint, 'SAVE_CREATED'"
  "SAVE_CREATED" "")
foreach(argument "rr_saved.sav" "${TEST_DIR}/rr_saved.sav" "${TEST_DIR}/rr_saved")
  file(WRITE "${TEST_DIR}/rr_save_driver.pro"
    "resolve_routine, '${argument}', /is_function\n"
    "if total(routine_info(/functions) eq 'RR_SAVED') ne 1 then exit, status=1\n"
    "if rr_saved() ne 17 then exit, status=1\n"
    "print, 'SAVE_RESOLVED'\nend\n")
  check_session(rr_save_resolve ".run rr_save_driver" "SAVE_RESOLVED" "")
endforeach()

# TIC must load both forms of TOC before timing begins.
file(WRITE "${TEST_DIR}/rr_tic.pro" [=[
tic
if total(routine_info() eq 'TOC') ne 1 then exit, status=1
if total(routine_info(/functions) eq 'TOC') ne 1 then exit, status=1
toc
print, 'TIC_COMPILE_OK'
end
]=])
check_session(rr_tic ".run rr_tic" "TIC_COMPILE_OK" "")

# COMMON between routines adds declarations to $MAIN$ without replacing its
# executable tree. It also remains valid when the file ends with COMMON.
file(WRITE "${TEST_DIR}/rr_common.pro" [=[
pro rr_common_helper
end
common rr_common_block, value
pro rr_common, result
  common rr_common_block, value
  value = 42
  result = value
end
common rr_common_block, value
]=])
file(WRITE "${TEST_DIR}/rr_common_driver.pro" [=[
rr_common, result
if result ne 42 then exit, status=1
print, 'COMMON_CONTINUED'
end
]=])
check_session(rr_common_prompt "rr_common\nprint, 'COMMON_LOADED'" "COMMON_LOADED" "")
check_session(rr_common_main ".run rr_common_driver" "COMMON_CONTINUED" "")
file(WRITE "${TEST_DIR}/rr_common_compile_driver.pro" [=[
resolve_routine, 'rr_common', /compile_full_file
rr_common, result
if result ne 42 then exit, status=1
print, 'COMMON_FULL_FILE_OK'
end
]=])
check_session(rr_common_full_file ".run rr_common_compile_driver" "COMMON_FULL_FILE_OK" "")

# Main is genuinely suspended inside a procedure when RESOLVE_ROUTINE fails.
# RETALL unwinds both frames and must release the main-program guard.
file(WRITE "${TEST_DIR}/rr_nested.pro" [=[
pro rr_nested_error
  resolve_routine, 'rr_target', /compile_full_file
  print, 'UNEXPECTED_SUCCESS'
end
rr_nested_error
print, 'UNEXPECTED_SUCCESS'
end
]=])
check_session(rr_nested ".run rr_nested\nretall\n.run rr_recovery_main"
  "MAIN_RECOVERY_OK" "Use RETALL first")

# A routine lookup cannot replace a suspended main or its procedures.
# Explicit .COMPILE and .RUN commands unwind the old main before continuing.
file(WRITE "${TEST_DIR}/rr_suspended.pro" [=[
pro rr_suspended_pro
  stop
  print, 'PRO_CONTINUED'
end
rr_suspended_pro
print, 'MAIN_CONTINUED'
end
]=])
check_session(rr_suspended_lookup
  ".run rr_suspended\nresolve_routine, 'rr_suspended', /compile_full_file\n.continue"
  "PRO_CONTINUED[\r\n]+MAIN_CONTINUED" "Use RETALL first")
foreach(target rr_target rr_suspended)
  check_session(rr_suspended_compile
    ".run rr_suspended\n.compile ${target}\nif scope_level() ne 1 then exit, status=1\nprint, 'COMPILE_OK'"
    "COMPILE_OK" "Stop encountered")
endforeach()
check_session(rr_suspended_run
  ".run rr_suspended\n.run rr_recovery_main\nif scope_level() ne 1 then exit, status=1\nprint, 'RUN_OK'"
  "MAIN_RECOVERY_OK[\r\n]+RUN_OK" "Stop encountered")
check_session(rr_suspended_retall ".run rr_suspended\nretall\n.run rr_recovery_main"
  "MAIN_RECOVERY_OK" "Stop encountered")

# Only a direct prompt error should be reduced to a warning. EXECUTE and
# routines called from the stopped prompt still handle their own errors.
file(WRITE "${TEST_DIR}/prompt_catch.pro" [=[
pro prompt_fail
  message, 'expected failure'
  print, 'UNEXPECTED_SUCCESS'
end
pro prompt_catch
  catch, error
  if error ne 0 then begin
    catch, /cancel
    print, 'PROMPT_CAUGHT'
    return
  endif
  prompt_fail
end
]=])
check_session(suspended_execute [=[
.run rr_suspended
print, execute('missing_in_execute, 1')
if strpos(!error_state.msg, 'MISSING_IN_EXECUTE') lt 0 then exit, status=1
prompt_catch
if execute('prompt_fail') ne 0 then exit, status=2
if execute('value = 42') ne 1 then exit, status=3
missing_at_prompt, 1
if strpos(!error_state.msg, 'MISSING_AT_PROMPT') lt 0 then exit, status=4
if strpos(!err_string, 'MISSING_AT_PROMPT') lt 0 then exit, status=5
message, 'retained text', /noprint
if strpos(!error_state.msg, 'retained text') lt 0 then exit, status=6
if !error_state.name ne 'IDL_M_USER_ERR' then exit, status=7
.continue
]=] "0[\r\n]+PROMPT_CAUGHT[\r\n]+PRO_CONTINUED[\r\n]+MAIN_CONTINUED" "undefined procedure: MISSING_AT_PROMPT")

# ON_IOERROR in a called routine must also work from the stopped prompt (#2017).
file(WRITE "${TEST_DIR}/prompt_ioerror.pro" [=[
pro prompt_ioerror
  on_ioerror, bad
  value = double('abc')
  print, 'UNEXPECTED_SUCCESS'
  return
bad:
  print, 'PROMPT_IOERROR'
end
]=])
check_session(suspended_ioerror ".run rr_suspended\nprompt_ioerror\n.continue"
  "PROMPT_IOERROR[\r\n]+PRO_CONTINUED[\r\n]+MAIN_CONTINUED" "Stop encountered")

# An error returned to the stopped routine by ON_ERROR is reported once.
file(WRITE "${TEST_DIR}/prompt_on_error.pro" [=[
pro prompt_on_error
  on_error, 2
  message, 'expected failure'
end
]=])
check_session(suspended_on_error ".run rr_suspended\nprompt_on_error\nretall" ""
  "PROMPT_ON_ERROR: expected failure[\r\n]+% Error occurred at:[^$]*[$]MAIN[$][^%]*$")

# Lines typed after .RUN are part of the prompt command. Their errors must not
# enter the handlers of the stopped routine or stop in it a second time.
file(WRITE "${TEST_DIR}/prompt_handler.pro" [=[
pro prompt_handler
  catch, error
  if error ne 0 then begin
    print, 'UNEXPECTED_SUCCESS'
    return
  endif
  stop
  print, 'PRO_CONTINUED'
end
]=])
foreach(start ".run rr_suspended" "prompt_handler")
  check_session(suspended_run_block
    "${start}\n.run\nprint, 'IN_BLOCK'\nmissing_in_block, 1\nprint, 'UNEXPECTED_SUCCESS'\nend\n.continue"
    "IN_BLOCK[\r\n]+PRO_CONTINUED" "undefined procedure: MISSING_IN_BLOCK")
endforeach()

# Implied PRINT, @file and restoring a .sav file run statements in the stopped
# main program. Their errors must not enter its CATCH handler either.
file(WRITE "${TEST_DIR}/prompt_main.pro" [=[
item = 1
catch, error
if error ne 0 then begin
  catch, /cancel
  print, 'UNEXPECTED_SUCCESS'
endif
stop
print, 'MAIN_CONTINUED'
end
]=])
file(WRITE "${TEST_DIR}/prompt_batch.pro"
  "missing_in_batch, 1\nmissing_in_batch, 2\nprint, 'BATCH_CONTINUED'\n")
file(WRITE "${TEST_DIR}/prompt_saved.sav" "not a save file\n")
check_session(suspended_implied_print ".run prompt_main\nitem, missing_item\n.continue"
  "MAIN_CONTINUED" "undefined: MISSING_ITEM")
check_session(suspended_batch ".run prompt_main\n@prompt_batch\n.continue"
  "BATCH_CONTINUED[\r\n]+MAIN_CONTINUED" "undefined procedure: MISSING_IN_BATCH")
foreach(command "resolve_routine, 'prompt_saved'" "prompt_saved")
  check_session(suspended_restore ".run prompt_main\n${command}\n.continue"
    "MAIN_CONTINUED" "Not a valid save file")
endforeach()

# An exception rethrown to EXECUTE by ON_ERROR still honors /NOPRINT.
foreach(mode 1 2)
  check_session(suspended_quiet_${mode}
    ".run rr_suspended\non_error, ${mode}\nprint, execute(\"message, 'HIDDEN_PAYLOAD', /noprint\")\nif strpos(!error_state.msg, 'HIDDEN_PAYLOAD') lt 0 then exit, status=1\nif !err_string ne !error_state.msg then exit, status=2\n.continue"
    "0[\r\n]+PRO_CONTINUED[\r\n]+MAIN_CONTINUED" "Stop encountered" "HIDDEN_PAYLOAD")
endforeach()

# The suspended CATCH cannot handle a prompt command, so it must not
# take precedence over ON_ERROR in a procedure called at the prompt.
file(WRITE "${TEST_DIR}/prompt_local.pro" [=[
pro prompt_local
  on_error, 3
  message, 'local failure'
  print, 'LOCAL_CONTINUED'
end
]=])
check_session(suspended_parent_catch
  "prompt_handler\nprompt_local\n.skip\n.continue\n.continue"
  "LOCAL_CONTINUED[\r\n]+PRO_CONTINUED" "Execution halted at: PROMPT_LOCAL")

# The stopped caller's ON_ERROR must not unwind a new prompt call either.
file(WRITE "${TEST_DIR}/prompt_parent.pro" [=[
pro prompt_child
  message, 'child failure'
  print, 'CHILD_CONTINUED'
end
pro prompt_parent
  on_error, 2
  stop
  print, 'PARENT_CONTINUED'
end
]=])
check_session(suspended_parent_on_error
  "prompt_parent\nprompt_child\n.skip\n.continue\n.continue"
  "CHILD_CONTINUED[\r\n]+PARENT_CONTINUED" "Execution halted at: PROMPT_CHILD")

# A STOP inside EXECUTE must allow debugging a new call, then restore
# the outer EXECUTE so it returns zero for its own error after resuming.
file(WRITE "${TEST_DIR}/prompt_outer.pro" [=[
pro prompt_outer
  stop
  print, 'OUTER_CONTINUED'
  message, 'outer failure'
end
]=])
check_session(suspended_outer_execute
  "print, execute('prompt_outer')\nprompt_local\n.skip\n.continue\n.continue"
  "LOCAL_CONTINUED[\r\n]+OUTER_CONTINUED[\r\n]+[ ]*0" "Execution halted at: PROMPT_LOCAL")

# RETURN typed at a STOP in the EXECUTE string must keep the local variable.
file(WRITE "${TEST_DIR}/prompt_return.pro" [=[
function prompt_return
  item = 5
  status = execute('stop')
  return, item
end
]=])
check_session(suspended_execute_return
  "print, 'RETURNED', prompt_return()\nreturn, item"
  "RETURNED +5" "Stop encountered: PROMPT_RETURN")

# A later compilation error cancels the main queued by an earlier file.
# If an active routine was already replaced, the command must still unwind it.
# The error report reads the suspended frames, so the replaced routine must
# stay alive until RETALL, whether the error is in a later file or the same one.
file(WRITE "${TEST_DIR}/rr_queued.pro" "print, 'UNEXPECTED_SUCCESS'\nend\n")
file(WRITE "${TEST_DIR}/rr_invalid.pro" "pro rr_invalid, value, value\nend\n")
file(WRITE "${TEST_DIR}/rr_replacement.pro" "pro rr_suspended_pro\nend\n")
file(WRITE "${TEST_DIR}/rr_replacement_invalid.pro"
  "pro rr_suspended_pro\nend\npro rr_invalid, value, value\nend\n")
check_session(rr_run_failed
  ".run rr_queued, rr_invalid\nprint, 'PROMPT_OK'"
  "PROMPT_OK" "VALUE is already defined")
foreach(files "rr_replacement, rr_invalid" "rr_replacement_invalid")
  check_session(rr_compile_failed_after_replacement
    ".run rr_suspended\n.compile ${files}\nif scope_level() ne 1 then exit, status=1\nprint, 'UNWOUND'"
    "UNWOUND" "VALUE is already defined")
endforeach()

# CLEANUP can fail while RETALL pops the suspended frames. Its traceback reads
# the outer frame of the replaced routine, which must still be alive.
file(WRITE "${TEST_DIR}/rr_unwind_obj__define.pro" [=[
pro rr_unwind_obj::cleanup
  message, 'CLEANUP_FAILED'
end
pro rr_unwind_obj__define
  void = {rr_unwind_obj, inherits IDL_Object, dummy: 0}
end
]=])
file(WRITE "${TEST_DIR}/rr_unwind.pro" [=[
pro rr_unwind, depth
  o = obj_new('rr_unwind_obj')
  if depth gt 0 then rr_unwind, depth - 1 else stop
end
rr_unwind, 1
end
]=])
file(WRITE "${TEST_DIR}/rr_unwind_replacement.pro" "pro rr_unwind\nend\n")
check_session(rr_cleanup_during_unwind
  ".run rr_unwind\n.compile rr_unwind_replacement\nprint, 'UNWIND_REPORTED'"
  "UNWIND_REPORTED" "CLEANUP_FAILED")

# Both procedure and function operator aliases must follow the registered
# method when its definition is replaced.
file(WRITE "${TEST_DIR}/ownership_object__define.pro" [=[
pro ownership_object__define
  dummy = {ownership_object, inherits GDL_OBJECT, value:0L}
end
]=])
foreach(version 1 2)
  file(WRITE "${TEST_DIR}/ownership_operators_${version}.pro"
    "pro ownership_object::_overloadBracketsLeftSide, objref, rvalue, isrange, sub1\n"
    "self.value = rvalue + ${version}\nend\n"
    "function ownership_object::_overloadBracketsRightSide, isrange, sub1\n"
    "return, self.value + ${version}\nend\n")
endforeach()
check_session(ownership_operators [=[
obj = obj_new('ownership_object')
.compile ownership_operators_1
obj[0] = 10
if obj[0] ne 12 then exit, status=1
.compile ownership_operators_2
obj[0] = 10
if obj[0] ne 14 then exit, status=1
obj_destroy, obj
print, 'OPERATORS_OK'
]=] "OPERATORS_OK" "")

# The compiler owns an unfinished routine, but the registry owns completed
# definitions. Fail both before and after building the executable tree (with
# an uncommitted COMMON block), then use the old definition and replace it.
foreach(kind pro fun)
  set(target "ownership_${kind}")
  if(kind STREQUAL "pro")
    set(header "pro ${target}, result")
    set(body "result = 17")
    set(replacement_body "result = 29")
    set(call "${target}, result")
    set(bad_header "pro ${target}, result, result")
  else()
    set(header "function ${target}")
    set(body "return, 17")
    set(replacement_body "return, 29")
    set(call "result = ${target}()")
    set(bad_header "function ${target}, result, result")
  endif()
  file(WRITE "${TEST_DIR}/${target}_good.pro" "${header}\n${body}\nend\n")
  file(WRITE "${TEST_DIR}/${target}_replacement.pro"
    "${header}\n${replacement_body}\nend\n")
  foreach(stage parameters labels)
    set(bad_definition "${bad_header}\n${body}\nend\n")
    set(expected_error "RESULT is already defined")
    if(stage STREQUAL "labels")
      string(CONCAT bad_definition "${header}\ncommon ownership_pending, temporary\n"
        "goto, missing_ownership_label\n${body}\nend\n")
      set(expected_error "Undefined label MISSING_OWNERSHIP_LABEL")
    endif()
    file(WRITE "${TEST_DIR}/${target}_bad.pro"
      "pro ownership_kept_helper, result\nresult = 41\nend\n${bad_definition}")
    check_session("${target}_${stage}"
      ".compile ${target}_good\n.compile ${target}_bad\n${call}\nif result ne 17 then exit, status=1\nownership_kept_helper, result\nif result ne 41 then exit, status=1\n.compile ${target}_replacement\n${call}\nif result ne 29 then exit, status=1\nprint, 'OWNERSHIP_OK'"
      "OWNERSHIP_OK" "${expected_error}")
  endforeach()

  # Replacing an active routine still unwinds to the prompt. Its old tree
  # must not resume, and the registry must retain the replacement.
  file(WRITE "${TEST_DIR}/${target}_stopped.pro"
    "${header}\nstop\nprint, 'UNEXPECTED_SUCCESS'\n${body}\nend\n")
  file(WRITE "${TEST_DIR}/${target}_driver.pro"
    "${call}\nprint, 'UNEXPECTED_SUCCESS'\nend\n")
  check_session("${target}_active"
    ".compile ${target}_stopped\n.run ${target}_driver\n.compile ${target}_replacement\n${call}\nif result ne 29 then exit, status=1\nprint, 'ACTIVE_REPLACED'"
    "ACTIVE_REPLACED" "Procedure was compiled while active")
endforeach()
