# The save folder as the new menu lists it (SOURCES/SAVELIST.CPP), over real files.
add_executable(test_save_list
    test_save_list.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/SAVELIST.CPP
    ${CMAKE_SOURCE_DIR}/SOURCES/SAVENAME_VALIDATION.CPP
    # FILES.CPP falls back to the disc image on a read, which needs these to link
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/FILES.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/DISCIMG.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/ISO9660.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/LOG.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/STRING.CPP
)
target_include_directories(test_save_list PRIVATE
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/SOURCES
)
target_compile_definitions(test_save_list PRIVATE TEST_TMP_DIR="${CMAKE_CURRENT_BINARY_DIR}")
set_target_properties(test_save_list PROPERTIES CXX_STANDARD 11)
add_test(NAME test_save_list COMMAND test_save_list)
register_host_test(test_save_list)
