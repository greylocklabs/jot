# The player for web videos needs Qt WebEngine, so it is in the module only when that is built.
set(jot_web_video_qml)
if(JOT_HAS_WEB_VIDEO)
    set(jot_web_video_qml WebVideoPlayer.qml)
endif()

# The QML files sit at this module's root, which is what Qt expects. Keeping
# them in a subdirectory would require a hand-written qmldir (policy QTP0004).
qt_add_qml_module(jotui
    URI Jot.Ui
    VERSION 1.0
    STATIC
    # qmllint and qmlls expect the output path to mirror the module URI.
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Jot/Ui
    # Theme exposes QColor properties; older qmllint only maps them to QML's
    # color type when QtQuick is a declared dependency.
    DEPENDENCIES QtQuick
    SOURCES
        ThemeController.h
        ThemeController.cpp
        DesktopTextScale.h
        DesktopTextScale.cpp
        WindowButtons.h
        WindowButtons.cpp
        BacklinksModel.h
        BacklinksModel.cpp
        CodeHighlighter.h
        CodeHighlighter.cpp
        DataStyler.h
        DataStyler.cpp
        DataTableModel.h
        DataTableModel.cpp
        EmojiList.h
        EmojiList.cpp
        MarkdownHighlighter.h
        MarkdownHighlighter.cpp
        MarkdownStyler.h
        MarkdownStyler.cpp
        NotebookModel.h
        NotebookModel.cpp
        NoteListModel.h
        NoteListModel.cpp
        NoteReader.h
        NoteReader.cpp
        HtmlToMarkdown.h
        HtmlToMarkdown.cpp
        MediaLog.h
        MediaLog.cpp
        SwitcherModel.h
        SwitcherModel.cpp
        TagModel.h
        TagModel.cpp
        TaskModel.h
        TrashModel.h
        TrashModel.cpp
        TaskModel.cpp
        QuickCapture.h
        QuickCapture.cpp
        SyncController.h
        SyncController.cpp
        ToDoReminders.h
        ToDoReminders.cpp
        VaultController.h
        VaultController.cpp
        ReleaseInfo.h
        ReleaseInfo.cpp
        SettingsForeign.h
        StartAtLoginSetting.h
        MonthModelForeign.h
        SupportActions.h
        SupportActions.cpp
        ThemesController.h
        ThemesController.cpp
        KeyRouter.h
        KeyRouter.cpp
        ViEditor.h
        ViEditor.cpp
        AudioRecorder.h
        AudioRecorder.cpp
        MathRenderer.h
        MathRenderer.cpp
    QML_FILES
        Main.qml
        AboutDialog.qml
        AdvancedSearch.qml
        Backlinks.qml
        Badge.qml
        AttachmentCard.qml
        AttachmentCleanup.qml
        CheckBox.qml
        ChoiceToast.qml
        CloseButton.qml
        AudioPlayer.qml
        ConfirmDialog.qml
        ExportDialog.qml
        NoteTabs.qml
        NoticeToast.qml
        Outline.qml
        WhyDisabled.qml
        RemoveButton.qml
        DataTableView.qml
        ColumnSplitter.qml
        CommandPalette.qml
        ConflictResolver.qml
        DangerButton.qml
        Dropdown.qml
        EmojiPicker.qml
        DatePicker.qml
        Field.qml
        FormatBar.qml
        FindBar.qml
        CommitDialog.qml
        TagView.qml
        CodeBackdrops.qml
        VideoPlayer.qml
        WebVideo.qml
        ${jot_web_video_qml}
        SeekBar.qml
        FormRow.qml
        FoldArrows.qml
        FoundMarks.qml
        Glyph.qml
        IconButton.qml
        KeyCap.qml
        KeyHelp.qml
        LazyPopup.qml
        LinkPreview.qml
        Logo.qml
        MenuCard.qml
        MenuEntry.qml
        ModeSwitch.qml
        NoteEditor.qml
        NoteList.qml
        SyntaxGuide.qml
        NotebookTarget.qml
        PickerButton.qml
        PillButton.qml
        PropertiesPanel.qml
        QuoteBars.qml
        CalloutIcons.qml
        QuickAdd.qml
        TaskSchedule.qml
        QuickSwitcher.qml
        ResizeFrame.qml
        SettingsDialog.qml
        SideTab.qml
        Scrim.qml
        Sidebar.qml
        SoftShadow.qml
        StickerButton.qml
        SuggestionPopup.qml
        SwitcherRow.qml
        ThemeEditor.qml
        TypeEditor.qml
        ViStatusLine.qml
        WhichKey.qml
        Tip.qml
        ReportDialog.qml
        TrashConfirm.qml
        JoplinImport.qml
        TodoistImport.qml
        TaskList.qml
        TrashList.qml
        TrashPreview.qml
        Toggle.qml
        UpdateDialog.qml
        Welcome.qml
        WhatsNewDialog.qml
        HistoryDialog.qml
        WindowControls.qml
)
# Bytecode alone: the C++ qmlcachegen otherwise writes calls Qt's private API, which ties the
# package to the one Qt minor version it was built against.
set_property(TARGET jotui APPEND PROPERTY QT_QMLCACHEGEN_ARGUMENTS --only-bytecode)

