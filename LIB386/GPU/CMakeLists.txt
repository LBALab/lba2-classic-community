# The GPU renderer: the driver-agnostic core (gpur) and the host-neutral
# backends beside it. A backend bound to one host (the SDL3 GPU renderer) is
# that platform backend's own, under LIB386/PLATFORM/<host>/GPU, and the core
# reaches it through window.gpu_renderer.

# The GL backend. Built unconditionally: when GPURENDERER is on it is the
# working backend, otherwise RENDER_GL.CPP compiles the stub set that keeps
# every unconditional caller (WINDOW, SDL, menu, config) linkable.
add_subdirectory(GL)

add_library(gpur GPURENDERER.CPP)

target_include_directories(gpur PUBLIC ${CMAKE_SOURCE_DIR}/LIB386/H)
# Built unconditionally for the same reason: USE_GPURENDERER selects the real
# renderer over the GpuRenderer_* stub set that keeps every unconditional
# caller (menu, config, RENDER_SWITCH) linkable when the renderer is off.
if(GPURENDERER)
    target_compile_definitions(gpur PRIVATE USE_GPURENDERER)
endif()
target_link_libraries(gpur PUBLIC sys)
