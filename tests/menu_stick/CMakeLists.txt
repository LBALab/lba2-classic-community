# The left stick as the new menu's arrows (SOURCES/OPTIONS/OPTIONS_STICK.CPP).
add_executable(test_menu_stick test_menu_stick.cpp ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS/OPTIONS_STICK.CPP)
target_include_directories(test_menu_stick PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS)
set_target_properties(test_menu_stick PROPERTIES CXX_STANDARD 11)
add_test(NAME test_menu_stick COMMAND test_menu_stick)
register_host_test(test_menu_stick)
