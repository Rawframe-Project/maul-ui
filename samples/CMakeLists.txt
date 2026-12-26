# The samples: programs that use Maul UI's parts
# together and check their own results, so that each is also a test,
# skipped (77) without an adapter unless MUI_RHI_REQUIRED is set, as
# Maul RHI's samples are. They need the reference renderer, the Maul
# Window glue and the text component.

# A sample's text: Liberation Sans, embedded (docs/user/licenses.md).
mui_embed_file(${PROJECT_SOURCE_DIR}/test/fonts/LiberationSans-Regular.ttf
    ${CMAKE_CURRENT_BINARY_DIR}/fonts/sans.inc s_sans)

# mui_add_sample(<name>): samples/<name>.c on the application frame and
# the harness.
function(mui_add_sample name)
    set(target sample_${name})
    add_executable(${target} ${name}.c app.c harness.c surface_color.c)
    target_link_libraries(${target} PRIVATE maul-ui maul-ui-rhi maul-ui-window)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
                                                 ${CMAKE_CURRENT_BINARY_DIR}/fonts)
    # Windowed on Linux, a sample joins the accessibility bus as a host
    # does, for a screen reader to read.
    target_compile_definitions(${target} PRIVATE SAMPLE_ATSPI=$<BOOL:${MAUL_UI_ATSPI}>)
    maul_apply_flags(${target})
    if(MSVC)
        target_compile_options(${target} PRIVATE /clang:-std=c23)
    endif()
    if(EMSCRIPTEN)
        # Waits sleep through JSPI; the runner sets MUI_RHI_REQUIRED in ENV.
        target_link_options(${target} PRIVATE -sJSPI -sEXIT_RUNTIME -sALLOW_MEMORY_GROWTH
                                              -sEXPORTED_RUNTIME_METHODS=ENV)
    endif()
    if(MAUL_UI_BUILD_TESTS)
        if(EMSCRIPTEN)
            # In headless Chrome's WebGPU, through the web runner.
            add_test(NAME ${target} COMMAND node ${PROJECT_SOURCE_DIR}/test/web_runner.cjs
                                            $<TARGET_FILE:${target}> --headless)
        else()
            add_test(NAME ${target} COMMAND ${target} --headless)
        endif()
        # A real device draws them: lavapipe under the validation layer, or
        # the browser's WebGPU.
        # hygiene: no GPU adapter locally; CI fails any skip
        set_tests_properties(${target} PROPERTIES SKIP_RETURN_CODE 77 LABELS "${target};integration"
                             FAIL_REGULAR_EXPRESSION "Validation Error")
    endif()
endfunction()

mui_add_sample(tour)
mui_add_sample(controls)
mui_add_sample(ranges)
mui_add_sample(text)
mui_add_sample(pickers)
mui_add_sample(tabs_menus)
mui_add_sample(dialogs)
mui_add_sample(collections)
mui_add_sample(color)

# The colour a window surface is configured in, from caps written by hand;
# it needs no device.
if(MAUL_UI_BUILD_TESTS)
    maul_add_test(surface_color)
    target_sources(test_surface_color PRIVATE surface_color.c)
    target_link_libraries(test_surface_color PRIVATE maul-ui-rhi maul-ui-window)
    target_include_directories(test_surface_color PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    # Frames of a window's size read back from a real device. The web's
    # samples run in a page, which this needs no second one for.
    if(NOT EMSCRIPTEN)
        maul_add_test(sample_render)
        target_sources(test_sample_render PRIVATE harness.c surface_color.c)
        target_link_libraries(test_sample_render PRIVATE maul-ui-rhi maul-ui-window)
        target_include_directories(test_sample_render PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
        # hygiene: no GPU adapter locally; CI fails any skip
        set_tests_properties(sample_render PROPERTIES SKIP_RETURN_CODE 77
                             LABELS "sample_render;integration"
                             FAIL_REGULAR_EXPRESSION "Validation Error")
    endif()
endif()
