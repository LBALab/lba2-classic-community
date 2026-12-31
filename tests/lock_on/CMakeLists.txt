# Host test for what lock-on decides without the game (SOURCES/LOCKON.CPP): what a press of its
# key takes, and when. The settings layer is stubbed in the test.
add_executable(test_lock_on
    test_lock_on.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/LOCKON.CPP)

target_include_directories(test_lock_on PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/tests    # test_harness.h
)

add_test(NAME test_lock_on COMMAND test_lock_on)
register_host_test(test_lock_on)
