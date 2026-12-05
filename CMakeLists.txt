cmake_minimum_required(VERSION 3.20)
project(Fractal VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ==============================================================================
# Fractal - audio-reactive visuals
# Copyright (c) 2026 M4thL0v3R
# ------------------------------------------------------------------------------
# Source dependencies are downloaded automatically at configure time
# (FetchContent): GLFW, GLEW, Dear ImGui (docking), PortAudio, nlohmann/json.
#
# FFmpeg (optional, video/YouTube) is picked up from third_party/ffmpeg, which
# scripts/install_dependencies.ps1 downloads. Override with -DFFMPEG_ROOT=...
# ==============================================================================

option(FRACTAL_WITH_AUDIO  "Build with PortAudio audio capture" ON)
option(FRACTAL_WITH_FFMPEG "Build with FFmpeg video/YouTube streaming (if found)" ON)
set(FFMPEG_ROOT "${CMAKE_SOURCE_DIR}/third_party/ffmpeg" CACHE PATH "FFmpeg dev package root (include/, lib/, bin/)")

# Some dependencies still declare very old cmake_minimum_required versions,
# which CMake 4.x rejects without this.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# --- GLFW (windowing / input) -------------------------------------------------
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
    URL https://github.com/glfw/glfw/archive/refs/tags/3.4.tar.gz
)

# --- GLEW (OpenGL function loader) - compiled directly from glew.c ------------
FetchContent_Declare(glew
    URL https://github.com/nigels-com/glew/releases/download/glew-2.2.0/glew-2.2.0.tgz
    SOURCE_SUBDIR do-not-add   # download only; we compile glew.c ourselves
)

# --- Dear ImGui (docking branch) - compiled directly --------------------------
FetchContent_Declare(imgui
    URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.9b-docking.tar.gz
    SOURCE_SUBDIR do-not-add
)

# --- nlohmann/json (ISF headers, project files) -------------------------------
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)

# --- stb (image loading, font rasterizing) - header only ------------------------
FetchContent_Declare(stb
    URL https://github.com/nothings/stb/archive/6b5799bae8a1fe3792691ef4b72ae26434c3e799.tar.gz
    SOURCE_SUBDIR do-not-add
)

FetchContent_MakeAvailable(glfw glew imgui json stb)

