add_library(IsatroniaFrame STATIC
    # Source files (.cpp) - 31 files
    Isatronia/Exceptions/Exception.cpp
    Isatronia/Exceptions/ImageException.cpp
    Isatronia/Exceptions/RuntimeException.cpp
    Isatronia/Framework/IFMemory.cpp
    Isatronia/Framework/Job.cpp
    Isatronia/Framework/Timer.cpp
    Isatronia/Framework/Utils.cpp
    Isatronia/I18n/I18n.cpp
    Isatronia/Physics/AABB.cpp
    Isatronia/Physics/Destroyable.cpp
    Isatronia/Physics/Detectors.cpp
    Isatronia/Physics/IFPhysics.cpp
    Isatronia/Physics/PhysicsActor.cpp
    Isatronia/Physics/QuadTree.cpp
    Isatronia/Physics/RigidBody.cpp
    Isatronia/Platform/App.cpp
    Isatronia/Platform/D2DApp.cpp
    Isatronia/Platform/DDApp.cpp
    Isatronia/Platform/FramePacer.cpp
    Isatronia/Platform/RenderingBackend.cpp
    Isatronia/Resource/Animation.cpp
    Isatronia/Resource/AseLoader.cpp
    Isatronia/Resource/Bitmap.cpp
    Isatronia/Resource/Image.cpp
    Isatronia/Resource/ImageInfo.cpp
    Isatronia/Resource/Resource.cpp
    Isatronia/Resource/RGBInfo.cpp
    Isatronia/Sprite/AseSpriteLoader.cpp
    Isatronia/Sprite/IfspriteSpriteLoader.cpp
    Isatronia/Sprite/Sprite.cpp
    Isatronia/Sprite/SpriteLoader.cpp

    # Header files (.h) - 39 files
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
    Isatronia/Platform/D2DApp.h
    Isatronia/Platform/DDApp.h
    Isatronia/Platform/FramePacer.h
    Isatronia/Platform/RenderingBackend.h
    Isatronia/Rendering/IRenderingContext.h
    Isatronia/Rendering/RenderTypes.h
    Isatronia/Resource/Animation.h
    Isatronia/Resource/AseLoader.h
    Isatronia/Resource/BitMap.h
    Isatronia/Resource/Image.h
    Isatronia/Resource/ImageInfo.h
    Isatronia/Resource/Resource.h
    Isatronia/Resource/ResourceFactory.h
    Isatronia/Resource/RGBInfo.h
    Isatronia/Sprite/AseSpriteLoader.h
    Isatronia/Sprite/IfspriteSpriteLoader.h
    Isatronia/Sprite/Sprite.h
    Isatronia/Sprite/SpriteLoader.h
)

target_compile_features(IsatroniaFrame PUBLIC cxx_std_20)

target_compile_definitions(IsatroniaFrame PUBLIC UNICODE _UNICODE)

target_compile_options(IsatroniaFrame
    PUBLIC
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /permissive->
    PRIVATE
        $<$<CXX_COMPILER_ID:MSVC>:/W3 /sdl>
)

target_include_directories(IsatroniaFrame PUBLIC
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
)

target_link_libraries(IsatroniaFrame
    PUBLIC
        user32
        d2d1
        dwrite
        windowscodecs
        ddraw
        dxguid
    PRIVATE
        gdi32
        ole32
)
