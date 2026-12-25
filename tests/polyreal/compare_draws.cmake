# Draws the recorded game frames of tests/SNAPSHOT/fixtures and random triangles
# with the fillers built on either branch of POLYGON/POLYREAL.H, and fails at the
# first picture or Z-buffer that differs.
#
#   cmake -DREPLAY=... -DREPLAY_PORTABLE=... -DTRIANGLES=... -DTRIANGLES_PORTABLE=...
#         -DFIXTURES=<dir> -DOUT=<dir> -P compare_draws.cmake

function(compare what a b)
    execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files "${a}" "${b}" RESULT_VARIABLE differs)
    if(differs)
        message(FATAL_ERROR "${what} differs between ${a} and ${b}")
    endif()
endfunction()

file(MAKE_DIRECTORY "${OUT}")

file(GLOB recordings "${FIXTURES}/*.lba2polyrec")
list(LENGTH recordings count)
if(count EQUAL 0)
    message(FATAL_ERROR "no recordings in ${FIXTURES}")
endif()
foreach(recording IN LISTS recordings)
    get_filename_component(name "${recording}" NAME_WE)
    foreach(side REPLAY REPLAY_PORTABLE)
        execute_process(COMMAND "${${side}}" "${recording}" "${OUT}/${side}.raw" RESULT_VARIABLE failed ERROR_VARIABLE log)
        if(failed)
            message(FATAL_ERROR "${side} ${name}: ${failed}\n${log}")
        endif()
    endforeach()
    compare("${name}'s picture" "${OUT}/REPLAY.raw" "${OUT}/REPLAY_PORTABLE.raw")
    compare("${name}'s Z-buffer" "${OUT}/REPLAY_zbuf.raw" "${OUT}/REPLAY_PORTABLE_zbuf.raw")
endforeach()

foreach(side TRIANGLES TRIANGLES_PORTABLE)
    execute_process(COMMAND "${${side}}" OUTPUT_FILE "${OUT}/${side}.txt" RESULT_VARIABLE failed)
    if(failed)
        message(FATAL_ERROR "${side}: ${failed}")
    endif()
endforeach()
compare("the triangles' checksums" "${OUT}/TRIANGLES.txt" "${OUT}/TRIANGLES_PORTABLE.txt")

message(STATUS "${count} recorded frames and the random triangles are the same on both")
