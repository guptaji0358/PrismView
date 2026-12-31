add_executable(pv_tests
    test_engine.cpp
)

target_link_libraries(pv_tests PRIVATE
    pv_engine
    Qt6::Core
    Qt6::Gui
    assimp::assimp
)

set_target_properties(pv_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

add_custom_command(TARGET pv_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PV_CORE_DLL}"
        "$<TARGET_FILE_DIR:pv_tests>/pv_core.dll"
    COMMENT "Copying pv_core.dll to test output directory"
)

add_test(NAME pv_tests COMMAND pv_tests)

add_executable(pv_converter_tests
    test_converter.cpp
)

target_link_libraries(pv_converter_tests PRIVATE
    pv_engine
)

set_target_properties(pv_converter_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

add_test(NAME pv_converter_tests COMMAND pv_converter_tests)
