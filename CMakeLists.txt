cmake_minimum_required(VERSION 3.25)
project(u-lectern VERSION 0.1 LANGUAGES C)

# Linux, and Windows in MSYS2's UCRT64 (there libvterm and ConPTY stand in for VTE: src/platform/).
set(CMAKE_C_STANDARD 23)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
option(ULECTERN_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
set(APP_ID io.github.suacayipkisi.ulectern)

include(GNUInstallDirs)
include(CTest)
find_package(PkgConfig REQUIRED)

add_compile_options(-Wall -Wextra)
include(CheckPIESupported)
check_pie_supported(LANGUAGES C)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(CMAKE_BUILD_TYPE STREQUAL Release AND NOT WIN32)
  add_compile_options(-D_FORTIFY_SOURCE=3 -fstack-protector-strong)
  add_link_options(-Wl,-z,relro,-z,now)
endif()
if(ULECTERN_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

set(MODULES gtk4 gtksourceview-5>=5.16 json-glib-1.0 md4c libcrypto)
if(WIN32)
  list(APPEND MODULES vterm)
else()
  list(APPEND MODULES vte-2.91-gtk4 gio-unix-2.0)
endif()
pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET ${MODULES})

# What the program and the tests are compiled with.
add_library(common INTERFACE)
target_include_directories(common INTERFACE src)
target_compile_definitions(common INTERFACE ULECTERN_VERSION="${PROJECT_VERSION}")
target_link_libraries(common INTERFACE PkgConfig::DEPS m)
if(WIN32)
  target_compile_options(common INTERFACE -include platform/win32.h)
  target_compile_definitions(common INTERFACE _GNU_SOURCE __USE_MINGW_ANSI_STDIO=1)
  target_link_libraries(common INTERFACE ws2_32 shlwapi bcrypt iphlpapi dwmapi comctl32 gdi32)
endif()

# The icons, the code style and the font are inside the program.
file(GLOB ICONS RELATIVE ${CMAKE_SOURCE_DIR} CONFIGURE_DEPENDS data/icons/*.svg)
set(ICON_FILES "")
foreach(icon ${ICONS})
  get_filename_component(name ${icon} NAME_WE)
  string(APPEND ICON_FILES
         "    <file alias=\"scalable/actions/u-lectern-${name}-symbolic.svg\">${icon}</file>\n")
endforeach()
configure_file(data/resources.xml.in resources.xml @ONLY)
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)
add_custom_command(
  OUTPUT resources.c
  COMMAND ${GLIB_COMPILE_RESOURCES} --sourcedir=${CMAKE_SOURCE_DIR} --generate-source --target=resources.c
          ${CMAKE_BINARY_DIR}/resources.xml
  DEPENDS ${CMAKE_BINARY_DIR}/resources.xml ${ICONS} styles/dark-classic.xml data/InterVariable.ttf
  VERBATIM)

file(GLOB SOURCES CONFIGURE_DEPENDS src/*.c src/preview/*.c src/ui/*.c src/session/*.c src/access/*.c)
if(WIN32)
  file(GLOB PLATFORM CONFIGURE_DEPENDS src/platform/*.c)
endif()
if(WIN32) # the program's icon, manifest and version
  enable_language(RC)
  string(REPLACE "." "," RC_VERSION "${PROJECT_VERSION}.0.0.0")
  string(REGEX MATCH "^[0-9]+,[0-9]+,[0-9]+,[0-9]+" RC_VERSION "${RC_VERSION}")
  configure_file(packaging/windows/u-lectern.rc.in u-lectern.rc @ONLY)
  set_source_files_properties(${CMAKE_BINARY_DIR}/u-lectern.rc PROPERTIES OBJECT_DEPENDS
      "${CMAKE_SOURCE_DIR}/packaging/windows/u-lectern.ico;${CMAKE_SOURCE_DIR}/packaging/windows/u-lectern.manifest")
  list(APPEND PLATFORM ${CMAKE_BINARY_DIR}/u-lectern.rc)
endif()
add_executable(u-lectern WIN32 ${SOURCES} ${PLATFORM} ${CMAKE_BINARY_DIR}/resources.c)
target_link_libraries(u-lectern PRIVATE common)

# The program the hooks run: no library at all, so it starts in a millisecond.
add_executable(u-lectern-hook src/hook/hook.c)
if(WIN32)
  target_link_libraries(u-lectern-hook PRIVATE ws2_32)
endif()

# test(NAME source...): tests/test_NAME.c with the sources it needs.
function(test name)
  if(WIN32)
    list(APPEND ARGN platform/win32.c)
  endif()
  list(TRANSFORM ARGN PREPEND src/)
  add_executable(test-${name} tests/test_${name}.c ${ARGN})
  target_link_libraries(test-${name} PRIVATE common)
  target_compile_definitions(test-${name} PRIVATE ULECTERN_HOOK="$<TARGET_FILE:u-lectern-hook>")
  add_test(NAME ${name} COMMAND test-${name})
endfunction()
if(BUILD_TESTING)
  test(mathspans preview/mathspans.c)
  test(rules access/rules.c)
  test(vault access/vault.c)
  test(session session/history.c session/events.c session/library.c session/agy.c
       access/access.c access/rules.c)
  add_dependencies(test-session u-lectern-hook)
  if(NOT WIN32)
    test(access access/access.c access/rules.c access/store.c access/vault.c access/watch.c access/procs.c
         access/procs_address.c session/history.c)
  endif()
endif()

find_program(CLANG_FORMAT clang-format)
if(CLANG_FORMAT)
  file(GLOB_RECURSE FORMATTED src/*.[ch] tests/*.[ch])
  list(FILTER FORMATTED EXCLUDE REGEX "emoji_bin|entities")
  add_custom_target(format COMMAND ${CLANG_FORMAT} -i ${FORMATTED})
endif()

install(TARGETS u-lectern RUNTIME)
install(FILES LICENSE THIRD-PARTY.md data/Inter-LICENSE.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
install(FILES README.md docs/threat-model.md docs/ulog-format.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
if(WIN32)
  install(TARGETS u-lectern-hook RUNTIME)
else()
  install(TARGETS u-lectern-hook RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/u-lectern)
  install(FILES data/${APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES data/${APP_ID}.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
endif()

# cpack: an RPM, or with -G DEB a .deb, for this system's own version. packaging/linux/build.sh runs it.
set(CPACK_GENERATOR RPM)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Claude Code with its formulas drawn and its access listed")
set(CPACK_PACKAGE_DESCRIPTION "Runs Claude Code in a terminal beside its answers, laid out as Markdown
with drawn LaTeX formulas, and lists what it did, what allowed it and what it
got back. Claude Code itself is installed separately.")
set(CPACK_RPM_PACKAGE_DESCRIPTION "${CPACK_PACKAGE_DESCRIPTION}")
set(CPACK_PACKAGE_VENDOR U-Lectern)
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)
set(CPACK_RPM_PACKAGE_LICENSE "MIT AND OFL-1.1 AND BSD-3-Clause")
set(CPACK_RPM_PACKAGE_RELEASE 2)
set(CPACK_RPM_PACKAGE_OBSOLETES "ulaude < 0.2") # its name before
set(CPACK_RPM_PACKAGE_RELEASE_DIST ON)
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_AUTOREQ ON)
set(CPACK_RPM_PACKAGE_REQUIRES "hicolor-icon-theme")
set(CPACK_RPM_PACKAGE_SUGGESTS "texlive-lm-math, google-noto-sans-math-fonts")
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION /usr/share/applications /usr/share/icons /usr/share/icons/hicolor
    /usr/share/icons/hicolor/scalable /usr/share/icons/hicolor/scalable/apps /usr/share/doc /usr/libexec)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "suacayipkisi <suacayipkisi@users.noreply.github.com>")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/suacayipkisi/U-Lectern")
set(CPACK_DEBIAN_PACKAGE_SECTION devel)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS hicolor-icon-theme)
set(CPACK_DEBIAN_PACKAGE_SUGGESTS "fonts-lmodern, fonts-noto-core")
include(CPack)
