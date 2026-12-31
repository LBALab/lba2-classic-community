# The script tools (scripts/dev/scene_disasm.py, scene_asm.py, scene_lint.py) on scenes made
# up in the tests, so no retail data; the retail scenes are tests/automation/test_scene_asm.sh's.
find_program(SCENE_ASM_TEST_PYTHON NAMES python3)
if(SCENE_ASM_TEST_PYTHON)
    foreach(name test_scene_asm test_scene_lint)
        add_custom_target(${name})
        add_test(NAME ${name}
            COMMAND ${SCENE_ASM_TEST_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/${name}.py)
        register_host_test(${name})
    endforeach()
endif()
