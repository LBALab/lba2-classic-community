# The window's app ID is LBA2_DESKTOP_ID (SOURCES/BUILD_INFO.h.in hands it to the
# binary), and a Linux desktop finds the window's icon by comparing it with the
# .desktop file's name and StartupWMClass=. Fill the templates in with an
# executable name and a desktop ID that differ, as an alternate-branded build has
# them, and check which of the two each line took. With the defaults, which are
# the same word, a line that takes the wrong one looks right.
set(LBA2_EXECUTABLE_NAME "exe-fixture")
set(LBA2_DESKTOP_ID "id-fixture")
set(LBA2_BUNDLE_IDENTIFIER "org.example.bundle-fixture")

function(expect_line file line)
    file(STRINGS "${OUT_DIR}/${file}" lines)
    list(FIND lines "${line}" at)
    if(at EQUAL -1)
        list(JOIN lines "\n" text)
        message(FATAL_ERROR "${file}: no line '${line}' in:\n${text}")
    endif()
endfunction()

configure_file("${SOURCE_DIR}/packaging/lba2cc.desktop.in" "${OUT_DIR}/app.desktop" @ONLY)
expect_line(app.desktop "Exec=exe-fixture")
expect_line(app.desktop "Icon=id-fixture")
expect_line(app.desktop "StartupWMClass=id-fixture")

configure_file("${SOURCE_DIR}/packaging/lba2cc.metainfo.xml.in" "${OUT_DIR}/app.metainfo.xml" @ONLY)
expect_line(app.metainfo.xml "  <launchable type=\"desktop-id\">id-fixture.desktop</launchable>")

configure_file("${SOURCE_DIR}/SOURCES/BUILD_INFO.h.in" "${OUT_DIR}/BUILD_INFO.h")
expect_line(BUILD_INFO.h "#define LBA2_DESKTOP_ID          \"id-fixture\"")
