cmake_minimum_required(VERSION 3.21)
project(FlowerAlchemist LANGUAGES CXX C)

include("${CMAKE_CURRENT_SOURCE_DIR}/../../CORE/cmake/armistice_source_config.cmake")
include(CTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(FLOWER_STATIC "Build with static Qt6" OFF)

if(FLOWER_STATIC)
    armistice_select_qt(TRUE)
    set(QT_SKIP_AUTO_PLUGIN_INCLUSION TRUE)
else()
    armistice_select_qt(FALSE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets OpenGL OpenGLWidgets)
armistice_capture_qt_prefix()

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../CORE ${CMAKE_BINARY_DIR}/armistice_core)

set(FLOWER_SOURCES
    src/main.cpp
    src/alchemist_studio.cpp
    src/flower_canvas.cpp
    src/flower_builder.cpp
    src/flower_cultivar.cpp
    src/flower_math.cpp
    src/flower_pigment.cpp
    src/flower_inflorescence.cpp
)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../CORE/cmake/armistice_app_icon.cmake)
armistice_app_icon(flower FLOWER_RC)
add_executable(flower WIN32 ${FLOWER_SOURCES} ${FLOWER_RC})
qt_add_resources(flower flower_icon
    PREFIX "/flower"
    BASE "${ARMISTICE_ICO_DIR}"
    FILES "${ARMISTICE_ICO_DIR}/flower.ico"
)
qt_add_resources(flower flower_controls
    PREFIX "/flower"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets"
    FILES assets/step-up.png assets/step-down.png
)

target_include_directories(flower PRIVATE
    src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../CORE/include
)

if(FLOWER_STATIC)
    target_compile_definitions(flower PRIVATE QT_STATICPLUGIN)

    target_link_libraries(flower PRIVATE
        armistice_core
        Qt6::OpenGL Qt6::OpenGLWidgets
        opengl32 dwmapi
    )

    set_property(TARGET flower PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
    set_property(TARGET armistice_core PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
    set_property(TARGET armistice_engine PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")

    set(QTS "${ARMISTICE_QT_ROOT}")
    target_link_options(flower PRIVATE
        /WHOLEARCHIVE:${QTS}/plugins/platforms/qwindows.lib
        /WHOLEARCHIVE:${QTS}/plugins/styles/qmodernwindowsstyle.lib
        /WHOLEARCHIVE:${QTS}/plugins/imageformats/qico.lib
    )
    target_link_libraries(flower PRIVATE
        ${QTS}/plugins/platforms/qwindows.lib
        ${QTS}/plugins/styles/qmodernwindowsstyle.lib
        ${QTS}/plugins/imageformats/qico.lib
        ${QTS}/lib/Qt6BundledFreetype.lib
        ${QTS}/lib/Qt6BundledHarfbuzz.lib
        ${QTS}/lib/Qt6BundledLibpng.lib
        ${QTS}/lib/Qt6BundledZLIB.lib
        ${QTS}/lib/Qt6BundledPcre2.lib
        winspool uxtheme imm32 winmm d3d11 dxgi dxguid dwrite
        uiautomationcore shcore shlwapi setupapi d3d9 wtsapi32 mscms
    )
else()
    target_link_libraries(flower PRIVATE
        armistice_core
        Qt6::OpenGL Qt6::OpenGLWidgets
        opengl32 dwmapi
    )
endif()

target_compile_definitions(flower PRIVATE NOMINMAX)

target_compile_options(flower PRIVATE
    /Zc:__cplusplus /permissive- /W3 /utf-8 /O2 /fp:fast
)

# --- Test executable ---
option(FLOWER_BUILD_TEST "Build test harness" ${BUILD_TESTING})
if(FLOWER_BUILD_TEST)
    add_executable(flower_test
        src/test_genera.cpp
        src/flower_builder.cpp
        src/flower_cultivar.cpp
        src/flower_math.cpp
        src/flower_pigment.cpp
        src/flower_inflorescence.cpp
    )
    target_include_directories(flower_test PRIVATE
        src
        ${CMAKE_CURRENT_SOURCE_DIR}/../../CORE/include
    )
    target_link_libraries(flower_test PRIVATE
        armistice_core
        Qt6::Core Qt6::Gui Qt6::Widgets
        dwmapi
    )
    target_compile_definitions(flower_test PRIVATE NOMINMAX)
    target_compile_options(flower_test PRIVATE
        /Zc:__cplusplus /permissive- /W3 /utf-8 /O2 /fp:fast
    )
    if(FLOWER_STATIC)
        set_property(TARGET flower_test PROPERTY
                     MSVC_RUNTIME_LIBRARY "MultiThreaded")
    endif()

    add_test(NAME flower.genera
             COMMAND $<TARGET_FILE:flower_test> --no-render)
    set_tests_properties(flower.genera PROPERTIES
        TIMEOUT 120
        LABELS "product;geometry"
    )
    if(NOT FLOWER_STATIC)
        set_tests_properties(flower.genera PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_PLUGIN_PATH=${ARMISTICE_QT_ROOT}/plugins"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${ARMISTICE_QT_ROOT}/bin"
        )
    endif()
endif()
