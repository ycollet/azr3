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
