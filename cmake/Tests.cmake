set(_isatronia_required_test_assets
    "${CMAKE_SOURCE_DIR}/rcs/chara/chara.ase"
    "${CMAKE_SOURCE_DIR}/rcs/sprites/charaSprite.ifsprite"
)

set(_isatronia_missing_test_assets "")
foreach(_asset_path IN LISTS _isatronia_required_test_assets)
    if(NOT EXISTS "${_asset_path}")
        list(APPEND _isatronia_missing_test_assets "${_asset_path}")
    endif()
endforeach()

if(_isatronia_missing_test_assets)
    string(JOIN "\n  - " _isatronia_missing_list ${_isatronia_missing_test_assets})
    message(WARNING
        "Missing test assets (/rcs/ is ignored by Git and must be provisioned locally). "
        "IsatroniaFrameTests will still be registered and will fail at runtime until these files are present:\n"
        "  - ${_isatronia_missing_list}"
    )
    unset(_isatronia_missing_list)
endif()

unset(_isatronia_missing_test_assets)
unset(_isatronia_required_test_assets)

add_test(
    NAME IsatroniaFrameTests
    COMMAND IsatroniaFrameTests
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
set_tests_properties(IsatroniaFrameTests PROPERTIES TIMEOUT 30)

add_test(
    NAME IsatroniaDemoSmokeD2D
    COMMAND IsatroniaDemoProject --smoke-test --backend=d2d
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/IsatroniaDemoProject"
)
set_tests_properties(IsatroniaDemoSmokeD2D PROPERTIES TIMEOUT 30)

add_test(
    NAME IsatroniaDemoSmokeDDraw
    COMMAND IsatroniaDemoProject --smoke-test --backend=ddraw
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/IsatroniaDemoProject"
)
set_tests_properties(IsatroniaDemoSmokeDDraw PROPERTIES TIMEOUT 30)

add_test(
    NAME IsatroniaTimingTests
    COMMAND IsatroniaTimingTests
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
set_tests_properties(IsatroniaTimingTests PROPERTIES TIMEOUT 30)

add_test(
    NAME IsatroniaDemoSmokeD3D12
    COMMAND IsatroniaDemoProject --smoke-test --backend=d3d12
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/IsatroniaDemoProject"
)
set_tests_properties(IsatroniaDemoSmokeD3D12 PROPERTIES TIMEOUT 30)

add_test(
    NAME IsatroniaBackendTests
    COMMAND IsatroniaBackendTests
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
set_tests_properties(IsatroniaBackendTests PROPERTIES TIMEOUT 60)

if(EXISTS "${CMAKE_SOURCE_DIR}/test/D3D12Parity.cpp")
    add_test(
        NAME IsatroniaD3D12Parity
        COMMAND IsatroniaD3D12Parity
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    )
    set_tests_properties(IsatroniaD3D12Parity PROPERTIES TIMEOUT 60)
endif()
