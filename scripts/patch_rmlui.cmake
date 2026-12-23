find_package(Git REQUIRED QUIET)
execute_process(COMMAND "${GIT_EXECUTABLE}" checkout --quiet --force -- . COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${GIT_EXECUTABLE}" clean --quiet --force -d Source Include COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace --whitespace=nowarn
        "${CMAKE_CURRENT_LIST_DIR}/rmlui.patch"
        COMMAND_ERROR_IS_FATAL ANY
)
