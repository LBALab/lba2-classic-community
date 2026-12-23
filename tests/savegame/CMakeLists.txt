add_executable(test_savegame_load_bounds test_load_bounds.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/SAVEGAME_LOAD_BOUNDS.CPP)

target_include_directories(test_savegame_load_bounds PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES
    ${CMAKE_SOURCE_DIR}/LIB386/H
)

set_target_properties(test_savegame_load_bounds PROPERTIES CXX_STANDARD 11)

add_test(NAME test_savegame_load_bounds COMMAND test_savegame_load_bounds)

register_host_test(test_savegame_load_bounds)

add_executable(test_save_name_validation test_save_name_validation.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/SAVENAME_VALIDATION.CPP)

target_include_directories(test_save_name_validation PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES
    ${CMAKE_SOURCE_DIR}/LIB386/H
)

set_target_properties(test_save_name_validation PROPERTIES CXX_STANDARD 11)

add_test(NAME test_save_name_validation COMMAND test_save_name_validation)

register_host_test(test_save_name_validation)

# A whole save, written, read back and refused when damaged, by the engine's own
# save code. save_world.cpp stands in for the rest of the engine.
add_executable(test_whole_save test_whole_save.cpp save_world.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/SAVEGAME.CPP
    ${CMAKE_SOURCE_DIR}/SOURCES/SAVEGAME_WIRE.CPP
    ${CMAKE_SOURCE_DIR}/SOURCES/SAVEGAME_LOAD_BOUNDS.CPP
    ${CMAKE_SOURCE_DIR}/SOURCES/LZSS.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/FILES.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/DISCIMG.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/ISO9660.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/LOADSAVE.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/LOGPRINT.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/LOG.CPP)

target_include_directories(test_whole_save PRIVATE
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/SOURCES
)

lba2_test_tmp_dir(whole_save_tmp test_whole_save)
target_compile_definitions(test_whole_save PRIVATE
    LBA_LOG_NO_PLATFORM
    TEST_TMP_DIR="${whole_save_tmp}")

set_target_properties(test_whole_save PROPERTIES CXX_STANDARD 11)

add_test(NAME test_whole_save COMMAND test_whole_save)

register_host_test(test_whole_save)
