cmake_minimum_required(VERSION 4.2)

project(IsatroniaFrame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
if(MSVC)
    add_compile_options("$<$<CONFIG:Release>:/Gy;/Oi>")
    add_link_options("$<$<CONFIG:Release>:/OPT:REF;/OPT:ICF>")
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

include(CTest)

add_subdirectory(IsatroniaFrame)
add_subdirectory(IsatroniaDemoProject)

set_property(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" PROPERTY VS_STARTUP_PROJECT IsatroniaDemoProject)

if(BUILD_TESTING)
    include(cmake/GoogleTest.cmake)
    include(cmake/Tests.cmake)
    add_subdirectory(test)
    isatronia_write_test_manifest()
endif()
