find_package(Qt6 REQUIRED COMPONENTS Test)

# Fails while the app uses Qt's private API, which would tie its package to one Qt version.
if(CMAKE_NM)
    add_test(NAME no_private_qt_api
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/private_api_test.sh" "${CMAKE_NM}"
            $<TARGET_FILE:jot-gui>)
endif()

# TZ is pinned so that wall-clock assertions do not depend on the host zone.
function(jot_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Test jotcore)
    if(JOT_TESTS_WITHOUT_LTO)
        target_link_options(${name} PRIVATE -fno-lto)
    endif()
    add_test(NAME ${name} COMMAND ${name})
    # The same on the host and inside a Flatpak build; tests that want a Flatpak say so.
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "TZ=UTC;QT_QPA_PLATFORM=offscreen;JOT_FLATPAK=0")
endfunction()

jot_add_test(tst_datacheck)
jot_add_test(tst_diagram)
jot_add_test(tst_datatable)
jot_add_test(tst_jsonschema)
jot_add_test(tst_frontmatter)
jot_add_test(tst_fuzzy)
jot_add_test(tst_joplinexport)
jot_add_test(tst_joplindatabase)
jot_add_test(tst_joplinimport)
jot_add_test(tst_layout)
jot_add_test(tst_listedit)
jot_add_test(tst_markdownedit)
jot_add_test(tst_merge)
jot_add_test(tst_monthmodel)
jot_add_test(tst_notehistory)
jot_add_test(tst_notescan)
jot_add_test(tst_templates)
jot_add_test(tst_export)
jot_add_test(tst_writingstats)
jot_add_test(tst_notetrail)
jot_add_test(tst_notetypes)
jot_add_test(tst_sync)
jot_add_test(tst_sigv4)
jot_add_test(tst_s3)
jot_add_test(tst_dropbox)
jot_add_test(tst_drive)
jot_add_test(tst_gitsync)
# Jot answers SSH as its askpass, which the test runs the built jot as.
target_compile_definitions(tst_gitsync PRIVATE JOT_BINARY="$<TARGET_FILE:jot>")
add_dependencies(tst_gitsync jot)
jot_add_test(tst_taskline)
jot_add_test(tst_todos)
jot_add_test(tst_webvideo)
jot_add_test(tst_imagesize)
jot_add_test(tst_callout)
jot_add_test(tst_footnote)
jot_add_test(tst_slashcommand)
jot_add_test(tst_joturl)
jot_add_test(tst_todoistimport)
target_compile_definitions(tst_todoistimport PRIVATE
    JOT_TODOIST_SYNC="${CMAKE_CURRENT_SOURCE_DIR}/data/todoist-sync.json")
jot_add_test(tst_quickadd)
jot_add_test(tst_vault)
jot_add_test(tst_vaultignore)
jot_add_test(tst_textfind)
jot_add_test(tst_textobjects)
jot_add_test(tst_translations)
jot_add_test(tst_vaultwatcher)
jot_add_test(tst_vaultindex)
jot_add_test(tst_rename)
jot_add_test(tst_identity)
jot_add_test(tst_searchquery)
jot_add_test(tst_settings)
target_compile_definitions(tst_identity PRIVATE JOT_EXPECT_DEVEL=$<BOOL:${JOT_DEVEL}>)
target_compile_definitions(tst_translations PRIVATE
    JOT_ENGLISH_TS="${PROJECT_SOURCE_DIR}/translations/jot_en.ts")
