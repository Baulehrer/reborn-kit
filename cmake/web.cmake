# The browser version: one HTML file with everything inside, made by packaging/package.py from the program below and
# packaging/web.html. Configure with "emcmake cmake". Called by reborn_package() with the same values.
#
# WEB_STORE is the folder that the browser keeps, WEB_ENV sets variables as NAME=VALUE, WEB_FILES adds files as
# file@/path. The program waits for the browser at a few places in the kit, with JavaScript Promise Integration.
function(reborn_web target)
    cmake_parse_arguments(PARSE_ARGV 1 P "" "NAME;ICONS;DATA;WEB_STORE" "LICENSES;WEB_ENV;WEB_FILES")
    set(memory 67108864)
    if(P_DATA)
        set(memory 201326592)
        get_filename_component(folder "${P_DATA}" ABSOLUTE)
        list(APPEND P_WEB_FILES "${folder}@/data")
    endif()
    foreach(file IN LISTS P_WEB_FILES)
        target_link_options(${target} PRIVATE "SHELL:--embed-file \"${file}\"")
    endforeach()
    target_link_options(${target} PRIVATE -O2 -sJSPI=1 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sGL_ENABLE_GET_PROC_ADDRESS=1
        # Functions with one caller stay as they are, or translated programs become one that is too large for the browsers.
        -sBINARYEN_EXTRA_PASSES=--one-caller-inline-max-function-size=20000
        -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=${memory} -sMAXIMUM_MEMORY=4294967296 -sSTACK_SIZE=8388608 -sEXIT_RUNTIME=1
        -sFORCE_FILESYSTEM=1 -lidbfs.js -sENVIRONMENT=web
        -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,ENV,ccall,addRunDependency,removeRunDependency)
    set_target_properties(${target} PROPERTIES SUFFIX .js)
    set(licences ${P_LICENSES} "${REBORN_KIT_SOURCE}/LICENSES.txt" "${REBORN_SDL3_LICENSE}")
    list(TRANSFORM licences PREPEND "--licence=")
    list(TRANSFORM P_WEB_ENV PREPEND "--env=")
    get_filename_component(icons "${P_ICONS}" ABSOLUTE)
    add_custom_target(package-files
        COMMAND "${Python3_EXECUTABLE}" "${REBORN_KIT_SOURCE}/packaging/package.py" --build "${CMAKE_BINARY_DIR}" --system Emscripten
                --id "${target}" --name "${P_NAME}" --version "${PROJECT_VERSION}" --icons "${icons}" --program "$<TARGET_FILE:${target}>"
                --store "${P_WEB_STORE}" ${P_WEB_ENV} ${licences}
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" DEPENDS ${target} USES_TERMINAL VERBATIM)
endfunction()