# --- Spout2 (SpoutReceiver module, Windows only) ------------------------------
option(FRACTAL_WITH_SPOUT "Build the SpoutReceiver module (Windows)" ON)
set(FRACTAL_HAS_SPOUT OFF)
if(WIN32 AND FRACTAL_WITH_SPOUT)
    FetchContent_Declare(spout2
        URL https://github.com/leadedge/Spout2/archive/refs/tags/2.007h.tar.gz
        SOURCE_SUBDIR do-not-add
    )
    FetchContent_MakeAvailable(spout2)
    file(GLOB _spout_sources ${spout2_SOURCE_DIR}/SPOUTSDK/SpoutGL/*.cpp)
    add_library(fractal_spout STATIC ${_spout_sources})
    target_include_directories(fractal_spout PUBLIC ${spout2_SOURCE_DIR}/SPOUTSDK/SpoutGL)
    target_link_libraries(fractal_spout PUBLIC opengl32 d3d11 dxgi user32 gdi32 shlwapi winmm version comctl32)
    if(MSVC)
        target_compile_options(fractal_spout PRIVATE /W0 /utf-8)
    endif()
    set(FRACTAL_HAS_SPOUT ON)
endif()

# --- PortAudio (audio capture) ------------------------------------------------
if(FRACTAL_WITH_AUDIO)
    set(PA_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(PA_BUILD_STATIC ON  CACHE BOOL "" FORCE)
    set(PA_BUILD_TESTS  OFF CACHE BOOL "" FORCE)
    set(PA_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(PA_USE_ASIO OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(portaudio
        URL https://github.com/PortAudio/portaudio/archive/refs/tags/v19.7.0.tar.gz
    )
    FetchContent_MakeAvailable(portaudio)
endif()

find_package(OpenGL REQUIRED)

add_library(fractal_glew STATIC ${glew_SOURCE_DIR}/src/glew.c)
target_include_directories(fractal_glew PUBLIC ${glew_SOURCE_DIR}/include)
target_compile_definitions(fractal_glew PUBLIC GLEW_STATIC GLEW_NO_GLU)
target_link_libraries(fractal_glew PUBLIC OpenGL::GL)

add_library(fractal_imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(fractal_imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(fractal_imgui PUBLIC glfw OpenGL::GL)

# --- FFmpeg (optional) --------------------------------------------------------
set(FRACTAL_HAS_FFMPEG OFF)
if(FRACTAL_WITH_FFMPEG)
    set(_ff_libs avformat avcodec avutil swscale avdevice)
    set(_ff_ok ON)
    set(FFMPEG_LIBRARIES "")
    foreach(_l ${_ff_libs})
        find_library(FFMPEG_${_l}_LIB NAMES ${_l} lib${_l}
            PATHS ${FFMPEG_ROOT}/lib NO_DEFAULT_PATH)
        if(FFMPEG_${_l}_LIB)
            list(APPEND FFMPEG_LIBRARIES ${FFMPEG_${_l}_LIB})
        else()
            set(_ff_ok OFF)
        endif()
    endforeach()
    if(_ff_ok AND EXISTS "${FFMPEG_ROOT}/include/libavformat/avformat.h")
        set(FRACTAL_HAS_FFMPEG ON)
        message(STATUS "FFmpeg found in ${FFMPEG_ROOT} - video/YouTube streaming enabled")
    else()
        message(STATUS "FFmpeg not found in ${FFMPEG_ROOT} - video/YouTube streaming disabled "
                       "(run scripts/install_dependencies.ps1)")
    endif()
endif()

# --- Application sources ------------------------------------------------------
set(FRACTAL_SOURCES
    src/main.cpp

    src/core/Application.cpp
    src/core/Window.cpp
    src/core/Renderer.cpp
    src/core/ShaderProgram.cpp
    src/core/ISFShaderLoader.cpp
    src/core/ModuleGraph.cpp
    src/core/ModuleFactory.cpp
    src/core/Scene.cpp
    src/core/RenderTarget.cpp
    src/core/TextureManager.cpp
    src/core/Platform.cpp
    src/core/StbImpl.cpp
    src/core/SelfTest.cpp
    src/core/Transport.cpp
    src/core/Expression.cpp
    src/core/MidiInput.cpp
    src/core/MidiOutput.cpp
    src/core/OscReceiver.cpp
    src/core/SerialPort.cpp
    src/core/SerialManager.cpp
    src/core/ShowControl.cpp
    src/core/PresetManager.cpp
    src/core/OutputWindowManager.cpp
    src/core/UndoHistory.cpp
    src/core/StageEngine.cpp
    src/core/StageOverlay.cpp
    src/core/MidiFeedback.cpp
    src/core/LanBeatSync.cpp
    src/core/DmxPatcher.cpp

    src/audio/AudioCapture.cpp
    src/audio/FFTProcessor.cpp
    src/audio/AudioAnalyzer.cpp
    src/audio/AudioTrackPlayer.cpp

    src/ui/UIManager.cpp
    src/ui/SceneEditor.cpp
    src/ui/ParameterPanel.cpp
    src/ui/PreviewWindow.cpp
    src/ui/ModuleInspector.cpp
    src/ui/ParamWidgets.cpp
    src/ui/ModMatrixPanel.cpp
    src/ui/PerformancePanel.cpp
    src/ui/HistoryPanel.cpp
    src/ui/TemplatesWindow.cpp
    src/ui/ShowControlPanel.cpp
    src/ui/PresetsPanel.cpp
    src/ui/OutputManagerPanel.cpp
    src/ui/AudioVideoIOPanel.cpp
    src/ui/EqFuncPanel.cpp
    src/ui/StagePanel.cpp
    src/ui/LightingDmxPanel.cpp

    src/modules/Module.cpp
    src/modules/ISFModule.cpp
    src/modules/GeneratorModule.cpp
    src/modules/EffectModule.cpp
    src/modules/LayerModule.cpp
    src/modules/GeometryModule.cpp
    src/modules/FractalModule.cpp
    src/modules/BasicModules.cpp
    src/modules/SceneModules.cpp
    src/modules/TransformModules.cpp
    src/modules/MediaModules.cpp
    src/modules/ShaderModules.cpp
    src/modules/TextModules.cpp
    src/modules/Geometry3DModules.cpp
    src/modules/NetworkModules.cpp
    src/modules/SpoutBridge.cpp
    src/modules/SimulationModules.cpp
    src/modules/Visual3DModules.cpp
    src/modules/InteractiveModules.cpp
    src/modules/MathVisualModules.cpp
    src/modules/StageVisualModules.cpp
)

if(FRACTAL_HAS_FFMPEG)
    list(APPEND FRACTAL_SOURCES
        src/video/VideoDecoder.cpp
        src/video/YouTubeStream.cpp
        src/video/VideoRecorder.cpp
    )
endif()

add_executable(Fractal ${FRACTAL_SOURCES})

target_include_directories(Fractal PRIVATE ${CMAKE_SOURCE_DIR}/include ${stb_SOURCE_DIR})

target_link_libraries(Fractal PRIVATE
    glfw
    fractal_glew
    fractal_imgui
    nlohmann_json::nlohmann_json
    OpenGL::GL
)

target_compile_definitions(Fractal PRIVATE FRACTAL_VERSION_STRING="${PROJECT_VERSION}")

target_compile_definitions(Fractal PRIVATE
    FRACTAL_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    FRACTAL_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    FRACTAL_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    _USE_MATH_DEFINES
)

if(WIN32)
    target_compile_definitions(Fractal PRIVATE FRACTAL_PLATFORM_WINDOWS NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(Fractal PRIVATE comdlg32 ole32 shell32 ws2_32 winmm)
elseif(APPLE)
    target_compile_definitions(Fractal PRIVATE FRACTAL_PLATFORM_MACOS)
else()
    target_compile_definitions(Fractal PRIVATE FRACTAL_PLATFORM_LINUX)
endif()

if(MSVC)
    target_compile_options(Fractal PRIVATE /W3 /utf-8 /MP)
    set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Fractal)
    set_property(TARGET Fractal PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:Fractal>")
endif()

if(FRACTAL_HAS_SPOUT)
    target_link_libraries(Fractal PRIVATE fractal_spout)
    target_compile_definitions(Fractal PRIVATE FRACTAL_HAS_SPOUT)
endif()

if(FRACTAL_WITH_AUDIO)
    target_link_libraries(Fractal PRIVATE portaudio_static)
    target_compile_definitions(Fractal PRIVATE FRACTAL_HAS_PORTAUDIO)
endif()

if(FRACTAL_HAS_FFMPEG)
    target_include_directories(Fractal PRIVATE ${FFMPEG_ROOT}/include)
    target_link_libraries(Fractal PRIVATE ${FFMPEG_LIBRARIES})
    target_compile_definitions(Fractal PRIVATE FRACTAL_HAS_FFMPEG)
    if(WIN32)
        file(GLOB _ff_dlls "${FFMPEG_ROOT}/bin/*.dll")
        add_custom_command(TARGET Fractal POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${_ff_dlls} $<TARGET_FILE_DIR:Fractal>
        )
    endif()
endif()

# --- Copy runtime data next to the executable ---------------------------------
add_custom_command(TARGET Fractal POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:Fractal>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/Modules $<TARGET_FILE_DIR:Fractal>/Modules
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/examples $<TARGET_FILE_DIR:Fractal>/examples
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/Builtin $<TARGET_FILE_DIR:Fractal>/Builtin
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/Presets $<TARGET_FILE_DIR:Fractal>/Presets
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/EULA.txt $<TARGET_FILE_DIR:Fractal>/EULA.txt
)

# --- Install ------------------------------------------------------------------
install(TARGETS Fractal RUNTIME DESTINATION bin)
install(DIRECTORY shaders/ DESTINATION bin/shaders)
install(DIRECTORY Modules/ DESTINATION bin/Modules)
install(DIRECTORY examples/ DESTINATION bin/examples)
install(DIRECTORY Builtin/ DESTINATION bin/Builtin)
install(DIRECTORY Presets/ DESTINATION bin/Presets)
install(FILES EULA.txt DESTINATION bin)
if(FRACTAL_HAS_FFMPEG AND WIN32)
    install(FILES ${_ff_dlls} DESTINATION bin)
endif()
