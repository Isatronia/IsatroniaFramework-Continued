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
