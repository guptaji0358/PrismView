qt_add_executable(PrismView
    ${CMAKE_CURRENT_SOURCE_DIR}/../Cpp/main/main.cpp
)

set_source_files_properties(Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)
set_source_files_properties(ComboState.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(PrismView
    URI PrismViewApp
    VERSION 1.0
    QML_FILES
        Theme.qml
        ComboState.qml
        FloatingPanel.qml
        StudioButton.qml
        StudioComboBox.qml
        StudioSlider.qml
        StudioIcon.qml
        CustomTitleBar.qml
        TitleActions.qml
        RecentPanel.qml
        ShortcutsPanel.qml
        InspectorDrawer.qml
        AnimationDock.qml
        OrientationGizmo.qml
        EmptyStateOverlay.qml
        ToastBanner.qml
        ConverterWindow.qml
        Main.qml
        components/GlassPanel.qml
        components/SpringButton.qml
        components/EdgeHandle.qml
        components/EdgeDrawer.qml
)

# Runtime window/taskbar icon (QIcon ":/icons/prismview.ico" and ":/icons/prismview_256.png").
set_source_files_properties(../Resources/app_resources.qrc PROPERTIES
    QT_RESOURCE_ALIAS resources/app_resources.qrc
)
qt_add_resources(PrismView prismview_icons
    FILES ../Resources/app_resources.qrc
)

target_link_libraries(PrismView PRIVATE
    pv_engine
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::OpenGL
)

if(WIN32)
    # Embeds the .ico as the exe icon (File Explorer, Task Manager, shortcuts).
    set(PV_APP_ICON "${CMAKE_SOURCE_DIR}/scripts/Resources/icons/prismview.ico")
    configure_file(../Resources/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)
    target_sources(PrismView PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
    # Shell32 for SetCurrentProcessExplicitAppUserModelID (taskbar grouping).
    target_link_libraries(PrismView PRIVATE shell32)
endif()

set_target_properties(PrismView PROPERTIES
    WIN32_EXECUTABLE TRUE
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Copy Rust pv_core.dll next to executable after build
add_custom_command(TARGET PrismView POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PV_CORE_DLL}"
        "$<TARGET_FILE_DIR:PrismView>/pv_core.dll"
    COMMENT "Copying pv_core.dll to output directory"
)
