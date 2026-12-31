# The achievements' rules and the text of their store file (SOURCES/ACHIEVE_RULES.H): what
# earns each, that it is earned once, what a cheat brings about, and a damaged file.
add_executable(test_achieve_rules test_achieve_rules.cpp ${CMAKE_SOURCE_DIR}/SOURCES/ACHIEVE_RULES.CPP)

target_include_directories(test_achieve_rules PRIVATE
    ${CMAKE_SOURCE_DIR}/SOURCES  # ACHIEVE_RULES.H
    ${CMAKE_SOURCE_DIR}/LIB386/H # SYSTEM/ADELINE_TYPES.H (S32)
    ${CMAKE_SOURCE_DIR}/tests    # test_harness.h
)
set_target_properties(test_achieve_rules PROPERTIES CXX_STANDARD 11)

add_test(NAME test_achieve_rules COMMAND test_achieve_rules)
register_host_test(test_achieve_rules)
