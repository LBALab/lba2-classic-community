# The new menu's Zilla Slab (SOURCES/OPTIONS/OPTIONS_FONT.CPP), through its canvas, on a Log made here.
add_executable(test_menu_font test_menu_font.cpp ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS/OPTIONS_FONT.CPP
    ${CMAKE_SOURCE_DIR}/SOURCES/UI_CANVAS.CPP ${CMAKE_SOURCE_DIR}/LIB386/SVGA/stb_truetype.c
    ${MENU_LABELS_CPP} ${MENU_HELP_CPP})
target_include_directories(test_menu_font PRIVATE ${CMAKE_SOURCE_DIR}/LIB386/H ${CMAKE_SOURCE_DIR}/LIB386/SVGA
    ${CMAKE_SOURCE_DIR}/SOURCES ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS)
set_target_properties(test_menu_font PROPERTIES CXX_STANDARD 11)
if(UNIX)
    target_link_libraries(test_menu_font PRIVATE m)
endif()
add_test(NAME test_menu_font COMMAND test_menu_font)
register_host_test(test_menu_font)
