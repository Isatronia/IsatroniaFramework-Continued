set_property(GLOBAL PROPERTY ISATRONIA_TEST_MANIFEST_JSON "")
set_property(GLOBAL PROPERTY ISATRONIA_TEST_MANIFEST_COUNT 0)

function(_isatronia_json_escape out_var value)
    string(ASCII 8 _bs)
    string(ASCII 12 _ff)
    string(REPLACE "\\" "\\\\" _escaped "${value}")
    string(REPLACE "\"" "\\\"" _escaped "${_escaped}")
    string(REPLACE "${_bs}" "\\b" _escaped "${_escaped}")
    string(REPLACE "${_ff}" "\\f" _escaped "${_escaped}")
    string(REPLACE "\n" "\\n" _escaped "${_escaped}")
    string(REPLACE "\r" "\\r" _escaped "${_escaped}")
    string(REPLACE "\t" "\\t" _escaped "${_escaped}")
    set(${out_var} "${_escaped}" PARENT_SCOPE)
endfunction()

function(_isatronia_validate_timeout timeout_val caller_name)
    if(NOT "${timeout_val}" MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "${caller_name}: TIMEOUT must be a positive integer (got '${timeout_val}').")
    endif()
endfunction()

function(_isatronia_append_manifest_entry entry_json)
    get_property(_json GLOBAL PROPERTY ISATRONIA_TEST_MANIFEST_JSON)
    get_property(_count GLOBAL PROPERTY ISATRONIA_TEST_MANIFEST_COUNT)
    if(_count GREATER 0)
        string(APPEND _json ",\n")
    endif()
    string(APPEND _json "${entry_json}")
    math(EXPR _count "${_count} + 1")
    set_property(GLOBAL PROPERTY ISATRONIA_TEST_MANIFEST_JSON "${_json}")
    set_property(GLOBAL PROPERTY ISATRONIA_TEST_MANIFEST_COUNT "${_count}")
endfunction()

function(_isatronia_attributes_to_json out_var attr_list)
    set(_body "")
    set(_first TRUE)
    foreach(_attr IN LISTS attr_list)
        string(FIND "${_attr}" "=" _eq_pos)
        if(_eq_pos GREATER 0)
            string(SUBSTRING "${_attr}" 0 ${_eq_pos} _key)
            math(EXPR _val_pos "${_eq_pos} + 1")
            string(SUBSTRING "${_attr}" ${_val_pos} -1 _val)
            _isatronia_json_escape(_esc_key "${_key}")
            _isatronia_json_escape(_esc_val "${_val}")
            if(NOT _first)
                string(APPEND _body ", ")
            endif()
            set(_first FALSE)
            if(_val STREQUAL "true" OR _val STREQUAL "false")
                string(APPEND _body "\"${_esc_key}\": ${_val}")
            else()
                string(APPEND _body "\"${_esc_key}\": \"${_esc_val}\"")
            endif()
        else()
            message(FATAL_ERROR "Invalid test attribute '${_attr}'; expected key=value.")
        endif()
    endforeach()
    set(${out_var} "{${_body}}" PARENT_SCOPE)
endfunction()

