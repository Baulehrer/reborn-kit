# reborn_package(TARGET NAME "Pinkie Reborn" SUMMARY "..." ICONS packaging/icons LICENSES files... [DATA folder])
#
# Everything a port needs to become a package, the same for all of them. TARGET is also the name of the program. ICONS is
# a folder with icon.png (512 x 512), icon.ico and icon.icns, see packaging/make_icons.py. DATA is a folder with files the
# program reads at run time: "data" beside the program on Windows and in the build folder, share/TARGET on Linux, and
# Resources/data on macOS. The WEB_ values are for the browser, see web.cmake.
#
# "cmake --build BUILD --target package-files" writes the packages of this system to BUILD/packages.
find_package(Python3 REQUIRED COMPONENTS Interpreter)

include("${CMAKE_CURRENT_LIST_DIR}/web.cmake")

function(reborn_package target)
    if(EMSCRIPTEN)
        reborn_web(${target} ${ARGN})
        return()
    endif()
    cmake_parse_arguments(PARSE_ARGV 1 P "" "NAME;SUMMARY;ICONS;DATA;WEB_STORE" "LICENSES;WEB_ENV;WEB_FILES")
    get_filename_component(icons "${P_ICONS}" ABSOLUTE)
    set(kit "${REBORN_KIT_SOURCE}")
    set(REBORN_PACKAGE_ID "${target}")
    set(REBORN_PACKAGE_NAME "${P_NAME}")
    set(REBORN_PACKAGE_SUMMARY "${P_SUMMARY}")
    set(REBORN_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(REBORN_PACKAGE_ICONS "${icons}")
    set(made "${CMAKE_CURRENT_BINARY_DIR}/packaging")

    if(WIN32)
        configure_file("${kit}/packaging/windows.manifest.in" "${made}/${target}.manifest" @ONLY)
        configure_file("${kit}/packaging/windows.rc.in" "${made}/${target}.rc" @ONLY)
        enable_language(RC)
        target_sources(${target} PRIVATE "${made}/${target}.rc")
        set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE ON)
        set(programs .)
        set(data data)
        set(documents .)
    elseif(APPLE)
        string(REPLACE "-" "" plain "${target}")
        set_target_properties(${target} PROPERTIES MACOSX_BUNDLE ON OUTPUT_NAME "${P_NAME}"
            MACOSX_BUNDLE_BUNDLE_NAME "${P_NAME}" MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.baulehrer.${plain}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}" MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
            MACOSX_BUNDLE_ICON_FILE icon.icns)
        target_sources(${target} PRIVATE "${icons}/icon.icns")
        set_source_files_properties("${icons}/icon.icns" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        set(programs .)
        set(data "${P_NAME}.app/Contents/Resources/data")
        set(documents "${P_NAME}.app/Contents/Resources/licences")
    else()
        configure_file("${kit}/packaging/linux.desktop.in" "${made}/${target}.desktop" @ONLY)
        install(FILES "${made}/${target}.desktop" DESTINATION share/applications COMPONENT Game)
        install(FILES "${icons}/icon.png" DESTINATION share/icons/hicolor/512x512/apps RENAME ${target}.png COMPONENT Game)
        set(programs bin)
        set(data "share/${target}")
        set(documents "share/doc/${target}")
    endif()

    install(TARGETS ${target} RUNTIME DESTINATION "${programs}" COMPONENT Game BUNDLE DESTINATION "${programs}" COMPONENT Game)
    if(P_DATA)
        get_filename_component(folder "${P_DATA}" ABSOLUTE)
        install(DIRECTORY "${folder}/" DESTINATION "${data}" COMPONENT Game)
        if(APPLE)
            set(beside "$<TARGET_BUNDLE_CONTENT_DIR:${target}>/Resources/data")
        else()
            set(beside "$<TARGET_FILE_DIR:${target}>/data")
        endif()
        add_custom_command(TARGET ${target} POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_directory "${folder}" "${beside}" VERBATIM)
    endif()
    configure_file("${kit}/packaging/README.txt.in" "${made}/README.txt" @ONLY NEWLINE_STYLE CRLF)
    install(FILES "${made}/README.txt" ${P_LICENSES} DESTINATION "${documents}" COMPONENT Game)
    install(FILES "${kit}/LICENSES.txt" DESTINATION "${documents}" RENAME LICENSES-reborn-kit.txt COMPONENT Game)
    if(REBORN_SDL3_LICENSE)
        install(FILES "${REBORN_SDL3_LICENSE}" DESTINATION "${documents}" RENAME LICENSE-SDL3.txt COMPONENT Game)
    endif()

    add_custom_target(package-files
        COMMAND "${Python3_EXECUTABLE}" "${kit}/packaging/package.py" --build "${CMAKE_BINARY_DIR}" --config "$<CONFIG>" --cmake "${CMAKE_COMMAND}"
                --id "${target}" --name "${P_NAME}" --version "${PROJECT_VERSION}" --icons "${icons}"
                --system "${CMAKE_SYSTEM_NAME}" --processor "${CMAKE_SYSTEM_PROCESSOR}" --strip "${CMAKE_STRIP}" --objdump "${CMAKE_OBJDUMP}"
        DEPENDS ${target} USES_TERMINAL VERBATIM)
endfunction()
