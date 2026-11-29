# Which Maul Unicode releases a Maul Window may be built with beside Maul
# UI's (cmake/WindowUnicode.cmake). Run by CTest as "window_unicode":
#
#   cmake -P test_window_unicode.cmake

include(${CMAKE_CURRENT_LIST_DIR}/../cmake/WindowUnicode.cmake)

# Expects the check of a Window built with <window> (results version
# <window-results>, empty where it records none) beside Maul UI's 1.3.2 of
# results version 2 to pass, or to refuse with a reason matching <reason>.
function(expect window window_results reason)
    maul_ui_window_unicode_problem(problem "${window}" "${window_results}" 1.3.2 2)
    if(reason STREQUAL "")
        if(NOT problem STREQUAL "")
            message(SEND_ERROR "Window ${window} (${window_results}) refused: ${problem}")
        endif()
    elseif(NOT problem MATCHES "${reason}")
        message(SEND_ERROR "Window ${window} (${window_results}): '${problem}', expected '${reason}'")
    endif()
endfunction()

# The same release.
expect(1.3.2 "" "")
expect(1.3.2 2 "")
# An older release of the major, which ours stands in for.
expect(1.3.1 "" "")
expect(1.0.0 2 "")
# A newer one, which may call what ours lacks.
expect(1.3.3 "" "newer")
expect(1.4.0 2 "newer")
# Another major release, older or newer.
expect(0.9.0 "" "another major")
expect(2.0.0 "" "another major")
# A results version that differs, where Window records one.
expect(1.3.1 1 "results version 1 differs")
expect(1.3.2 3 "results version 3 differs")
# What is not a version.
expect("" "" "not a version")
expect(v1.3.2 "" "not a version")
