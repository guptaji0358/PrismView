qt_add_executable(PrismView
    main.cpp
)

set_source_files_properties(qml/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(PrismView
    URI PrismViewApp
    VERSION 1.0
    QML_FILES
        qml/Theme.qml
        qml/FloatingPanel.qml
        qml/StudioButton.qml
        qml/StudioComboBox.qml
        qml/StudioSlider.qml
        qml/StudioIcon.qml
        qml/CustomTitleBar.qml
        qml/InspectorDrawer.qml
        qml/AnimationDock.qml
        qml/OrientationGizmo.qml
        qml/EmptyStateOverlay.qml
        qml/ToastBanner.qml
        qml/Main.qml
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
