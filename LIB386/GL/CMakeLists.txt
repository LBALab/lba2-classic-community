add_library(gly RENDER_GL.CPP)

target_include_directories(gly PUBLIC ${CMAKE_SOURCE_DIR}/LIB386/H)
# gly is always built: with GPURENDERER on it is the real backend (and the
# renderer state globals), with it off it compiles the stubs that keep every
# caller's references linkable. USE_GPURENDERER selects which half compiles.
if(GPURENDERER)
    target_compile_definitions(gly PRIVATE USE_GPURENDERER)
endif()
target_link_libraries(gly PUBLIC sys)

if(ANDROID OR LBA2_GLES2)
    # The GL dialect macro is a build decision, so the platform conditional
    # lives here in CMake and the renderer source stays platform-clean
    # (arch-check rule 3). The platform backend asks for the same dialect's
    # context (LIB386/PLATFORM/CMakeLists.txt).
    target_compile_definitions(gly PRIVATE USE_GLES2)
endif()
# No GL library is linked: every entry point comes from the context through
# the platform (GL_API.H), which binds the library the context belongs to.
if(WIN32)
    # The Windows GL entry points' calling convention.
    target_compile_definitions(gly PRIVATE LBA2_GL_APIENTRY=__stdcall)
endif()

# Present + fill seams: SetGpuPresentHooks (SVGA/SDL.CPP) and the
# Fill_Poly_SetHook call that registers the triangle hook.
target_link_libraries(gly PUBLIC svg poly)
