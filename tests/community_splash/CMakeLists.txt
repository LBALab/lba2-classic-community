# The community splash (SOURCES/COMMUNITY_SPLASH.CPP): its picture as the program holds it.
add_executable(test_community_splash
    test_community_splash.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/COMMUNITY_SPLASH.CPP
    ${CMAKE_SOURCE_DIR}/SOURCES/IMAGE_LOAD.CPP
)
target_include_directories(test_community_splash PRIVATE
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/SOURCES
)
set_target_properties(test_community_splash PROPERTIES CXX_STANDARD 11)
add_test(NAME test_community_splash COMMAND test_community_splash)
register_host_test(test_community_splash)
