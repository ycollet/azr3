cmake_minimum_required(VERSION 3.14)

# Derive version from git tags: strip "Version_" prefix, add commit count to patch number
execute_process(
    COMMAND git describe --match "Version_*"
    OUTPUT_VARIABLE _git_describe
    OUTPUT_STRIP_TRAILING_WHITESPACE
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    ERROR_QUIET
)
if(_git_describe MATCHES "^Version_([0-9]+)\\.([0-9]+)\\.([0-9]+)-([0-9]+)-g[0-9a-f]+$")
    math(EXPR _patch "${CMAKE_MATCH_3} + ${CMAKE_MATCH_4}")
    set(PACKAGE_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${_patch}")
elseif(_git_describe MATCHES "^Version_([0-9]+\\.[0-9]+\\.[0-9]+)$")
    set(PACKAGE_VERSION "${CMAKE_MATCH_1}")
else()
    set(PACKAGE_VERSION "unknown")
endif()

project(azr3-jack
    LANGUAGES CXX
    DESCRIPTION "AZR3-JACK: a tonewheel organ JACK client"
    HOMEPAGE_URL "https://ll-plugins.nongnu.org/azr3/"
)

include(GNUInstallDirs)

# Dependencies
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0)
pkg_check_modules(JACK  REQUIRED IMPORTED_TARGET jack>=0.103.0)
pkg_check_modules(LIBLO REQUIRED IMPORTED_TARGET liblo)
pkg_check_modules(LV2   REQUIRED lv2)

set(SOURCES
    azr3/main.cpp
    azr3/azr3.cpp
    azr3/azr3gui.cpp
    azr3/fx.cpp
    azr3/knob.cpp
    azr3/drawbar.cpp
    azr3/switch.cpp
    azr3/textbox.cpp
    azr3/optionparser.cpp
    azr3/voice_classes.cpp
)

add_executable(azr3 ${SOURCES})