jot_add_test(tst_releasenotes)
target_compile_definitions(tst_releasenotes PRIVATE JOT_VERSION="${PROJECT_VERSION}")
jot_add_test(tst_release)
target_link_libraries(tst_release PRIVATE jotui)
# Release tarballs leave out docs/, so packages build without this check.
if(EXISTS ${PROJECT_SOURCE_DIR}/docs/SETTINGS.md)
    jot_add_test(tst_settingsdoc)
    target_compile_definitions(tst_settingsdoc PRIVATE JOT_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
endif()
jot_add_test(tst_themes)
target_link_libraries(tst_themes PRIVATE jotui)
jot_add_test(tst_themecontroller)
target_link_libraries(tst_themecontroller PRIVATE jotui)
jot_add_test(tst_emoji)
target_link_libraries(tst_emoji PRIVATE jotui)
jot_add_test(tst_htmltomarkdown)
target_link_libraries(tst_htmltomarkdown PRIVATE jotui)
jot_add_test(tst_medialog)
target_link_libraries(tst_medialog PRIVATE jotui)
jot_add_test(tst_math)
target_link_libraries(tst_math PRIVATE jotui)
jot_add_test(tst_keyrouter)
target_link_libraries(tst_keyrouter PRIVATE jotui)
jot_add_test(tst_quickcapture)
target_link_libraries(tst_quickcapture PRIVATE jotui)
jot_add_test(tst_windowbuttons)
target_link_libraries(tst_windowbuttons PRIVATE jotui)
jot_add_test(tst_vaultcontroller)
target_link_libraries(tst_vaultcontroller PRIVATE jotui)
jot_add_test(tst_todoreminders)
target_link_libraries(tst_todoreminders PRIVATE jotui)
target_compile_definitions(tst_vaultcontroller PRIVATE
    JOT_SAMPLE_VAULT="${CMAKE_CURRENT_SOURCE_DIR}/data/sample-vault")
if(JOT_HAS_WEB_VIDEO)
    jot_add_test(tst_webvideoplayer)
    target_link_libraries(tst_webvideoplayer PRIVATE jotui jotuiplugin Qt6::WebEngineQuick)
endif()
jot_add_test(tst_noteeditor)
target_link_libraries(tst_noteeditor PRIVATE jotui jotuiplugin Qt6::QuickControls2 KF6::SonnetCore)
target_compile_definitions(tst_noteeditor PRIVATE
    JOT_SAMPLE_VAULT="${CMAKE_CURRENT_SOURCE_DIR}/data/sample-vault")
jot_add_test(tst_lists)
target_link_libraries(tst_lists PRIVATE jotui jotuiplugin Qt6::QuickControls2)
target_compile_definitions(tst_lists PRIVATE
    JOT_SAMPLE_VAULT="${CMAKE_CURRENT_SOURCE_DIR}/data/sample-vault")
jot_add_test(tst_dialogs)
target_link_libraries(tst_dialogs PRIVATE jotui jotuiplugin Qt6::QuickControls2)
jot_add_test(tst_markdownhighlighter)
target_link_libraries(tst_markdownhighlighter PRIVATE jotui)
jot_add_test(tst_dropdown)
target_link_libraries(tst_dropdown PRIVATE jotui jotuiplugin Qt6::QuickControls2)
jot_add_test(tst_vaultcommands)
target_link_libraries(tst_vaultcommands PRIVATE jotcli)
target_compile_definitions(tst_vaultcommands PRIVATE
    JOT_SAMPLE_VAULT="${CMAKE_CURRENT_SOURCE_DIR}/data/sample-vault")
jot_add_test(tst_completion)
target_link_libraries(tst_completion PRIVATE jotcli)
jot_add_test(tst_lsp)
target_link_libraries(tst_lsp PRIVATE jotcli)
target_compile_definitions(tst_lsp PRIVATE
    JOT_SAMPLE_VAULT="${CMAKE_CURRENT_SOURCE_DIR}/data/sample-vault")
jot_add_test(tst_diagnostics)

# The bash completion script, against the built jot.
find_program(BASH bash)
if(BASH)
    add_test(NAME completion_script
        COMMAND ${BASH} ${CMAKE_CURRENT_SOURCE_DIR}/completion_test.sh
            ${PROJECT_SOURCE_DIR}/data/completions/jot.bash $<TARGET_FILE:jot>)
    set_tests_properties(completion_script PROPERTIES ENVIRONMENT "TZ=UTC;NO_COLOR=1")
endif()

# qmlformat laying out every QML file, where it is installed: one it cannot read it mangles.
find_program(QMLFORMAT qmlformat
    HINTS "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}" /usr/lib64/qt6/bin /usr/lib/qt6/bin
        /usr/lib/x86_64-linux-gnu/qt6/bin)
if(QMLFORMAT)
    add_test(NAME qmlformat_reads
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/qmlformat_test.sh ${QMLFORMAT}
            ${PROJECT_SOURCE_DIR}/src/ui)
endif()

# The installer jotwriter.org serves, against stand-in systems and a stand-in
# GitHub release. Release tarballs leave out the site, and the installer only
# runs on x86_64.
if(EXISTS ${PROJECT_SOURCE_DIR}/www/install.sh AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
    add_test(NAME install_script
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/install_test.sh
            ${PROJECT_SOURCE_DIR}/www/install.sh ${CMAKE_CURRENT_SOURCE_DIR}/data/github-release.json)
endif()

# `jot check`, as CI runs it, against the built jot.
jot_add_test(tst_checkcommand)
target_compile_definitions(tst_checkcommand PRIVATE JOT_BINARY="$<TARGET_FILE:jot>")
add_dependencies(tst_checkcommand jot)
