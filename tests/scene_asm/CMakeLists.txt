# The script tools (scripts/dev/scene_disasm.py, scene_asm.py) on scenes made up in
# the test, so no retail data; the retail scenes are tests/automation/test_scene_asm.sh's.
find_program(SCENE_ASM_TEST_PYTHON NAMES python3)
if(SCENE_ASM_TEST_PYTHON)
    add_custom_target(test_scene_asm)
    add_test(NAME test_scene_asm
        COMMAND ${SCENE_ASM_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/test_scene_asm.py)
    register_host_test(test_scene_asm)
endif()
