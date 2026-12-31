# Which commit cmake/write_version.cmake writes: git's, else LBA2_BUILD_COMMIT
# from the environment, else "unknown".
#
# Inputs (passed via -D from the test harness):
#   WORK_DIR          — scratch directory, emptied first
#   GIT_EXECUTABLE    — full path to `git`, or empty if not found

get_filename_component(REPO_DIR "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(HASH "0123456789abcdef0123456789abcdef01234567")

file(REMOVE_RECURSE "${WORK_DIR}")
file(MAKE_DIRECTORY "${WORK_DIR}/no_git")
file(WRITE "${WORK_DIR}/no_git/VERSION" "1.2.3\n")

# env_arg is one `cmake -E env` argument: NAME=VALUE or --unset=NAME.
function(expect_commit source_dir env_arg expected)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "${env_arg}"
                "${CMAKE_COMMAND}"
                "-DSOURCE_DIR=${source_dir}"
                "-DOUT_TXT=${WORK_DIR}/VERSION.txt"
                "-DOUT_HDR=${WORK_DIR}/VERSION_GENERATED.h"
                "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
                -P "${REPO_DIR}/cmake/write_version.cmake"
        RESULT_VARIABLE status)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "write_version.cmake failed with ${env_arg}")
    endif()
    file(READ "${WORK_DIR}/VERSION_GENERATED.h" header)
    if(NOT header MATCHES "LBA2_COMMIT_STRING \"${expected}\"")
        message(FATAL_ERROR "${source_dir}, ${env_arg}: expected '${expected}' in\n${header}")
    endif()
endfunction()

expect_commit("${WORK_DIR}/no_git" "--unset=LBA2_BUILD_COMMIT" "unknown")
expect_commit("${WORK_DIR}/no_git" "LBA2_BUILD_COMMIT=${HASH}" "0123456789ab")
expect_commit("${WORK_DIR}/no_git" "LBA2_BUILD_COMMIT=0123456" "0123456")
# Not a commit's hash: a branch name, or an expression CI left empty.
expect_commit("${WORK_DIR}/no_git" "LBA2_BUILD_COMMIT=main" "unknown")
expect_commit("${WORK_DIR}/no_git" "LBA2_BUILD_COMMIT=" "unknown")

# In a clone git's own answer stands, so a variable left over from another build
# cannot mislabel it. Needs this tree to be a clone that git can read.
if(GIT_EXECUTABLE AND EXISTS "${REPO_DIR}/.git")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short=12 HEAD
        WORKING_DIRECTORY "${REPO_DIR}"
        RESULT_VARIABLE git_status OUTPUT_VARIABLE head
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(git_status EQUAL 0)
        expect_commit("${REPO_DIR}" "LBA2_BUILD_COMMIT=${HASH}" "${head}")
    endif()
endif()
