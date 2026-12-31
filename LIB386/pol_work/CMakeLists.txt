set(SOURCES_FILES POLY.CPP POLYFILT.CPP NEARCUT.CPP)

# set(SOURCES_FILES_ASM POLY.ASM POLY_JMP.ASM POLYCLIP.ASM POLYDISC.ASM POLYFLAT.ASM POLYGOUR.ASM
#         POLYGTEX.ASM POLYLINE.ASM POLYLINE.ASM POLYTEXT.ASM POLYTEXT.ASM POLYTEXZ.ASM POLYTZF.ASM POLYTZG.ASM
#         TESTVUEF.ASM)
set(SOURCES_FILES_ASM POLY.CPP POLY_JMP.CPP POLYCLIP.CPP POLYDISC.CPP POLYFLAT.CPP POLYGOUR.CPP
        POLYGTEX.CPP POLYLINE.CPP POLYLINE.CPP POLYTEXT.CPP POLYTEXT.CPP POLYTEXZ.CPP POLYTZF.CPP POLYTZG.CPP
        TESTVUEF.CPP)

add_library(poly ${SOURCES_FILES} ${SOURCES_FILES_ASM})

# Propagate ENABLE_POLY_RECORDING to the poly library so recording hooks compile
# The hooks call into the recorder, so the library brings it along: a test that links
# poly without the game (tests/inv64) failed to link otherwise.
if(ENABLE_POLY_RECORDING)
  target_compile_definitions(poly PRIVATE ENABLE_POLY_RECORDING)
  target_link_libraries(poly PUBLIC snapshot)
endif()


# Configure all ASM files to be recognized as such (workaround for bug where .ASM uppercase extension is not recognized)
# foreach (FILE_ASM IN LISTS SOURCES_FILES_ASM)
#     set_source_files_properties(${FILE_ASM} PROPERTIES LANGUAGE ASM_MASM)
# endforeach ()
