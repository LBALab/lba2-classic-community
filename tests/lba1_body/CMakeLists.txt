add_executable(test_lba1_body
    test_lba1_body.cpp
    ${CMAKE_SOURCE_DIR}/SOURCES/GAMEPROFILE.CPP
    ${CMAKE_SOURCE_DIR}/SOURCES/LBA1BODY.CPP
)

target_include_directories(test_lba1_body PRIVATE
    ${CMAKE_SOURCE_DIR}/LIB386/H
    ${CMAKE_SOURCE_DIR}/SOURCES
)

# What the loader builds is drawn by the renderer it builds it for.
target_link_libraries(test_lba1_body PRIVATE obj 3D poly svg sys lba2_platform)

set_target_properties(test_lba1_body PROPERTIES CXX_STANDARD 11)

add_test(NAME test_lba1_body COMMAND test_lba1_body)

register_host_test(test_lba1_body)
