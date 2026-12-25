add_executable(test_config_overlay test_config_overlay.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/CONFIG_OVERLAY.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/DEFFILE.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/FILES.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/DISCIMG.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/ISO9660.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/LOADSAVE.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/LOGPRINT.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/LOG.CPP
    ${CMAKE_SOURCE_DIR}/LIB386/SYSTEM/ITOA.CPP)

target_include_directories(test_config_overlay PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES
    ${CMAKE_SOURCE_DIR}/LIB386/H
)

target_compile_definitions(test_config_overlay PRIVATE LBA_LOG_NO_PLATFORM)

set_target_properties(test_config_overlay PROPERTIES CXX_STANDARD 11)

add_test(NAME test_config_overlay COMMAND test_config_overlay)

register_host_test(test_config_overlay)
