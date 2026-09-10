//#define _CRTDBG_MAP_ALLOC
//#include <stdlib.h>
//#include <crtdbg.h>
#define _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS
#define _SILENCE_EXPERIMENTAL_FILESYSTEM_DEPRECATION_WARNING
#define _SCL_SECURE_NO_WARNINGS
#define PY_SSIZE_T_CLEAN
#ifdef _WIN32
#include <corecrt.h>
#endif
#if defined(_WIN32) && defined(_DEBUG)
	#undef _DEBUG
	#include <Python.h>
	#include <structmember.h>
	#define _DEBUG
#else
	#include <Python.h>
	#include <structmember.h>
#endif

#include <algorithm>
#include <chrono>
#include <forward_list>
#include <array>
#include <cstddef>
#include <tuple>
#include <memory>
#include <vector>
#include <array>
#include <set>
#include <list>
#include <forward_list>
#include <stack>
#include <string>
#include <map>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <functional>
#include <thread>
#include <future>
#include <queue>
#include <bitset>
#include <random>
#include <stdio.h>
#include <stdlib.h>
#include <locale>
#include <utility>
#include <codecvt>
#include <sys/stat.h>
#include <time.h>
#include <csetjmp>

#ifdef _WIN32
#include <WinSock2.h>
#include <Windows.h>
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <cstring>
#include <cstdint>

typedef void* HANDLE;
typedef void* HMODULE;
typedef void* HINSTANCE;
typedef char* LPSTR;
typedef uint32_t DWORD;
typedef uint16_t WORD;
typedef uint8_t BYTE;
typedef bool BOOL;
typedef int LONG;
typedef uint32_t ULONG;
typedef int64_t LONGLONG;
typedef uint64_t ULONGLONG;
typedef void* PVOID;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef const char* LPCSTR;

#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define TRUE true
#define FALSE false

#define strcpy_s(dst, src) strcpy(dst, src)
#define sprintf_s(buf, ...) snprintf(buf, sizeof(buf), __VA_ARGS__)
#define vsnprintf_s(buf, size, fmt, args) vsnprintf(buf, size, fmt, args)
#define memcpy_s(dst, dstSize, src, count) memcpy(dst, src, count)
#define OutputDebugStringA(x)

#ifndef VK_LBUTTON
#define VK_LBUTTON 0x01
#define VK_RBUTTON 0x02
#define VK_CANCEL 0x03
#define VK_MBUTTON 0x04
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_CLEAR 0x0C
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_SELECT 0x29
#define VK_PRINT 0x2A
#define VK_EXECUTE 0x2B
#define VK_SNAPSHOT 0x2C
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_HELP 0x2F
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F3 0x72
#define VK_F4 0x73
#define VK_F5 0x74
#define VK_F6 0x75
#define VK_F7 0x76
#define VK_F8 0x77
#define VK_F9 0x78
#define VK_F10 0x79
#define VK_F11 0x7A
#define VK_F12 0x7B
#define VK_LSHIFT 0xA0
#define VK_RSHIFT 0xA1
#define VK_LCONTROL 0xA2
#define VK_RCONTROL 0xA3
#endif

#endif

#define LOGURU_WITH_STREAMS 1
#include "lua/src/lua.hpp"
#include "loguru/loguru.hpp"
#include "imgui/imgui.h"
#include "imgui/misc/cpp/imgui_stdlib.h"
#include "implot/implot.h"
#include "imgui/addons/imguidatechooser/imguidatechooser.h"
#include "imgui/addons/imguinodegrapheditor/imguinodegrapheditor.h"
#include "FileWatcher/FileWatcher.h"
#include "vk_mem_alloc.h"
#include "Fossilize/fossilize.hpp"
#include "openfbx/ofbx.h"
#include <cstdio>
#define cimg_display 0
#include "CImg.h"
#ifdef None
#undef None
#endif

#define LODEPNG_NO_COMPILE_DISK
#include "lodepng/lodepng.h"

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_LEFT_HANDED
#include "glm/glm/glm.hpp"
#include "glm/glm/ext.hpp"
#include <vulkan/vulkan.h>

#define VULKAN_HPP_ASSERT (void)
#define VULKAN_HPP_NO_EXCEPTIONS
#include <vulkan/vulkan.hpp>

#define GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include "btBulletCollisionCommon.h"
#include "btBulletDynamicsCommon.h"

#include "../Framework/VulkanFramework.h"
#include "../Managers/DebugManager.h"
#include "../Misc/Any.h"
#include "../Meta/Meta.h"
#include "../Misc/CallStack.h"

typedef VulkanFramework FrameworkClass;