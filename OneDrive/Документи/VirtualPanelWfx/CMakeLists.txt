cmake_minimum_required(VERSION 3.20)

project(VirtualPanelWfx VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (NOT WIN32)
    message(FATAL_ERROR "VirtualPanel WFX is a Windows Total Commander plugin.")
endif()

add_library(VirtualPanel SHARED
    src/plugin.cpp
    src/LinkEntry.cpp
    src/LinkStorage.cpp
    src/Config.cpp
    src/VirtualFileSystem.cpp
    src/PathResolver.cpp
    src/FileOperations.cpp
    src/Logger.cpp
    src/Utils.cpp
    src/dialogs/AddLinkDialog.cpp
    src/dialogs/SettingsDialog.cpp
)

target_include_directories(VirtualPanel PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/sdk
)

target_compile_definitions(VirtualPanel PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if (MSVC)
    target_compile_options(VirtualPanel PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(VirtualPanel PRIVATE -Wall -Wextra -Wpedantic)
endif()

target_link_libraries(VirtualPanel PRIVATE shell32 shlwapi user32 comdlg32 ole32)

if (CMAKE_SIZEOF_VOID_P EQUAL 8)
    set_target_properties(VirtualPanel PROPERTIES
        OUTPUT_NAME "VirtualPanel"
        SUFFIX ".wfx64"
    )
else()
    set_target_properties(VirtualPanel PROPERTIES
        OUTPUT_NAME "VirtualPanel"
        SUFFIX ".wfx"
    )
endif()

add_custom_command(TARGET VirtualPanel POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:VirtualPanel>/plugin_data/logs"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/plugin_data/config.json" "$<TARGET_FILE_DIR:VirtualPanel>/plugin_data/config.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/plugin_data/links.json" "$<TARGET_FILE_DIR:VirtualPanel>/plugin_data/links.json"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/README.md" "$<TARGET_FILE_DIR:VirtualPanel>/README.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/README.md" "$<TARGET_FILE_DIR:VirtualPanel>/README.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/sample_note.txt" "$<TARGET_FILE_DIR:VirtualPanel>/sample_note.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/protected_note.txt" "$<TARGET_FILE_DIR:VirtualPanel>/protected_note.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/docs" "$<TARGET_FILE_DIR:VirtualPanel>/docs"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/demo_files" "$<TARGET_FILE_DIR:VirtualPanel>/demo_files"
)

install(TARGETS VirtualPanel RUNTIME DESTINATION . LIBRARY DESTINATION .)
install(DIRECTORY plugin_data DESTINATION .)
install(DIRECTORY docs DESTINATION .)
install(DIRECTORY demo_files DESTINATION .)
install(FILES README.md DESTINATION . RENAME README.txt)
install(FILES README.md DESTINATION .)
install(FILES sample_note.txt protected_note.txt DESTINATION .)
