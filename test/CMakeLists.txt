add_library(IsatroniaTestLogicSupport INTERFACE)
target_include_directories(IsatroniaTestLogicSupport INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(IsatroniaTestLogicSupport INTERFACE
    IsatroniaFrame
    windowscodecs
    ole32
)

add_library(IsatroniaTestDeviceSupport INTERFACE)
target_link_libraries(IsatroniaTestDeviceSupport INTERFACE
    IsatroniaTestLogicSupport
)

function(_isatronia_add_gtest_executable target_name support_target)
    cmake_parse_arguments(PARSE_ARGV 2 ARG "" "" "SOURCES")
    add_executable(${target_name} ${ARG_SOURCES})
    target_compile_options(${target_name} PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W3 /sdl>
    )
    target_link_libraries(${target_name} PRIVATE
        ${support_target}
        GTest::gtest_main
    )
    set_target_properties(${target_name} PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    )
endfunction()

add_subdirectory(Memory)

# Framework / Unit
_isatronia_add_gtest_executable(IsatroniaFrameworkUnitTests IsatroniaTestLogicSupport
    SOURCES
        Framework/Unit/TimerTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaFrameworkUnitTests
    MODULE Framework
    LEVEL Unit
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=false"
        "requires_gpu=false"
        "requires_filesystem=false"
        "requires_real_assets=false"
)

# Physics / Unit
_isatronia_add_gtest_executable(IsatroniaPhysicsUnitTests IsatroniaTestLogicSupport
    SOURCES
        Physics/Unit/PhysicsWorldTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaPhysicsUnitTests
    MODULE Physics
    LEVEL Unit
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=false"
        "requires_gpu=false"
        "requires_filesystem=false"
        "requires_real_assets=false"
)

# Platform / Unit
_isatronia_add_gtest_executable(IsatroniaPlatformUnitTests IsatroniaTestLogicSupport
    SOURCES
        Platform/Unit/FramePacerTests.cpp
        Platform/Unit/BackendSelectionTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaPlatformUnitTests
    MODULE Platform
    LEVEL Unit
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=false"
        "requires_gpu=false"
        "requires_filesystem=false"
        "requires_real_assets=false"
)

# Rendering / Unit
_isatronia_add_gtest_executable(IsatroniaRenderingUnitTests IsatroniaTestLogicSupport
    SOURCES
        Rendering/Unit/CrossfadePixelTests.cpp
        Rendering/Unit/DDrawAlphaTests.cpp
        Rendering/Unit/DDrawSamplingTests.cpp
        Rendering/Unit/DDrawSurfaceTests.cpp
        Rendering/Unit/RenderBackendTests.cpp
        Rendering/Unit/RenderingContextTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaRenderingUnitTests
    MODULE Rendering
    LEVEL Unit
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=false"
        "requires_gpu=false"
        "requires_filesystem=false"
        "requires_real_assets=false"
)

# Resource / Unit
_isatronia_add_gtest_executable(IsatroniaResourceUnitTests IsatroniaTestLogicSupport
    SOURCES
        Resource/Unit/AnimationTests.cpp
        Resource/Unit/ImageRevisionTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaResourceUnitTests
    MODULE Resource
    LEVEL Unit
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=false"
        "requires_gpu=false"
        "requires_filesystem=false"
        "requires_real_assets=false"
)

# Platform / Integration
_isatronia_add_gtest_executable(IsatroniaPlatformIntegrationTests IsatroniaTestDeviceSupport
    SOURCES
        Platform/Integration/AppFrameRateTests.cpp
        Platform/Integration/AppLifecycleTests.cpp
        Platform/Integration/BackendCapabilitiesTests.cpp
        Platform/Integration/D3D12LifecycleTests.cpp
        Platform/Integration/BackendFrameTimingTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaPlatformIntegrationTests
    MODULE Platform
    LEVEL Integration
    TIMEOUT 60
    ATTRIBUTES
        "requires_window=true"
        "requires_gpu=true"
        "requires_filesystem=false"
        "requires_real_assets=false"
        "backend=d3d12,ddraw"
)

# Rendering / Integration
_isatronia_add_gtest_executable(IsatroniaRenderingIntegrationTests IsatroniaTestDeviceSupport
    SOURCES
        Rendering/Integration/BackendLifetimeTests.cpp
        Rendering/Integration/BackendSamplingTests.cpp
        Rendering/Integration/CrossfadeBackendTests.cpp
        Rendering/Integration/D3D12RenderingTests.cpp
        Rendering/Integration/DDrawBlendTests.cpp
        Rendering/Integration/DDrawFormatTests.cpp
        Rendering/Integration/DDrawPresentationTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaRenderingIntegrationTests
    MODULE Rendering
    LEVEL Integration
    TIMEOUT 60
    ATTRIBUTES
        "requires_window=true"
        "requires_gpu=true"
        "requires_filesystem=false"
        "requires_real_assets=false"
        "backend=d3d12,ddraw"
)

# Resource / Integration
_isatronia_add_gtest_executable(IsatroniaResourceIntegrationTests IsatroniaTestLogicSupport
    SOURCES
        Resource/Integration/AseLoaderTests.cpp
        Resource/Integration/WicLoaderTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaResourceIntegrationTests
    MODULE Resource
    LEVEL Integration
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=false"
        "requires_gpu=false"
        "requires_filesystem=true"
        "requires_real_assets=false"
)

# Sprite / Integration
_isatronia_add_gtest_executable(IsatroniaSpriteIntegrationTests IsatroniaTestLogicSupport
    SOURCES
        Sprite/Integration/DDrawColorKeyTests.cpp
        Sprite/Integration/SpriteLoaderTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaSpriteIntegrationTests
    MODULE Sprite
    LEVEL Integration
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=false"
        "requires_gpu=false"
        "requires_filesystem=true"
        "requires_real_assets=false"
)

# Sprite / Integration with real rendering devices
_isatronia_add_gtest_executable(IsatroniaSpriteDeviceTests IsatroniaTestDeviceSupport
    SOURCES Sprite/Integration/SpriteQueueTests.cpp
)
isatronia_register_gtest_target(
    TARGET IsatroniaSpriteDeviceTests
    MODULE Sprite
    LEVEL Integration
    TIMEOUT 60
    ATTRIBUTES
        "requires_window=true"
        "requires_gpu=true"
        "requires_filesystem=true"
        "requires_real_assets=false"
        "backend=d3d12,ddraw"
)

# Demo / System (GTest real-asset & failure-path checks)
_isatronia_add_gtest_executable(IsatroniaDemoSystemTests IsatroniaTestLogicSupport
    SOURCES
        Demo/System/RealAssetSystemTests.cpp
)
add_dependencies(IsatroniaDemoSystemTests IsatroniaDemoProject)
isatronia_register_gtest_target(
    TARGET IsatroniaDemoSystemTests
    MODULE Demo
    LEVEL System
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=false"
        "requires_gpu=false"
        "requires_filesystem=true"
        "requires_real_assets=true"
        "backend=d3d12,ddraw"
)

# Demo / System (direct executable smoke launches)
isatronia_register_demo_system_test(
    ID Demo.Smoke.D3D12RealAssets
    MODULE Demo
    LEVEL System
    SUITE Smoke
    CASE D3D12RealAssets
    TARGET IsatroniaDemoProject
    ARGS "--smoke-test" "--backend=d3d12"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/IsatroniaDemoProject"
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=true"
        "requires_gpu=true"
        "requires_filesystem=true"
        "requires_real_assets=true"
        "backend=d3d12"
)

isatronia_register_demo_system_test(
    ID Demo.Smoke.DDrawRealAssets
    MODULE Demo
    LEVEL System
    SUITE Smoke
    CASE DDrawRealAssets
    TARGET IsatroniaDemoProject
    ARGS "--smoke-test" "--backend=ddraw"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/IsatroniaDemoProject"
    TIMEOUT 30
    ATTRIBUTES
        "requires_window=true"
        "requires_gpu=true"
        "requires_filesystem=true"
        "requires_real_assets=true"
        "backend=ddraw"
)
