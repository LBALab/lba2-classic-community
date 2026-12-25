# The menu loop's guards (SOURCES/OPTIONS/OPTIONS_MENU.CPP), forced. Each guard is an assert in
# a debug build and a traced problem in a release one, so the loop's file is built here with
# NDEBUG whatever the build type, and the rest of the menu is stubs (menu_guards_stubs.cpp).
add_executable(test_menu_guards
    test_menu_guards.cpp
    menu_guards_stubs.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS/OPTIONS_MENU.CPP
)
target_include_directories(test_menu_guards PRIVATE
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/SOURCES
    ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS
)
target_compile_definitions(test_menu_guards PRIVATE NDEBUG)
set_target_properties(test_menu_guards PROPERTIES CXX_STANDARD 11)
add_test(NAME test_menu_guards COMMAND test_menu_guards)
register_host_test(test_menu_guards)
