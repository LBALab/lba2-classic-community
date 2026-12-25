# The new menu's prompts: what a page and a row name (SOURCES/OPTIONS/OPTIONS_MENU.CPP), and
# what a pad's buttons are called (OPTIONS_PADNAMES.CPP). The rest of the menu is the stubs
# menu_guards has.
add_executable(test_menu_prompts
    test_menu_prompts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../menu_guards/menu_guards_stubs.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS/OPTIONS_MENU.CPP
    ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS/OPTIONS_PADNAMES.CPP
    ${MENU_LABELS_CPP}
)
target_include_directories(test_menu_prompts PRIVATE
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/SOURCES
    ${CMAKE_SOURCE_DIR}/SOURCES/OPTIONS
)
set_target_properties(test_menu_prompts PROPERTIES CXX_STANDARD 11)
add_test(NAME test_menu_prompts COMMAND test_menu_prompts)
register_host_test(test_menu_prompts)
