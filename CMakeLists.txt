cmake_minimum_required(VERSION 3.21)
project(ColorPicker LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

option(COLORPICKER_STATIC_WINDOWS "Build a standalone Windows executable with static Qt and MinGW runtimes" OFF)
if(COLORPICKER_STATIC_WINDOWS)
    get_target_property(qt_core_type Qt6::Core TYPE)
    if(NOT WIN32 OR NOT MINGW)
        message(FATAL_ERROR "COLORPICKER_STATIC_WINDOWS requires a Windows MinGW toolchain.")
    endif()
    if(NOT qt_core_type STREQUAL "STATIC_LIBRARY" OR NOT TARGET Qt6::QWindowsIntegrationPlugin)
        message(FATAL_ERROR "Set CMAKE_PREFIX_PATH to a static Qt build with the Windows platform plugin.")
    endif()
endif()

function(configure_picker_target target)
    target_link_libraries(${target} PRIVATE Qt6::Widgets)
    qt_add_resources(${target} "${target}_icon"
        PREFIX "/icons"
        BASE assets
        FILES assets/color-picker.png
    )
    if(COLORPICKER_STATIC_WINDOWS)
        qt_import_plugins(${target} NO_DEFAULT INCLUDE Qt6::QWindowsIntegrationPlugin)
        target_compile_options(${target} PRIVATE -ffunction-sections -fdata-sections)
        target_link_options(${target} PRIVATE -static -Wl,--gc-sections -s)
    endif()
endfunction()

qt_add_executable(ColorPicker WIN32
    main.cpp
    palette_book.cpp
    settings_dialog.cpp
    desktop_integration.cpp
)

configure_picker_target(ColorPicker)

if(WIN32)
    enable_language(RC)
    target_sources(ColorPicker PRIVATE assets/color-picker.rc)
    target_include_directories(ColorPicker PRIVATE assets)
    set_source_files_properties(assets/color-picker.rc PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/color-picker.ico"
    )
endif()

option(COLORPICKER_BUILD_TESTS "Build picker regression checks" OFF)
if(COLORPICKER_BUILD_TESTS)
    enable_testing()
    qt_add_executable(PickerRegression
        tests/picker_regression.cpp palette_book.cpp settings_dialog.cpp desktop_integration.cpp
    )
    configure_picker_target(PickerRegression)
    add_test(NAME PickerRegression COMMAND PickerRegression)
endif()
