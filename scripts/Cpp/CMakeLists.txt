add_library(pv_engine STATIC
    include/MathTypes.h
    include/SceneData.h
    include/CoreBridge.h
    include/OrbitCamera.h
    include/ModelLoader.h
    include/FbxLoader.h
    include/Renderer.h
    include/ShaderCommon.h
    include/EnvironmentFilter.h
    include/Accumulator.h
    include/ViewportItem.h
    include/ViewerController.h
    include/MeshConverter.h
    include/MeshConverterInternal.h
    src/MeshConverter.cpp
    src/MeshConverterRead.cpp
    src/MeshConverterWrite.cpp
    src/MeshConverterGlb.cpp
    include/SceneConvert.h
    src/SceneConvert.cpp
    include/ExportModel.h
    src/ExportInternal.h
    src/ExportCommon.cpp
    src/ExportText.cpp
    src/ExportScene.cpp
    src/ExportBytes.h
    src/ExportQuake.cpp
    src/ExportChunks.cpp
    src/ExportMisc.cpp
    src/ExportTerrain.cpp
    src/ExportIfc.cpp
    include/ConverterController.h
    src/ConverterController.cpp
    include/ConvertBatch.h
    src/ConvertBatch.cpp
    src/CoreBridge.cpp
    src/OrbitCamera.cpp
    src/ModelLoader.cpp
    include/PartSplitter.h
    include/TriangleOrder.h
    src/TriangleOrder.cpp
    src/PartSplitter.cpp
    src/FbxLoader.cpp
    include/ModelFormats.h
    include/AssimpLoader.h
    include/AssimpInternal.h
    include/AssimpFileSystem.h
    src/AssimpLoader.cpp
    src/AssimpMaterials.cpp
    include/BlenderExport.h
    src/BlenderExport.cpp
    src/Renderer.cpp
    include/GltfDraco.h
    src/GltfDraco.cpp
    include/Picking.h
    src/Picking.cpp
    src/EnvironmentFilter.cpp
    src/Accumulator.cpp
    src/ViewportItem.cpp
    src/ViewerController.cpp
    ${CMAKE_SOURCE_DIR}/third_party/ufbx.c
)

target_compile_definitions(pv_engine PUBLIC PV_HAS_UFBX=1)

target_include_directories(pv_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/scripts/Rust/include
    ${CMAKE_SOURCE_DIR}/third_party
)
target_include_directories(pv_engine PRIVATE
    ${CMAKE_SOURCE_DIR}/third_party/draco/src
    ${CMAKE_BINARY_DIR} # draco/draco_features.h is generated here
)

target_link_libraries(pv_engine PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::OpenGL
    Qt6::Concurrent
    pv_core
    draco::draco
    assimp::assimp
)

target_compile_features(pv_engine PUBLIC cxx_std_17)
