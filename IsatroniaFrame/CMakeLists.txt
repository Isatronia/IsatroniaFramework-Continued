add_library(IsatroniaFrame STATIC
    # Source files (.cpp)
    Isatronia/Exceptions/Exception.cpp
    Isatronia/Exceptions/ImageException.cpp
    Isatronia/Exceptions/RuntimeException.cpp
    Isatronia/Framework/IFMemory.cpp
    Isatronia/Framework/Job.cpp
    Isatronia/Framework/Timer.cpp
    Isatronia/Framework/Utils.cpp
    Isatronia/I18n/I18n.cpp
    Isatronia/Memory/IFMemory.cpp
    Isatronia/Memory/IFMemory.h
    Isatronia/Memory/Slot.h
    Isatronia/Physics/AABB.cpp
    Isatronia/Physics/Destroyable.cpp
    Isatronia/Physics/Detectors.cpp
    Isatronia/Physics/IFPhysics.cpp
    Isatronia/Physics/PhysicsActor.cpp
    Isatronia/Physics/QuadTree.cpp
    Isatronia/Physics/RigidBody.cpp
    Isatronia/Platform/App.cpp
    Isatronia/Platform/FramePacer.cpp
    Isatronia/Platform/RenderingBackend.cpp
    Isatronia/Rendering/D3D12Backend.cpp
    Isatronia/Rendering/D3D12Device.cpp
    Isatronia/Rendering/D3D12Frame.cpp
    Isatronia/Rendering/D3D12Renderer.cpp
    Isatronia/Rendering/DDBackend.cpp
    Isatronia/Rendering/DDrawSurface.cpp
    Isatronia/Rendering/RenderingContext.cpp
    Isatronia/Resource/Animation.cpp
    Isatronia/Resource/AseLoader.cpp
    Isatronia/Resource/Bitmap.cpp
    Isatronia/Resource/Image.cpp
    Isatronia/Resource/ImageInfo.cpp
    Isatronia/Resource/Resource.cpp
    Isatronia/Resource/RGBInfo.cpp
    Isatronia/Resource/WICImageLoader.cpp
    Isatronia/Sprite/AseSpriteLoader.cpp
    Isatronia/Sprite/IfspriteSpriteLoader.cpp
    Isatronia/Sprite/Sprite.cpp
    Isatronia/Sprite/SpriteLoader.cpp

    # Header files (.h)
    Isatronia/Common/IsatroniaCommon.h
    Isatronia/Exceptions/Exception.h
    Isatronia/Exceptions/exceptions.h
    Isatronia/Exceptions/ImageException.h
    Isatronia/Exceptions/RuntimeException.h
    Isatronia/Framework/Coroutine.h
    Isatronia/Framework/IFMemory.h
    Isatronia/Framework/Job.h
    Isatronia/Framework/Macro.h
    Isatronia/Framework/Timer.h
    Isatronia/Framework/Utils.h
    Isatronia/I18n/I18n.h
    Isatronia/IsatroniaFramework.h
    Isatronia/Physics/AABB.h
    Isatronia/Physics/Destroyable.h
    Isatronia/Physics/Detectors.h
    Isatronia/Physics/IFPhysics.h
    Isatronia/Physics/PhysicsActor.h
    Isatronia/Physics/QuadTree.h
    Isatronia/Physics/RigidBody.h
    Isatronia/Platform/App.h
    Isatronia/Platform/FramePacer.h
    Isatronia/Platform/RenderingBackend.h
    Isatronia/Rendering/D3D12Backend.h
    Isatronia/Rendering/D3D12Device.h
    Isatronia/Rendering/D3D12Frame.h
    Isatronia/Rendering/D3D12Renderer.h
    Isatronia/Rendering/DDBackend.h
    Isatronia/Rendering/DDrawSurface.h
    Isatronia/Rendering/Effects/Crossfade/CrossfadePixel.h
    Isatronia/Rendering/IRenderBackend.h
    Isatronia/Rendering/IRenderingContext.h
    Isatronia/Rendering/RenderingContext.h
    Isatronia/Rendering/RenderTypes.h
    Isatronia/Resource/Animation.h
    Isatronia/Resource/AseLoader.h
    Isatronia/Resource/BitMap.h
    Isatronia/Resource/Image.h
    Isatronia/Resource/ImageInfo.h
    Isatronia/Resource/Resource.h
    Isatronia/Resource/ResourceFactory.h
    Isatronia/Resource/RGBInfo.h
    Isatronia/Resource/BitmapFactory.h
    Isatronia/Resource/ImageDecode.h
    Isatronia/Resource/LegacyImageLoader.h
    Isatronia/Resource/WICImageFactory.h
    Isatronia/Resource/WICImageLoader.h
    Isatronia/Sprite/AseSpriteLoader.h
    Isatronia/Sprite/IfspriteSpriteLoader.h
    Isatronia/Sprite/Sprite.h
    Isatronia/Sprite/SpriteLoader.h
)

target_compile_features(IsatroniaFrame PUBLIC cxx_std_20)

target_compile_definitions(IsatroniaFrame PUBLIC UNICODE _UNICODE)
if(BUILD_TESTING)
    target_compile_definitions(IsatroniaFrame PUBLIC ISATRONIA_TEST_CREATION_TRACE)
endif()

target_compile_options(IsatroniaFrame
    PUBLIC
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /permissive->
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W3 /sdl>
)

set(_isatronia_sprite_hlsl "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Rendering/Sprite.hlsl")
set(_isatronia_generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(_isatronia_sprite_shader_header "${_isatronia_generated_dir}/SpriteShaderSource.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_isatronia_sprite_hlsl}")
file(READ "${_isatronia_sprite_hlsl}" _isatronia_sprite_hlsl_source)
string(FIND "${_isatronia_sprite_hlsl_source}" ")ISATRONIA_HLSL\"" _isatronia_delim_pos)
if(NOT _isatronia_delim_pos EQUAL -1)
    message(FATAL_ERROR "Sprite.hlsl contains raw-string delimiter ')ISATRONIA_HLSL\"'.")
endif()
set(_isatronia_sprite_shader_tmp "${_isatronia_sprite_shader_header}.tmp")
file(MAKE_DIRECTORY "${_isatronia_generated_dir}")
file(WRITE "${_isatronia_sprite_shader_tmp}"
"// Auto-generated from Isatronia/Rendering/Sprite.hlsl. Do not edit.
#pragma once

namespace Isatronia::Rendering::Shaders
{
    inline constexpr const char kSpriteHlslSource[] = R\"ISATRONIA_HLSL(
${_isatronia_sprite_hlsl_source}
)ISATRONIA_HLSL\";
}
")
configure_file("${_isatronia_sprite_shader_tmp}" "${_isatronia_sprite_shader_header}" COPYONLY)
file(REMOVE "${_isatronia_sprite_shader_tmp}")

target_include_directories(IsatroniaFrame
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Common"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Exceptions"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Framework"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/I18n"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Physics"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Platform"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Rendering"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Resource"
        "${CMAKE_CURRENT_SOURCE_DIR}/Isatronia/Sprite"
    PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_link_libraries(IsatroniaFrame
    PUBLIC
        user32
        ddraw
        dxguid
        d3d12
        dxgi
        d3dcompiler
    PRIVATE
        gdi32
        ole32
        windowscodecs
)
