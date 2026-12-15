cmake_minimum_required(VERSION 3.22)
set(TEXRENDER_VERSION "1.0.0" CACHE STRING "TeXRender package version (X.Y.Z)")
project(TeXRender VERSION ${TEXRENDER_VERSION} LANGUAGES CXX)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(font_dir "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts")
set(font "${font_dir}/latinmodern-math.otf")
set(bundle "${font_dir}/latinmodern-math-1959.zip")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${font}" "${bundle}")
file(SHA256 "${font}" font_hash)
file(SHA256 "${bundle}" bundle_hash)
if(NOT font_hash STREQUAL "6075562b771f8b82f0c179e363389684f2dd09de30038269e2628e504bd7be0f"
   OR NOT bundle_hash STREQUAL "aaaa060b4ffc091461e875efb9498b9abfa7c7a48f38eb33882868839903a4f8")
  message(FATAL_ERROR "Unexpected Latin Modern Math resource")
endif()
file(READ "${font}" data HEX)
string(REGEX REPLACE "(..)" "0x\\1," data "${data}")
configure_file(cmake/font.cc.in font.cc @ONLY)
unset(data)

add_library(TeXRender STATIC src/parser.cc src/layout.cc src/render.cc
  "${CMAKE_CURRENT_BINARY_DIR}/font.cc")
add_library(TeXRender::TeXRender ALIAS TeXRender)
target_compile_features(TeXRender PUBLIC cxx_std_20)
target_include_directories(TeXRender PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_include_directories(TeXRender SYSTEM PRIVATE third_party)
target_compile_options(TeXRender PRIVATE -Wall -Wextra)
set_target_properties(TeXRender PROPERTIES DEBUG_POSTFIX d POSITION_INDEPENDENT_CODE ON)
add_subdirectory(cli)

include(CTest)
if(BUILD_TESTING)
  find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
  add_executable(render_tests tests/render_test.cc)
  target_include_directories(render_tests PRIVATE src)
  target_link_libraries(render_tests PRIVATE TeXRender::TeXRender)
  target_compile_options(render_tests PRIVATE -Wall -Wextra)
  add_test(NAME api COMMAND render_tests)
  add_test(NAME cli COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.py"
    "$<TARGET_FILE:texrender_cli>" "$<TARGET_FILE:render_tests>")
endif()

set(config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/TeXRender")
configure_package_config_file(cmake/TeXRenderConfig.cmake.in
  "${CMAKE_CURRENT_BINARY_DIR}/TeXRenderConfig.cmake" INSTALL_DESTINATION "${config_dir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/TeXRenderConfigVersion.cmake"
  COMPATIBILITY ExactVersion)
install(TARGETS TeXRender EXPORT TeXRenderTargets ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(TARGETS texrender_cli RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
install(FILES include/texrender/render.h DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/texrender")
install(EXPORT TeXRenderTargets NAMESPACE TeXRender:: DESTINATION "${config_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/TeXRenderConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/TeXRenderConfigVersion.cmake" DESTINATION "${config_dir}")
install(FILES LICENSE README.md third_party/stb-LICENSE "${bundle}"
  "${font_dir}/licenses/GUST-FONT-LICENSE.txt" "${font_dir}/licenses/LPPL-1.3c.txt"
  DESTINATION "${CMAKE_INSTALL_DATADIR}/TeXRender")
