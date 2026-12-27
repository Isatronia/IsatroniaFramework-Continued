add_executable(IsatroniaFrameTests
    AseLoaderTests.cpp
)

target_compile_options(IsatroniaFrameTests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W3 /sdl>
)

target_link_libraries(IsatroniaFrameTests PRIVATE
    IsatroniaFrame
)

set_target_properties(IsatroniaFrameTests PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

add_executable(IsatroniaTimingTests
    TimingTests.cpp
)

target_compile_options(IsatroniaTimingTests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W3 /sdl>
)

target_link_libraries(IsatroniaTimingTests PRIVATE
    IsatroniaFrame
)

set_target_properties(IsatroniaTimingTests PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

add_executable(IsatroniaBackendTests
    BackendTests.cpp
)

target_compile_options(IsatroniaBackendTests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W3 /sdl>
)

target_link_libraries(IsatroniaBackendTests PRIVATE
    IsatroniaFrame
)

set_target_properties(IsatroniaBackendTests PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

add_executable(IsatroniaWicTests
    WicLoaderTests.cpp
)

target_compile_options(IsatroniaWicTests PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W3 /sdl>
)

target_link_libraries(IsatroniaWicTests PRIVATE
    IsatroniaFrame
    windowscodecs
    ole32
)

set_target_properties(IsatroniaWicTests PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
