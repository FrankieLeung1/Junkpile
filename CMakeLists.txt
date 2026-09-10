cmake_minimum_required(VERSION 3.20)
project(Junkpile C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compiler options for modern GCC/Clang on legacy C++ codebase
add_compile_options(
    $<$<COMPILE_LANGUAGE:CXX>:-fpermissive>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-template-body>
    $<$<COMPILE_LANGUAGE:CXX>:-Wno-invalid-offsetof>
)

# Output binaries directly to Bin/ as expected by runtime resource resolution
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/Bin")

# Dependencies
find_package(Threads REQUIRED)
find_package(Vulkan REQUIRED)
find_package(glfw3 REQUIRED)
find_package(Bullet REQUIRED)
find_package(Python3 COMPONENTS Development.Embed REQUIRED)
find_package(X11 REQUIRED)

# ---------------------------------------------------------
# External vendored libraries
# ---------------------------------------------------------
set(EXTERNAL_SOURCES
    # Fossilize
    External/Fossilize/fossilize.cpp
    External/Fossilize/fossilize_application_filter.cpp
    External/Fossilize/fossilize_db.cpp
    External/Fossilize/fossilize_external_replayer.cpp
    External/Fossilize/miniz/miniz.c
    External/Fossilize/path.cpp
    External/Fossilize/varint.cpp

    # ImGui Color Text Edit
    External/ImGuiColorTextEdit/TextEditor.cpp

    # ImGui core & addons
    External/imgui/addons/imguidatechooser/imguidatechooser.cpp
    External/imgui/addons/imguinodegrapheditor/imguinodegrapheditor.cpp
    External/imgui/imgui.cpp
    External/imgui/imgui_demo.cpp
    External/imgui/imgui_draw.cpp
    External/imgui/imgui_tables.cpp
    External/imgui/imgui_widgets.cpp
    External/imgui/misc/cpp/imgui_stdlib.cpp

    # ImPlot
    External/implot/implot.cpp
    External/implot/implot_demo.cpp
    External/implot/implot_items.cpp

    # LodePNG
    External/lodepng/lodepng.cpp

    # Lua 5.3 (excluding lua.c and luac.c)
    External/lua/src/lapi.c
    External/lua/src/lauxlib.c
    External/lua/src/lbaselib.c
    External/lua/src/lbitlib.c
    External/lua/src/lcode.c
    External/lua/src/lcorolib.c
    External/lua/src/lctype.c
    External/lua/src/ldblib.c
    External/lua/src/ldebug.c
    External/lua/src/ldo.c
    External/lua/src/ldump.c
    External/lua/src/lfunc.c
    External/lua/src/lgc.c
    External/lua/src/linit.c
    External/lua/src/liolib.c
    External/lua/src/llex.c
    External/lua/src/lmathlib.c
    External/lua/src/lmem.c
    External/lua/src/loadlib.c
    External/lua/src/lobject.c
    External/lua/src/lopcodes.c
    External/lua/src/loslib.c
    External/lua/src/lparser.c
    External/lua/src/lstate.c
    External/lua/src/lstring.c
    External/lua/src/lstrlib.c
    External/lua/src/ltable.c
    External/lua/src/ltablib.c
    External/lua/src/ltm.c
    External/lua/src/lundump.c
    External/lua/src/lutf8lib.c
    External/lua/src/lvm.c
    External/lua/src/lzio.c

    # OpenFBX
    External/openfbx/ofbx.cpp

    # QR Code
    External/QR-Code-generator/cpp/QrCode.cpp

    # Screen Capture Lite (Linux)
    External/screen_capture_lite/src/SCCommon.cpp
    External/screen_capture_lite/src/ScreenCapture.cpp
    External/screen_capture_lite/src/ThreadManager.cpp
    External/screen_capture_lite/src/linux/GetMonitors.cpp
    External/screen_capture_lite/src/linux/GetWindows.cpp
    External/screen_capture_lite/src/linux/ThreadRunner.cpp
    External/screen_capture_lite/src/linux/X11FrameProcessor.cpp
    External/screen_capture_lite/src/linux/X11MouseProcessor.cpp

    # Simple File Watcher (Linux)
    External/simplefilewatcher/source/FileWatcher.cpp
    External/simplefilewatcher/source/FileWatcherLinux.cpp

    # xxHash
    External/xxHash/xxhash.c
)

add_library(external_libs STATIC ${EXTERNAL_SOURCES})

target_include_directories(external_libs PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/External
    ${CMAKE_CURRENT_SOURCE_DIR}/External/Fossilize
    ${CMAKE_CURRENT_SOURCE_DIR}/External/Fossilize/miniz
    ${CMAKE_CURRENT_SOURCE_DIR}/External/lua/src
    ${CMAKE_CURRENT_SOURCE_DIR}/External/openfbx
    ${CMAKE_CURRENT_SOURCE_DIR}/External/QR-Code-generator/cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/External/screen_capture_lite/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/screen_capture_lite/include/linux
    ${CMAKE_CURRENT_SOURCE_DIR}/External/screen_capture_lite/src/linux
    ${CMAKE_CURRENT_SOURCE_DIR}/External/simplefilewatcher/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/xxHash
    ${CMAKE_CURRENT_SOURCE_DIR}/External/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/External/implot
    ${CMAKE_CURRENT_SOURCE_DIR}/External/ImGuiColorTextEdit
    ${CMAKE_CURRENT_SOURCE_DIR}/External/lodepng
    ${X11_INCLUDE_DIR}
)

target_link_libraries(external_libs PUBLIC
    ${X11_LIBRARIES}
    ${X11_Xext_LIB}
    ${X11_Xinerama_LIB}
    ${X11_Xfixes_LIB}
    Threads::Threads
    ${CMAKE_DL_LIBS}
)

# ---------------------------------------------------------
# Junkpile Engine executable
# ---------------------------------------------------------
set(ENGINE_SOURCES
    Src/ECS/ComponentManager.cpp
    Src/ECS/System.cpp
    Src/Exec/main.cpp
    Src/Exec/stdafx.cpp
    Src/Files/File.cpp
    Src/Files/FileManager.cpp
    Src/Framework/Framework.cpp
    Src/Framework/VulkanFramework.cpp
    Src/Game/Game.cpp
    Src/Game/TicTacToe.cpp
    Src/Generators/Generator.cpp
    Src/Generators/TextureGenerator.cpp
    Src/imgui/AssetBrowser.cpp
    Src/imgui/ImGuiManager.cpp
    Src/imgui/imgui_impl_glfw.cpp
    Src/imgui/imgui_impl_vulkan.cpp
    Src/imgui/Widgets.cpp
    Src/LuaHelpers.cpp
    Src/Managers/DebugManager.cpp
    Src/Managers/EventManager.cpp
    Src/Managers/InputManager.cpp
    Src/Managers/TestManager.cpp
    Src/Managers/TimeManager.cpp
    Src/Meta/LuaRegisterer.cpp
    Src/Meta/Meta.cpp
    Src/Meta/NewMeta.cpp
    Src/Meta/Serializer.cpp
    Src/Misc/CallStack.cpp
    Src/Misc/Misc.cpp
    Src/Misc/ResizableMemoryPool.cpp
    Src/Misc/StringView.cpp
    Src/Misc/WebServer.cpp
    Src/Misc/WindowRecorder.cpp
    Src/Models/ModelManager.cpp
    Src/Models/ModelSystem.cpp
    Src/Physics/PhysicsSystem.cpp
    Src/Rendering/Buffer.cpp
    Src/Rendering/Depot.cpp
    Src/Rendering/Pipeline.cpp
    Src/Rendering/RenderingDevice.cpp
    Src/Rendering/RenderTarget.cpp
    Src/Rendering/Sampler.cpp
    Src/Rendering/Shader.cpp
    Src/Rendering/Texture.cpp
    Src/Rendering/TextureAtlas.cpp
    Src/Rendering/Unit.cpp
    Src/Rendering/Unit_Vulkan.cpp
    Src/Rendering/VulkanHelpers.cpp
    Src/Resources/ResourceManager.cpp
    Src/Scene/CameraSystem.cpp
    Src/Scene/SelectableSystem.cpp
    Src/Scene/TileLevel.cpp
    Src/Scene/TransformSystem.cpp
    Src/Scripts/LuaEnvironment.cpp
    Src/Scripts/Markup.cpp
    Src/Scripts/Python.cpp
    Src/Scripts/PythonRegisterer.cpp
    Src/Scripts/ScriptManager.cpp
    Src/Sprites/Sprite.cpp
    Src/Sprites/SpriteData.cpp
    Src/Sprites/SpriteManager.cpp
    Src/Sprites/SpriteSystem.cpp
    Src/Threading/ThreadPool.cpp
    Src/Tools/Analytics.cpp
    Src/Tools/GrindstoneEditor.cpp
    Src/Tools/Narrative.cpp
    Src/Tools/SpriteEditor.cpp
    Src/Tools/Standalone.cpp
    Src/Tools/SystemTray.cpp
)

add_executable(App ${ENGINE_SOURCES})

target_include_directories(App PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Src
    ${CMAKE_CURRENT_SOURCE_DIR}/Src/Exec
    ${CMAKE_CURRENT_SOURCE_DIR}/External
    ${CMAKE_CURRENT_SOURCE_DIR}/External/glfw/include
    ${BULLET_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/External/simplefilewatcher/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/VulkanMemoryAllocator/src
    ${CMAKE_CURRENT_SOURCE_DIR}/External/screen_capture_lite/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/screen_capture_lite/include/linux
    ${CMAKE_CURRENT_SOURCE_DIR}/External/screen_capture_lite/src/linux
    ${Python3_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/External/rapidjson/include
    ${CMAKE_CURRENT_SOURCE_DIR}/External/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/External/implot
    ${CMAKE_CURRENT_SOURCE_DIR}/External/Fossilize
    ${CMAKE_CURRENT_SOURCE_DIR}/External/openfbx
    ${Vulkan_INCLUDE_DIRS}
    ${X11_INCLUDE_DIR}
)
target_compile_definitions(App PRIVATE NEWMETA)
target_compile_options(App PRIVATE -Wno-noexcept-type)

target_precompile_headers(App PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_SOURCE_DIR}/Src/Exec/stdafx.h>"
)

target_link_libraries(App PRIVATE
    external_libs
    Vulkan::Vulkan
    glfw
    ${BULLET_LIBRARIES}
    Python3::Python
    ${X11_LIBRARIES}
    ${X11_Xext_LIB}
    ${X11_Xinerama_LIB}
    ${X11_Xfixes_LIB}
    Threads::Threads
    ${CMAKE_DL_LIBS}
    m
)

set_target_properties(App PROPERTIES
    OUTPUT_NAME "App"
    OUTPUT_NAME_DEBUG "App_d"
)
