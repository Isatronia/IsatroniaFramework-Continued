add_executable(IsatroniaDemoProject WIN32
    Code/Main.cpp
    Code/Windows/DemoApp.cpp
    Code/Windows/DemoApp.h
)

target_include_directories(IsatroniaDemoProject PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Code"
)

target_compile_options(IsatroniaDemoProject PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W3 /sdl>
)

target_link_libraries(IsatroniaDemoProject PRIVATE
    IsatroniaFrame
)

set_target_properties(IsatroniaDemoProject PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
