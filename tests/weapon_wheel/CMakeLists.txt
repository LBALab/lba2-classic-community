# Host test for what the weapon wheel decides without the game (SOURCES/WEAPON_WHEEL.CPP): which
# place a stick or the arrows point at, the next weapon owned, and the mouse wheel's notches as key
# presses. The settings, the keyboard, the mouse and the pad are stubbed in the test.
add_executable(test_weapon_wheel
    test_weapon_wheel.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/WEAPON_WHEEL.CPP)

target_include_directories(test_weapon_wheel PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/tests    # test_harness.h
)

add_test(NAME test_weapon_wheel COMMAND test_weapon_wheel)
register_host_test(test_weapon_wheel)