# Require C++17 (needed by gtkmm-4.0 and its dependencies)
set_target_properties(azr3 PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

# Use -iquote so that the source root is only searched for #include "..." forms,
# not #include <...> forms.  This prevents macOS case-insensitive filesystem
# from matching the 'version' shell script when the compiler resolves <version>.
# $<COMPILE_LANGUAGE:CXX> ensures these flags are not passed to the linker.
target_compile_options(azr3 PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-iquote${CMAKE_CURRENT_SOURCE_DIR}>
    $<$<COMPILE_LANGUAGE:CXX>:-iquote${CMAKE_CURRENT_SOURCE_DIR}/azr3>
    -Wall
)

set(AZR3_DATADIR "${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/azr3-jack"
    CACHE PATH "Directory containing azr3 data files (images, presets)")
target_compile_definitions(azr3 PRIVATE
    DATADIR="${AZR3_DATADIR}"
    PACKAGE_VERSION="${PACKAGE_VERSION}"
)

target_link_libraries(azr3 PRIVATE
    PkgConfig::GTKMM
    PkgConfig::JACK
    PkgConfig::LIBLO
    pthread
)

# Force-include newjack.hpp for JACK >= 0.107 (adds MIDI port API)
pkg_check_modules(JACK_NEW jack>=0.107)
if(JACK_NEW_FOUND)
    target_compile_options(azr3 PRIVATE
        -include ${CMAKE_CURRENT_SOURCE_DIR}/azr3/newjack.hpp
    )
endif()

# Installation
install(TARGETS azr3 RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

install(FILES
    azr3/presets
    azr3/cknob.png
    azr3/minioffon.png
    azr3/onoffgreen.png
    azr3/panelfx.png
    azr3/vonoff.png
    azr3/voice.png
    azr3/num_yellow.png
    azr3/dbblack.png
    azr3/dbbrown.png
    azr3/dbwhite.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/azr3-jack
)

install(FILES azr3.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)


# ── LV2 plugin ────────────────────────────────────────────────────────────────

# Engine sources shared with the standalone app, but compiled without JACK audio
# or GTK.  The JACK MIDI API is shimmed by lv2/jack_midi_shim.hpp which is
# force-included before <jack/midiport.h> so that header's content is skipped.

set(LV2_SOURCES
    azr3/azr3.cpp
    azr3/fx.cpp
    azr3/voice_classes.cpp
    lv2/azr3_lv2.cpp
)

add_library(azr3_lv2 MODULE ${LV2_SOURCES})

set_target_properties(azr3_lv2 PROPERTIES
    OUTPUT_NAME          azr3
    PREFIX               ""
    SUFFIX               "${CMAKE_SHARED_LIBRARY_SUFFIX}"
    CXX_STANDARD         17
    CXX_STANDARD_REQUIRED ON
)

target_compile_options(azr3_lv2 PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-iquote${CMAKE_CURRENT_SOURCE_DIR}>
    $<$<COMPILE_LANGUAGE:CXX>:-iquote${CMAKE_CURRENT_SOURCE_DIR}/azr3>
    $<$<COMPILE_LANGUAGE:CXX>:-iquote${CMAKE_CURRENT_SOURCE_DIR}/lv2>
    # Force-include the JACK MIDI shim before <jack/midiport.h> is seen
    $<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/lv2/jack_midi_shim.hpp>
    -Wall
)

target_compile_definitions(azr3_lv2 PRIVATE
    DATADIR="${AZR3_DATADIR}"
    PACKAGE_VERSION="${PACKAGE_VERSION}"
)

target_include_directories(azr3_lv2 PRIVATE
    ${LV2_INCLUDE_DIRS}
    # JACK headers needed so <jack/midiport.h> resolves (content is skipped by shim guard)
    ${JACK_INCLUDE_DIRS}
)

target_link_libraries(azr3_lv2 PRIVATE pthread)

# Generate manifest.ttl and presets.ttl from the factory preset file
find_program(Python3_EXECUTABLE NAMES python3 python REQUIRED)
set(LIB_SUFFIX "${CMAKE_SHARED_LIBRARY_SUFFIX}")
add_custom_command(
    OUTPUT
        ${CMAKE_BINARY_DIR}/azr3.lv2/manifest.ttl
        ${CMAKE_BINARY_DIR}/azr3.lv2/presets.ttl
    COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_SOURCE_DIR}/lv2/gen_presets.py
        --presets    ${CMAKE_SOURCE_DIR}/azr3/presets
        --lib-suffix ${LIB_SUFFIX}
        --manifest   ${CMAKE_BINARY_DIR}/azr3.lv2/manifest.ttl
        --presets-ttl ${CMAKE_BINARY_DIR}/azr3.lv2/presets.ttl
    DEPENDS
        ${CMAKE_SOURCE_DIR}/lv2/gen_presets.py
        ${CMAKE_SOURCE_DIR}/azr3/presets
    COMMENT "Generating LV2 manifest and presets TTL"
)
add_custom_target(azr3_ttl ALL
    DEPENDS
        ${CMAKE_BINARY_DIR}/azr3.lv2/manifest.ttl
        ${CMAKE_BINARY_DIR}/azr3.lv2/presets.ttl
)

# Copy azr3.ttl into the build tree bundle directory
configure_file(
    azr3.lv2/azr3.ttl
    ${CMAKE_BINARY_DIR}/azr3.lv2/azr3.ttl
    COPYONLY
)

# After build, place the plugin binary inside the bundle directory
add_custom_command(TARGET azr3_lv2 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
        $<TARGET_FILE:azr3_lv2>
        ${CMAKE_BINARY_DIR}/azr3.lv2/$<TARGET_FILE_NAME:azr3_lv2>
    COMMENT "Copying LV2 plugin into bundle directory"
)

# Installation
install(TARGETS azr3_lv2 LIBRARY
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/lv2/azr3.lv2
)
install(FILES
    ${CMAKE_BINARY_DIR}/azr3.lv2/manifest.ttl
    ${CMAKE_BINARY_DIR}/azr3.lv2/azr3.ttl
    ${CMAKE_BINARY_DIR}/azr3.lv2/presets.ttl
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/lv2/azr3.lv2
)

# LV2 UI plugin (Gtk4UI embedding AZR3GUI)
add_library(azr3_lv2_ui MODULE
    azr3/azr3gui.cpp
    azr3/knob.cpp
    azr3/drawbar.cpp
    azr3/switch.cpp
    azr3/textbox.cpp
    lv2/azr3_lv2_ui.cpp
)
set_target_properties(azr3_lv2_ui PROPERTIES
    OUTPUT_NAME "azr3_ui"
    PREFIX ""
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)
target_compile_options(azr3_lv2_ui PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-iquote${CMAKE_CURRENT_SOURCE_DIR}>
    $<$<COMPILE_LANGUAGE:CXX>:-iquote${CMAKE_CURRENT_SOURCE_DIR}/azr3>
    -Wall
)
target_compile_definitions(azr3_lv2_ui PRIVATE
    DATADIR="${AZR3_DATADIR}"
    PACKAGE_VERSION="${PACKAGE_VERSION}"
)
target_include_directories(azr3_lv2_ui PRIVATE
    ${LV2_INCLUDE_DIRS}
    azr3
)
target_link_libraries(azr3_lv2_ui PRIVATE
    PkgConfig::GTKMM
    pthread
)
add_custom_command(TARGET azr3_lv2_ui POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
        $<TARGET_FILE:azr3_lv2_ui>
        ${CMAKE_BINARY_DIR}/azr3.lv2/$<TARGET_FILE_NAME:azr3_lv2_ui>
    COMMENT "Copying LV2 UI plugin into bundle directory"
)
install(TARGETS azr3_lv2_ui LIBRARY
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/lv2/azr3.lv2
)
