cmake_minimum_required(VERSION 3.20)
project(reborn_kit VERSION 1.0.1 LANGUAGES CXX)

include(cmake/sdl3.cmake)
set(REBORN_KIT_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}" CACHE INTERNAL "")

set(REBORN_EMBED
    "fontRegular|assets/fonts/OpenSans-Regular.ttf" "fontSemibold|assets/fonts/OpenSans-SemiBold.ttf"
    "fontBold|assets/fonts/OpenSans-ExtraBold.ttf" "passVert|shaders/pass.vert" "canvasVert|shaders/canvas.vert"
    "canvasFrag|shaders/canvas.frag" "scaleFrag|shaders/scale.frag" "smoothFrag|shaders/smooth.frag"
    "retroFrag|shaders/retro.frag" "retroPlusFrag|shaders/retro_plus.frag" "finishFrag|shaders/finish.frag"
    "lightFrag|shaders/light.frag" "dotsFrag|shaders/dots.frag" "ambientFrag|shaders/ambient.frag" "scalefx1Frag|shaders/scalefx1.frag"
    "scalefx2Frag|shaders/scalefx2.frag" "scalefx3Frag|shaders/scalefx3.frag" "scalefx4Frag|shaders/scalefx4.frag"
    "superxbr1Frag|shaders/superxbr1.frag" "superxbr2Frag|shaders/superxbr2.frag"
    "superxbr3Frag|shaders/superxbr3.frag")
set(items "")
set(files "")
foreach(item IN LISTS REBORN_EMBED)
    string(REPLACE "|" ";" pair "${item}")
    list(GET pair 0 name)
    list(GET pair 1 file)
    list(APPEND items "${name}|${CMAKE_CURRENT_SOURCE_DIR}/${file}")
    list(APPEND files "${CMAKE_CURRENT_SOURCE_DIR}/${file}")
endforeach()
set(embedded "${CMAKE_CURRENT_BINARY_DIR}/embedded.cpp")
string(REPLACE ";" "\n" lines "${items}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/embedded.txt" CONTENT "${lines}\n" @ONLY)
add_custom_command(OUTPUT "${embedded}"
    COMMAND "${CMAKE_COMMAND}" "-DOUT=${embedded}" "-DITEMS=${CMAKE_CURRENT_BINARY_DIR}/embedded.txt" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake"
    DEPENDS ${files} cmake/embed.cmake "${CMAKE_CURRENT_BINARY_DIR}/embedded.txt" VERBATIM)

add_library(reborn_kit STATIC src/canvas.cpp src/gl.cpp src/image.cpp src/menus.cpp src/pattern.cpp src/settings.cpp
                              src/shell.cpp src/ui.cpp src/video.cpp "${embedded}")
if(EMSCRIPTEN)
    target_sources(reborn_kit PRIVATE src/web.cpp)
endif()
add_library(reborn::kit ALIAS reborn_kit)
target_compile_features(reborn_kit PUBLIC cxx_std_20)
set_target_properties(reborn_kit PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(reborn_kit PUBLIC include PRIVATE src)
target_include_directories(reborn_kit SYSTEM PRIVATE third_party/stb)
target_link_libraries(reborn_kit PUBLIC SDL3::SDL3)
if(MSVC)
    target_compile_options(reborn_kit PRIVATE /W4 /utf-8)
else()
    target_compile_options(reborn_kit PRIVATE -Wall -Wextra)
endif()

# reborn_embed(TARGET NAMESPACE name|file ...): files of a port as std::span in NAMESPACE, with #include "NAMESPACE.hpp".
set(REBORN_KIT_CMAKE "${CMAKE_CURRENT_SOURCE_DIR}/cmake" CACHE INTERNAL "")
function(reborn_embed target namespace)
    set(files "")
    set(lines "")
    foreach(item IN LISTS ARGN)
        string(REPLACE "|" ";" pair "${item}")
        list(GET pair 0 name)
        list(GET pair 1 file)
        get_filename_component(file "${file}" ABSOLUTE)
        list(APPEND files "${file}")
        string(APPEND lines "${name}|${file}\n")
    endforeach()
    set(folder "${CMAKE_CURRENT_BINARY_DIR}/embedded")
    file(CONFIGURE OUTPUT "${folder}/${namespace}.txt" CONTENT "${lines}" @ONLY)
    add_custom_command(OUTPUT "${folder}/${namespace}.cpp" "${folder}/${namespace}.hpp"
        COMMAND "${CMAKE_COMMAND}" "-DOUT=${folder}/${namespace}.cpp" "-DHEADER=${folder}/${namespace}.hpp"
                "-DNAMESPACE=${namespace}" "-DITEMS=${folder}/${namespace}.txt" -P "${REBORN_KIT_CMAKE}/embed.cmake"
        DEPENDS ${files} "${REBORN_KIT_CMAKE}/embed.cmake" "${folder}/${namespace}.txt" VERBATIM)
    target_sources(${target} PRIVATE "${folder}/${namespace}.cpp" "${folder}/${namespace}.hpp")
    target_include_directories(${target} PRIVATE "${folder}")
endfunction()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_executable(reborn_gallery tests/gallery.cpp)
    target_link_libraries(reborn_gallery PRIVATE reborn_kit)
    enable_testing()
    add_executable(reborn_checks tests/checks.cpp)
    target_link_libraries(reborn_checks PRIVATE reborn_kit)
    add_test(NAME checks COMMAND reborn_checks)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME package COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/package_check.py")
endif()