qt_add_resources(jotui "jot_logo"
    PREFIX "/jot"
    BASE "${PROJECT_SOURCE_DIR}"
    FILES "${PROJECT_SOURCE_DIR}/assets/logo.png"
)

# The syntax guides the help menu and advanced search show.
qt_add_resources(jotui "jot_syntax"
    PREFIX "/jot"
    BASE "${PROJECT_SOURCE_DIR}/data"
    FILES "${PROJECT_SOURCE_DIR}/data/syntax.md" "${PROJECT_SOURCE_DIR}/data/search-syntax.md"
)

# Names for the emoji picker's search, made by data/emoji.pl.
qt_add_resources(jotui "jot_emoji"
    PREFIX "/jot"
    BASE "${PROJECT_SOURCE_DIR}/data"
    FILES "${PROJECT_SOURCE_DIR}/data/emoji.txt"
)
# The files export presets hand Pandoc; data/export/manuscript.py makes the documents.
qt_add_resources(jotui "jot_export"
    PREFIX "/jot/export"
    BASE "${PROJECT_SOURCE_DIR}/data/export"
    FILES "${PROJECT_SOURCE_DIR}/data/export/manuscript.css"
          "${PROJECT_SOURCE_DIR}/data/export/manuscript.docx"
          "${PROJECT_SOURCE_DIR}/data/export/manuscript.odt"
          "${PROJECT_SOURCE_DIR}/data/export/manuscript.yaml"
)

target_include_directories(jotui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(jotui PUBLIC greylock::ui Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Multimedia jotcore)
target_link_libraries(jotui PRIVATE KF6::SyntaxHighlighting KF6::SonnetCore microtex ${CMAKE_DL_LIBS})
if(JOT_HAS_WEB_VIDEO)
    target_link_libraries(jotui PUBLIC Qt6::WebEngineQuick)
    target_compile_definitions(jotui PUBLIC JOT_WEB_VIDEO=1)
endif()

# MicroTeX's fonts, unpacked to the cache the first time math is drawn.
file(GLOB_RECURSE microtex_res RELATIVE "${PROJECT_SOURCE_DIR}/third_party/microtex/res"
    "${PROJECT_SOURCE_DIR}/third_party/microtex/res/*")
list(TRANSFORM microtex_res PREPEND "${PROJECT_SOURCE_DIR}/third_party/microtex/res/")
qt_add_resources(jotui "jot_microtex"
    PREFIX "/jot/microtex"
    BASE "${PROJECT_SOURCE_DIR}/third_party/microtex/res"
    FILES ${microtex_res}
)
