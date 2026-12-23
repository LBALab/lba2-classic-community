# The game menu's title (SOURCES/OPTIONS/OPTIONS_LOGO.CPP), painted over frames made here.
add_executable(test_menu_logo test_menu_logo.cpp ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS/OPTIONS_LOGO.CPP)
target_include_directories(test_menu_logo PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS)
set_target_properties(test_menu_logo PROPERTIES CXX_STANDARD 11)
if(UNIX)
    target_link_libraries(test_menu_logo PRIVATE m)
endif()
add_test(NAME test_menu_logo COMMAND test_menu_logo)
register_host_test(test_menu_logo)
