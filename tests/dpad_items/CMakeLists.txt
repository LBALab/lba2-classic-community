# Host test for the items on the D-pad (SOURCES/DPADITEMS.CPP): what giving one to a shortcut
# does to the four, and what counts as a press. The settings layer is stubbed in the test.
add_executable(test_dpad_items
    test_dpad_items.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/DPADITEMS.CPP)

target_include_directories(test_dpad_items PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/tests    # test_harness.h
)

add_test(NAME test_dpad_items COMMAND test_dpad_items)
register_host_test(test_dpad_items)