function(isatronia_register_gtest_target)
    cmake_parse_arguments(PARSE_ARGV 0 ARG "" "TARGET;MODULE;LEVEL;TIMEOUT;WORKING_DIRECTORY" "ATTRIBUTES;PROPERTIES")
    if(NOT ARG_TARGET OR NOT ARG_MODULE OR NOT ARG_LEVEL OR NOT ARG_TIMEOUT)
        message(FATAL_ERROR "isatronia_register_gtest_target requires TARGET, MODULE, LEVEL, and TIMEOUT.")
    endif()
    _isatronia_validate_timeout("${ARG_TIMEOUT}" "isatronia_register_gtest_target(${ARG_TARGET})")
    if(NOT ARG_WORKING_DIRECTORY)
        set(ARG_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
    endif()

    set(_escaped_labels "${ARG_MODULE}\\;${ARG_LEVEL}")
    gtest_discover_tests(${ARG_TARGET}
        WORKING_DIRECTORY "${ARG_WORKING_DIRECTORY}"
        TEST_PREFIX "${ARG_MODULE}."
        PROPERTIES
            LABELS "${_escaped_labels}"
            TIMEOUT ${ARG_TIMEOUT}
            ${ARG_PROPERTIES}
    )

    _isatronia_attributes_to_json(_attrs_json "${ARG_ATTRIBUTES}")
    _isatronia_json_escape(_esc_target "${ARG_TARGET}")
    _isatronia_json_escape(_esc_module "${ARG_MODULE}")
    _isatronia_json_escape(_esc_level "${ARG_LEVEL}")
    _isatronia_json_escape(_esc_wd "${ARG_WORKING_DIRECTORY}")
    set(_entry "    {\"kind\": \"gtest_target\", \"target\": \"${_esc_target}\", \"module\": \"${_esc_module}\", \"level\": \"${_esc_level}\", \"timeout\": ${ARG_TIMEOUT}, \"executable\": \"$<TARGET_FILE:${ARG_TARGET}>\", \"working_directory\": \"${_esc_wd}\", \"attributes\": ${_attrs_json}}")
    _isatronia_append_manifest_entry("${_entry}")
endfunction()

function(isatronia_register_demo_system_test)
    cmake_parse_arguments(PARSE_ARGV 0 ARG "" "ID;MODULE;LEVEL;SUITE;CASE;TARGET;TIMEOUT;WORKING_DIRECTORY" "ARGS;ATTRIBUTES")
    if(NOT ARG_ID OR NOT ARG_MODULE OR NOT ARG_LEVEL OR NOT ARG_TARGET OR NOT ARG_TIMEOUT OR NOT ARG_WORKING_DIRECTORY)
        message(FATAL_ERROR "isatronia_register_demo_system_test requires ID, MODULE, LEVEL, TARGET, TIMEOUT, and WORKING_DIRECTORY.")
    endif()
    _isatronia_validate_timeout("${ARG_TIMEOUT}" "isatronia_register_demo_system_test(${ARG_ID})")
    if(NOT ARG_SUITE)
        set(ARG_SUITE "Smoke")
    endif()
    if(NOT ARG_CASE)
        set(ARG_CASE "${ARG_ID}")
    endif()

    add_test(
        NAME "${ARG_ID}"
        COMMAND ${ARG_TARGET} ${ARG_ARGS}
        WORKING_DIRECTORY "${ARG_WORKING_DIRECTORY}"
    )
    set_tests_properties("${ARG_ID}" PROPERTIES
        LABELS "${ARG_MODULE};${ARG_LEVEL}"
        TIMEOUT ${ARG_TIMEOUT}
    )

    set(_args_json "")
    set(_first TRUE)
    foreach(_arg IN LISTS ARG_ARGS)
        _isatronia_json_escape(_esc_arg "${_arg}")
        if(NOT _first)
            string(APPEND _args_json ", ")
        endif()
        set(_first FALSE)
        string(APPEND _args_json "\"${_esc_arg}\"")
    endforeach()

    _isatronia_attributes_to_json(_attrs_json "${ARG_ATTRIBUTES}")
    _isatronia_json_escape(_esc_id "${ARG_ID}")
    _isatronia_json_escape(_esc_module "${ARG_MODULE}")
    _isatronia_json_escape(_esc_level "${ARG_LEVEL}")
    _isatronia_json_escape(_esc_suite "${ARG_SUITE}")
    _isatronia_json_escape(_esc_case "${ARG_CASE}")
    _isatronia_json_escape(_esc_target "${ARG_TARGET}")
    _isatronia_json_escape(_esc_wd "${ARG_WORKING_DIRECTORY}")
    set(_entry "    {\"kind\": \"direct\", \"id\": \"${_esc_id}\", \"module\": \"${_esc_module}\", \"level\": \"${_esc_level}\", \"suite\": \"${_esc_suite}\", \"case\": \"${_esc_case}\", \"target\": \"${_esc_target}\", \"executable\": \"$<TARGET_FILE:${ARG_TARGET}>\", \"args\": [${_args_json}], \"working_directory\": \"${_esc_wd}\", \"timeout\": ${ARG_TIMEOUT}, \"attributes\": ${_attrs_json}}")
    _isatronia_append_manifest_entry("${_entry}")
endfunction()

function(isatronia_write_test_manifest)
    get_property(_json GLOBAL PROPERTY ISATRONIA_TEST_MANIFEST_JSON)
    get_property(_count GLOBAL PROPERTY ISATRONIA_TEST_MANIFEST_COUNT)
    if(_count GREATER 0)
        set(_content "{\n  \"schema_version\": 1,\n  \"config\": \"$<CONFIG>\",\n  \"entries\": [\n${_json}\n  ]\n}\n")
    else()
        set(_content "{\n  \"schema_version\": 1,\n  \"config\": \"$<CONFIG>\",\n  \"entries\": []\n}\n")
    endif()
    file(GENERATE
        OUTPUT "${CMAKE_BINARY_DIR}/test-targets-$<CONFIG>.json"
        CONTENT "${_content}"
    )
endfunction()

# Legacy registrations retained during T02; replaced by GoogleTest targets in T03.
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

add_test(
    NAME IsatroniaWicTests
    COMMAND IsatroniaWicTests
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)
set_tests_properties(IsatroniaWicTests PROPERTIES TIMEOUT 30)
