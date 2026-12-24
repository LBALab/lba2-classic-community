# The new menu's canvas (SOURCES/OPTIONS/OPTIONS_CANVAS.CPP), on a Log made here.
add_executable(test_menu_canvas test_menu_canvas.cpp ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS/OPTIONS_CANVAS.CPP)
target_include_directories(test_menu_canvas PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS)
set_target_properties(test_menu_canvas PROPERTIES CXX_STANDARD 11)
if(UNIX)
    target_link_libraries(test_menu_canvas PRIVATE m)
endif()
add_test(NAME test_menu_canvas COMMAND test_menu_canvas)
register_host_test(test_menu_canvas)
