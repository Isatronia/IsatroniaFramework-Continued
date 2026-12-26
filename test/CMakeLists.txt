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
