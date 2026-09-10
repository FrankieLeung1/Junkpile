#include <stdafx.h>
#include "VulkanFramework.h"
#include "../Rendering/Unit.h"

// dear imgui: standalone example application for Glfw + Vulkan
// If you are new to dear imgui, see examples/README.txt and documentation at the top of imgui.cpp.

// Important note to the reader who wish to integrate imgui_impl_vulkan.cpp/.h in their own engine/app.
// - Common ImGui_ImplVulkan_XXX functions and structures are used to interface with imgui_impl_vulkan.cpp/.h.
//   You will use those if you want to use this rendering back-end in your engine/app.
// - Helper ImGui_ImplVulkanH_XXX functions and structures are only used by this example (main.cpp) and by 
//   the back-end itself (imgui_impl_vulkan.cpp), but should PROBABLY NOT be used by your own engine/app code.
// Read comments in imgui_impl_vulkan.h.

#include "imgui/imgui.h"
#ifdef _WIN32
#include <Windows.h>
#include <WinUser.h>

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

#include "../imgui/imgui_impl_glfw.h"
#include "../imgui/imgui_impl_vulkan.h"

#include "../Managers/TimeManager.h"
#include "../Managers/InputManager.h"
#include "../Rendering/RenderingDevice.h"
#include "../Rendering/Texture.h"
#include "../Misc/Misc.h"
#include "../Managers/EventManager.h"
#include "../Rendering/RenderTarget.h"
#include "../imgui/ImGuiManager.h"

//#define IMGUI_UNLIMITED_FRAME_RATE
#ifdef _DEBUG
//#define IMGUI_VULKAN_DEBUG_REPORT
#endif

#ifdef _WIN32
// Tray Icon Declarations
const UINT NID_ICOID = 500; // icon id
const UINT NID_CBMSG = 600; // message id
static const GUID NID_GUID = { 0x4ddd3bb1, 0xa0be, 0x42d0,{ 0x8b, 0xad, 0x17, 0xd8, 0xf5, 0xc6, 0xf6, 0xb9 } }; // {4DDD3BB1-A0BE-42D0-8BAD-17D8F5C6F6B9}
#endif


static VkAllocationCallbacks*   g_Allocator = NULL;
static VkInstance               g_Instance = VK_NULL_HANDLE;
static VkPhysicalDevice         g_PhysicalDevice = VK_NULL_HANDLE;
static VkDevice                 g_Device = VK_NULL_HANDLE;
static uint32_t                 g_QueueFamily = (uint32_t)-1;
static VkQueue                  g_Queue = VK_NULL_HANDLE;
static VkDebugReportCallbackEXT g_DebugReport = VK_NULL_HANDLE;
static VkPipelineCache          g_PipelineCache = VK_NULL_HANDLE;
static VkDescriptorPool         g_DescriptorPool = VK_NULL_HANDLE;

static ImGui_ImplVulkanH_Window g_MainWindowData;
static int                      g_MinImageCount = 2;
static bool                     g_SwapChainRebuild = false;
static int                      g_SwapChainResizeWidth = 0;
static int                      g_SwapChainResizeHeight = 0;

static void check_vk_result(VkResult err)
{
	if (err == 0) return;
	LOG_F(ERROR, "VkResult %d\n", err);
	if (err < 0)
		abort();
}

#ifdef IMGUI_VULKAN_DEBUG_REPORT
static VKAPI_ATTR VkBool32 VKAPI_CALL debug_report(VkDebugReportFlagsEXT flags, VkDebugReportObjectTypeEXT objectType, uint64_t object, size_t location, int32_t messageCode, const char* pLayerPrefix, const char* pMessage, void* pUserData)
{
	(void)flags; (void)object; (void)location; (void)messageCode; (void)pUserData; (void)pLayerPrefix; // Unused arguments
	LOG_F(ERROR, "[vulkan] ObjectType: %i\nMessage: %s\n\n", objectType, pMessage);
	return VK_FALSE;
}
#endif // IMGUI_VULKAN_DEBUG_REPORT

static void glfw_error_callback(int error, const char* description)
{
	LOG_F(ERROR, "Glfw Error %d: %s\n", error, description);
}

static void glfw_resize_callback(GLFWwindow*, int w, int h)
{
	g_SwapChainRebuild = true;
	g_SwapChainResizeWidth = w;
	g_SwapChainResizeHeight = h;
}

VulkanFramework::VulkanFramework():
m_clearColour(0.45f, 0.55f, 0.6f, 1.0f),
m_windowTitle("App Window"),
m_inited(false),
m_pip(4)
{
	ResourcePtr<EventManager> events;
	events->addListener<UpdateEvent>([this](UpdateEvent*) { update(); }, 12);
	events->addListener<UpdateEvent>([this](UpdateEvent*) { render(); }, -11);
}

VulkanFramework::~VulkanFramework()
{
	VkResult err = vkDeviceWaitIdle(g_Device);
	check_vk_result(err);
	ImGui_ImplVulkan_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImPlot::DestroyContext();
	ImGui::DestroyContext();

	CleanupVulkanWindow();
	CleanupVulkan();

	glfwDestroyWindow(m_window);
	glfwTerminate();
}

void VulkanFramework::init(AppType type)
{
	CHECK_F(!m_inited);
	m_inited = true;
	initImGui(type);
}

void VulkanFramework::SetupVulkan(const char** extensions, uint32_t extensions_count)
{
	VkResult err;

	// Create Vulkan Instance
	{
		VkInstanceCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
		create_info.enabledExtensionCount = extensions_count;
		create_info.ppEnabledExtensionNames = extensions;

#ifdef IMGUI_VULKAN_DEBUG_REPORT
		// Enabling multiple validation layers grouped as LunarG standard validation
		const char* layers[] = { "VK_LAYER_LUNARG_standard_validation" };
		create_info.enabledLayerCount = 1;
		create_info.ppEnabledLayerNames = layers;

		// Enable debug report extension (we need additional storage, so we duplicate the user array to add our new extension to it)
		const char** extensions_ext = (const char**)malloc(sizeof(const char*) * (extensions_count + 1));
		memcpy(extensions_ext, extensions, extensions_count * sizeof(const char*));
		extensions_ext[extensions_count] = "VK_EXT_debug_report";
		create_info.enabledExtensionCount = extensions_count + 1;
		create_info.ppEnabledExtensionNames = extensions_ext;

		// Create Vulkan Instance
		err = vkCreateInstance(&create_info, g_Allocator, &g_Instance);
		check_vk_result(err);
		free(extensions_ext);

		// Get the function pointer (required for any extensions)
		auto vkCreateDebugReportCallbackEXT = (PFN_vkCreateDebugReportCallbackEXT)vkGetInstanceProcAddr(g_Instance, "vkCreateDebugReportCallbackEXT");
		IM_ASSERT(vkCreateDebugReportCallbackEXT != NULL);

		// Setup the debug report callback
		VkDebugReportCallbackCreateInfoEXT debug_report_ci = {};
		debug_report_ci.sType = VK_STRUCTURE_TYPE_DEBUG_REPORT_CALLBACK_CREATE_INFO_EXT;
		debug_report_ci.flags = VK_DEBUG_REPORT_ERROR_BIT_EXT | VK_DEBUG_REPORT_WARNING_BIT_EXT | VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT;
		debug_report_ci.pfnCallback = debug_report;
		debug_report_ci.pUserData = NULL;
		err = vkCreateDebugReportCallbackEXT(g_Instance, &debug_report_ci, g_Allocator, &g_DebugReport);
		check_vk_result(err);
#else
		// Create Vulkan Instance without any debug feature
		err = vkCreateInstance(&create_info, g_Allocator, &g_Instance);
		check_vk_result(err);
		IM_UNUSED(g_DebugReport);
#endif
	}

	// Select GPU
	{
		uint32_t gpu_count;
		err = vkEnumeratePhysicalDevices(g_Instance, &gpu_count, NULL);
		check_vk_result(err);
		IM_ASSERT(gpu_count > 0);

		VkPhysicalDevice* gpus = (VkPhysicalDevice*)malloc(sizeof(VkPhysicalDevice) * gpu_count);
		err = vkEnumeratePhysicalDevices(g_Instance, &gpu_count, gpus);
		check_vk_result(err);

		// If a number >1 of GPUs got reported, you should find the best fit GPU for your purpose
		// e.g. VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU if available, or with the greatest memory available, etc.
		// for sake of simplicity we'll just take the first one, assuming it has a graphics queue family.
		g_PhysicalDevice = gpus[0];
		free(gpus);
	}

	// Select graphics queue family
	{
		uint32_t count;
		vkGetPhysicalDeviceQueueFamilyProperties(g_PhysicalDevice, &count, NULL);
		VkQueueFamilyProperties* queues = (VkQueueFamilyProperties*)malloc(sizeof(VkQueueFamilyProperties) * count);
		vkGetPhysicalDeviceQueueFamilyProperties(g_PhysicalDevice, &count, queues);
		for (uint32_t i = 0; i < count; i++)
			if (queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)
			{
				g_QueueFamily = i;
				break;
			}
		free(queues);
		IM_ASSERT(g_QueueFamily != (uint32_t)-1);
	}

	// Create Logical Device (with 1 queue)
	{
		int device_extension_count = 1;
		const char* device_extensions[] = { "VK_KHR_swapchain" };
		const float queue_priority[] = { 1.0f };
		VkDeviceQueueCreateInfo queue_info[1] = {};
		queue_info[0].sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		queue_info[0].queueFamilyIndex = g_QueueFamily;
		queue_info[0].queueCount = 1;
		queue_info[0].pQueuePriorities = queue_priority;
		VkDeviceCreateInfo create_info = {};
		create_info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
		create_info.queueCreateInfoCount = sizeof(queue_info) / sizeof(queue_info[0]);
		create_info.pQueueCreateInfos = queue_info;
		create_info.enabledExtensionCount = device_extension_count;
		create_info.ppEnabledExtensionNames = device_extensions;
		err = vkCreateDevice(g_PhysicalDevice, &create_info, g_Allocator, &g_Device);
		check_vk_result(err);
		vkGetDeviceQueue(g_Device, g_QueueFamily, 0, &g_Queue);
	}

	m_device->setInstance(g_Instance);
	m_device->setPhysicalDevice(g_PhysicalDevice);
	m_device->setDevice(g_Device);
	m_device->setQueue(g_Queue);
	m_device->setPipelineCache(g_PipelineCache);
	//m_device->allocateThreadResources(std::this_thread::get_id());
	//g_DescriptorPool = m_device->getPersistentDescriptorPool();
}

#ifdef _WIN32
static LONG_PTR oldProc;
static LRESULT CALLBACK windowProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (uMsg == NID_CBMSG)
	{
		switch (LOWORD(lParam))
		{
		case WM_LBUTTONUP:
			{
				ResourcePtr<ImGuiManager> imgui;
				imgui->bringToFront();
			}
			break;
		case WM_CONTEXTMENU:
			{
				ResourcePtr<InputManager> input;
				input->setWantsTrayContext(true);
			}
			break;
		}
	}

	return CallWindowProc((WNDPROC)oldProc, hWnd, uMsg, wParam, lParam);
}
#endif

int VulkanFramework::initImGui(AppType type)
{
	// Setup GLFW window
	glfwSetErrorCallback(glfw_error_callback);	
	if (!glfwInit())
		return 1;

	int width = 1280, height = 720;
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	if (type == AppType::ImGuiOnly || type == AppType::SystemTray)
	{
		glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
		width = 1;
		height = 1;
	}
	m_window = glfwCreateWindow(width, height, m_windowTitle.c_str(), NULL, NULL);
	//if(type == AppType::MainWindow)
	//	glfwMaximizeWindow(m_window);
	m_prevScrollCallback = glfwSetScrollCallback(m_window, scrollCallback);

	// Setup Vulkan
	if (!glfwVulkanSupported())
	{
		LOG_F(FATAL, "GLFW: Vulkan Not Supported\n");
		return 1;
	}

#ifdef _WIN32
	// icon: https://www.flaticon.com/free-icon/garbage_2197789

	if (type == AppType::SystemTray)
	{
		HWND hwnd = glfwGetWin32Window(m_window);
		NOTIFYICONDATA	nid = { 0 };		// Data fields	
		nid.cbSize = sizeof(NOTIFYICONDATA);
		nid.hWnd = hwnd;
		nid.uID = NID_ICOID;
		nid.uFlags = NIF_MESSAGE | NIF_TIP | NIF_ICON;
		nid.uCallbackMessage = NID_CBMSG;
		nid.hIcon = (HICON)LoadImage(NULL, L"TrayIcon.ico", IMAGE_ICON, 0, 0, LR_LOADFROMFILE);
		lstrcpy(nid.szTip, L"Junk free");
		nid.dwState = NIS_SHAREDICON;
		nid.dwStateMask = NIS_SHAREDICON;
		//lstrcpy(nid.szInfo, L"Doublelick to maximize...");
		//nid.uTimeout = 10;
		//lstrcpy(nid.szInfoTitle, L"Shutdown v2.0");
		nid.dwInfoFlags = NIIF_INFO;
		nid.guidItem = NID_GUID;
		nid.uVersion = NOTIFYICON_VERSION_4;
		Shell_NotifyIcon(NIM_ADD, &nid);
		Shell_NotifyIcon(NIM_SETVERSION, &nid);

		CHECK_F(oldProc == NULL);
		oldProc = GetWindowLongPtr(hwnd, GWLP_WNDPROC);
		SetWindowLongPtr(hwnd, GWLP_WNDPROC, (LONG_PTR)windowProc);

		m_hasSystemTray = true;
	}

#endif

	uint32_t extensions_count = 0;
	const char** extensions = glfwGetRequiredInstanceExtensions(&extensions_count);
	SetupVulkan(extensions, extensions_count);

	// Create m_window Surface
	VkSurfaceKHR surface;
	VkResult err = glfwCreateWindowSurface(g_Instance, m_window, g_Allocator, &surface);
	check_vk_result(err);

	// Create Framebuffers
	int w, h;
	glfwGetFramebufferSize(m_window, &w, &h);
	glfwSetFramebufferSizeCallback(m_window, glfw_resize_callback);
	ImGui_ImplVulkanH_Window* wd = &g_MainWindowData;
	wd->ClearEnable = false;
	wd->MainWindow = true;
	SetupVulkanWindow(wd, surface, w, h);

	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImPlot::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;       // Enable Keyboard Controls
																//io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls
	//io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;           // Enable Docking
	io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;         // Enable Multi-Viewport / Platform Windows
	io.ConfigViewportsNoTaskBarIcon = !(type == AppType::ImGuiOnly);
	//io.ConfigViewportsNoAutoMerge = true;
	//io.ConfigViewportsNoDefaultParent = true;

	// Setup Dear ImGui style
	ImGui::StyleColorsClassic();

	// When viewports are enabled we tweak WindowRounding/WindowBg so platform windows can look identical to regular ones.
	ImGuiStyle& style = ImGui::GetStyle();
	if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		style.WindowRounding = 0.0f;
		style.Colors[ImGuiCol_WindowBg].w = 1.0f;
	}

	// Setup Platform/Renderer bindings
	ImGui_ImplGlfw_InitForVulkan(m_window, true);

	m_device->setCurrentWindow(wd);
	m_device->setCurrentFrame(0);
	m_device->allocateThreadResources(std::this_thread::get_id());
	g_DescriptorPool = m_device->getPersistentDescriptorPool();

	ImGui_ImplVulkan_InitInfo init_info = {};
	init_info.Instance = g_Instance;
	init_info.PhysicalDevice = g_PhysicalDevice;
	init_info.Device = g_Device;
	init_info.QueueFamily = g_QueueFamily;
	init_info.Queue = g_Queue;
	init_info.PipelineCache = g_PipelineCache;
	init_info.DescriptorPool = g_DescriptorPool;
	init_info.Allocator = g_Allocator;
	init_info.MinImageCount = g_MinImageCount;
	init_info.ImageCount = wd->ImageCount;
	init_info.CheckVkResultFn = check_vk_result;
	ImGui_ImplVulkan_Init(&init_info, wd->RenderPass);

	m_device->createRenderPass((vk::Format)wd->SurfaceFormat.format, wd->Frames[wd->FrameIndex].DepthStencil->getFormat());

	g_SwapChainResizeWidth = wd->Width;
	g_SwapChainResizeHeight = wd->Height;

	// Load Fonts
	// - If no fonts are loaded, dear imgui will use the default font. You can also load multiple fonts and use ImGui::PushFont()/PopFont() to select them.
	// - AddFontFromFileTTF() will return the ImFont* so you can store it if you need to select the font among multiple.
	// - If the file cannot be loaded, the function will return NULL. Please handle those errors in your application (e.g. use an assertion, or display an error and quit).
	// - The fonts will be rasterized at a given size (w/ oversampling) and stored into a texture when calling ImFontAtlas::Build()/GetTexDataAsXXXX(), which ImGui_ImplXXXX_NewFrame below will call.
	// - Read 'misc/fonts/README.txt' for more instructions and details.
	// - Remember that in C/C++ if you want to include a backslash \ in a string literal you need to write a double backslash \\ !
	//io.Fonts->AddFontDefault();
	//io.Fonts->AddFontFromFileTTF("../../misc/fonts/Roboto-Medium.ttf", 16.0f);
	//io.Fonts->AddFontFromFileTTF("../../misc/fonts/Cousine-Regular.ttf", 15.0f);
	//io.Fonts->AddFontFromFileTTF("../../misc/fonts/DroidSans.ttf", 16.0f);
	//io.Fonts->AddFontFromFileTTF("../../misc/fonts/ProggyTiny.ttf", 10.0f);
	//ImFont* font = io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\ArialUni.ttf", 18.0f, NULL, io.Fonts->GetGlyphRangesJapanese());
	//IM_ASSERT(font != NULL);

	// Upload Fonts
	{
		// Use any command queue
		VkCommandPool command_pool = wd->Frames[wd->FrameIndex].CommandPool;
		VkCommandBuffer command_buffer = wd->Frames[wd->FrameIndex].CommandBuffer;

		err = vkResetCommandPool(g_Device, command_pool, 0);
		check_vk_result(err);
		VkCommandBufferBeginInfo begin_info = {};
		begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		begin_info.flags |= VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		err = vkBeginCommandBuffer(command_buffer, &begin_info);
		check_vk_result(err);

		ImGui_ImplVulkan_CreateFontsTexture(command_buffer);

		VkSubmitInfo end_info = {};
		end_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		end_info.commandBufferCount = 1;
		end_info.pCommandBuffers = &command_buffer;
		err = vkEndCommandBuffer(command_buffer);
		check_vk_result(err);
		err = vkQueueSubmit(g_Queue, 1, &end_info, VK_NULL_HANDLE);
		check_vk_result(err);

		err = vkDeviceWaitIdle(g_Device);
		check_vk_result(err);
	}

	m_appType = type;
	return 0;
}

void VulkanFramework::newFrameImGui()
{
	// Poll and handle events (inputs, m_window resize, etc.)
	// You can read the io.WantCaptureMouse, io.WantCaptureKeyboard flags to tell if dear imgui wants to use your inputs.
	// - When io.WantCaptureMouse is true, do not dispatch mouse input data to your main application.
	// - When io.WantCaptureKeyboard is true, do not dispatch keyboard input data to your main application.
	// Generally you may always pass all inputs to dear imgui, and hide them from your application based on those two flags.
	//glfwPollEvents();

	ImGui_ImplVulkanH_Window* wd = &g_MainWindowData;
	ImGui_ImplVulkan_NewFrame();
	memcpy(&wd->ClearValue[0].color.float32[0], &m_clearColour, 4 * sizeof(float));
	ImGui_ImplGlfw_NewFrame();
}

void VulkanFramework::uploadTexture(Rendering::Texture* texture, bool waitUntilDone)
{
	VkResult err;
	ImGui_ImplVulkanH_Window* wd = &g_MainWindowData;
	VkCommandPool command_pool = wd->Frames[wd->FrameIndex].CommandPool;
	VkCommandBuffer command_buffer = wd->Frames[wd->FrameIndex].CommandBuffer;

	err = vkResetCommandPool(g_Device, command_pool, 0);
	check_vk_result(err);
	VkCommandBufferBeginInfo begin_info = {};
	begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
	begin_info.flags |= VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	err = vkBeginCommandBuffer(command_buffer, &begin_info);
	check_vk_result(err);

	texture->uploadTexture(m_device, command_buffer);

	VkSubmitInfo end_info = {};
	end_info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
	end_info.commandBufferCount = 1;
	end_info.pCommandBuffers = &command_buffer;
	err = vkEndCommandBuffer(command_buffer);
	check_vk_result(err);
	err = vkQueueSubmit(g_Queue, 1, &end_info, VK_NULL_HANDLE);
	check_vk_result(err);

	if (waitUntilDone)
	{
		err = vkDeviceWaitIdle(g_Device);
		check_vk_result(err);
	}
}

void VulkanFramework::update()
{
	if (g_SwapChainRebuild && !isMinimized())
	{
		g_SwapChainRebuild = false;
		ImGui_ImplVulkan_SetMinImageCount(g_MinImageCount);
		ImGui_ImplVulkanH_CreateWindow(g_Instance, g_PhysicalDevice, g_Device, &g_MainWindowData, g_QueueFamily, g_Allocator, g_SwapChainResizeWidth, g_SwapChainResizeHeight, g_MinImageCount);
		//m_device->createRenderPass((vk::Format)g_MainWindowData.SurfaceFormat.format, g_MainWindowData.Frames[0].DepthStencil->getFormat());
		m_device->setFrameBufferDimensions(&g_MainWindowData, { g_SwapChainResizeWidth, g_SwapChainResizeHeight });
		g_MainWindowData.FrameIndex = 0;

		std::vector<std::tuple<vk::Image, vk::ImageView, vk::Framebuffer, std::shared_ptr<Rendering::RenderTarget>>> framebuffers;
		for (uint32_t i = 0; i < g_MainWindowData.ImageCount; i++)
		{
			ImGui_ImplVulkanH_Frame* frame = &g_MainWindowData.Frames[i];
			framebuffers.push_back(std::tie(frame->Backbuffer, frame->BackbufferView, frame->Framebuffer, frame->DepthStencil));
		}
		m_device->setFrameBuffers(&g_MainWindowData, framebuffers);
	}

	glfwPollEvents();

	InputManager* inputs = ResourcePtr<InputManager>().get();
#ifdef _WIN32
	BYTE keyboardState[256];
	GetKeyboardState(keyboardState);	
	for (int i = 0; i < countof(keyboardState); ++i)
	{
		inputs->setIsDown(i, (keyboardState[i] & 0xF0) != 0);
	}
#else
	if (m_window)
	{
		inputs->setIsDown(VK_LBUTTON, glfwGetMouseButton(m_window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
		inputs->setIsDown(VK_RBUTTON, glfwGetMouseButton(m_window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS);
		inputs->setIsDown(VK_MBUTTON, glfwGetMouseButton(m_window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS);
		inputs->setIsDown(VK_CONTROL, (glfwGetKey(m_window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) || (glfwGetKey(m_window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS));
		inputs->setIsDown(VK_LSHIFT, glfwGetKey(m_window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS);
		inputs->setIsDown(VK_SHIFT, (glfwGetKey(m_window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) || (glfwGetKey(m_window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS));
		inputs->setIsDown(VK_F1, glfwGetKey(m_window, GLFW_KEY_F1) == GLFW_PRESS);
		inputs->setIsDown(VK_F2, glfwGetKey(m_window, GLFW_KEY_F2) == GLFW_PRESS);
		for (int c = 'A'; c <= 'Z'; ++c)
			inputs->setIsDown(c, glfwGetKey(m_window, c) == GLFW_PRESS);
		for (int c = '0'; c <= '9'; ++c)
			inputs->setIsDown(c, glfwGetKey(m_window, c) == GLFW_PRESS);
		inputs->setIsDown(VK_SPACE, glfwGetKey(m_window, GLFW_KEY_SPACE) == GLFW_PRESS);
		inputs->setIsDown(VK_ESCAPE, glfwGetKey(m_window, GLFW_KEY_ESCAPE) == GLFW_PRESS);
	}
#endif
	inputs->emitEvents();

	int focused = glfwGetWindowAttrib(m_window, GLFW_FOCUSED) && !ImGui::GetIO().WantTextInput;
	inputs->setHasFocus(focused != 0);

	ImGuiIO& io = ImGui::GetIO();
#ifdef _WIN32
	int posX = 0, posY = 0;
	glfwGetWindowPos(m_window, &posX, &posY);
	inputs->setCursorPos(io.MousePos.x - posX, io.MousePos.y - posY);
#else
	inputs->setCursorPos(io.MousePos.x, io.MousePos.y);
#endif
	inputs->setMouseWheel(io.MouseWheel);
	for (int i = 0; i < countof(io.MouseClicked); i++)
		inputs->setMouseData(i, io.MouseDownDuration[i] >= 0.0f, io.MouseClicked[i], io.MouseReleased[i], io.MouseDoubleClicked[i]);

	if (inputs->isDown(VK_CONTROL) && inputs->justReleased('F'))
	{
		if (glfwGetWindowMonitor(m_window) == nullptr)
		{
			// fullscreen
#if GLFW_VERSION_MAJOR >= 3 && GLFW_VERSION_MINOR >= 4
			if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
#endif
			glfwGetWindowPos(m_window, &m_winDimensions[0], &m_winDimensions[1]);
			glfwGetWindowSize(m_window, &m_winDimensions[2], &m_winDimensions[3]);

			const GLFWvidmode* mode = glfwGetVideoMode(glfwGetPrimaryMonitor());
			glfwSetWindowMonitor(m_window, glfwGetPrimaryMonitor(), 0, 0, mode->width, mode->height, mode->refreshRate);
		}
		else
		{
			// windowed
			glfwSetWindowMonitor(m_window, nullptr, m_winDimensions[0], m_winDimensions[1], m_winDimensions[2], m_winDimensions[3], 0);
		}
	}
	inputs->setWindowSize(g_SwapChainResizeWidth, g_SwapChainResizeHeight);

	if (inputs->justReleased(VK_F1) || inputs->justReleased(VK_F2))
	{
		setPip(m_pip == 4 ? 1 : 4, inputs->justReleased(VK_F1));
	}

	if (!isMinimized())
	{
		ImGui_ImplVulkanH_Window* wd = &g_MainWindowData;
		VkSemaphore image_acquired_semaphore = wd->FrameSemaphores[wd->SemaphoreIndex].ImageAcquiredSemaphore;
		VkResult err = vkAcquireNextImageKHR(g_Device, wd->Swapchain, UINT64_MAX, image_acquired_semaphore, VK_NULL_HANDLE, &wd->FrameIndex);
		check_vk_result(err);

		ImGui_ImplVulkanH_Frame* f = &wd->Frames[wd->FrameIndex];
		m_device->setCurrentWindow(wd);
		m_device->setCurrentFrame(wd->FrameIndex);
	}

	if (m_appType == AppType::ImGuiOnly)
	{
		ResourcePtr<TimeManager> time;
		if (time->getTime() > 10) // it takes a while for imgui to create viewports, give it a bit
		{
			ImGuiPlatformIO* io = &ImGui::GetPlatformIO();
			if (io->Viewports.size() < 2)
				setShouldQuit(true);
		}
	}
}

void VulkanFramework::render()
{
	ImGui_ImplVulkanH_Window* wd = &g_MainWindowData;
	ImGuiIO& io = ImGui::GetIO();

	// Rendering
	ImGui::Render();

	if (!isMinimized())
		FrameRender(wd);

	// Update and Render additional Platform Windows
	if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
	{
		ImGui::UpdatePlatformWindows();
		ImGui::RenderPlatformWindowsDefault();
	}

	if (!isMinimized())
		FramePresent(wd);
}

void VulkanFramework::setShouldQuit(bool b)
{
	glfwSetWindowShouldClose(m_window, b ? GLFW_TRUE : GLFW_FALSE);
}

bool VulkanFramework::shouldQuit() const
{
	return glfwWindowShouldClose(m_window) != 0;
}

bool VulkanFramework::isMinimized() const
{
	return !g_SwapChainResizeWidth || !g_SwapChainResizeHeight;
}

void VulkanFramework::setPip(int quad, bool disableGui)
{
	quad = std::min(quad, 4);
	ResourcePtr<ImGuiManager>()->setPipDisable(disableGui && quad < 4);

	if (m_pip == quad)
		return;

	// unpip
	if (quad > 3)
	{
		glfwSetWindowSize(m_window, m_prePIP.m_width, m_prePIP.m_height);
		glfwSetWindowPos(m_window, m_prePIP.m_x, m_prePIP.m_y);
		glfwSetWindowAttrib(m_window, GLFW_DECORATED, GLFW_TRUE);
		glfwSetWindowAttrib(m_window, GLFW_FLOATING, GLFW_FALSE);
		glfwFocusWindow(m_window);
	}
	else
	{
		if (m_pip == 4)
		{
#if GLFW_VERSION_MAJOR >= 3 && GLFW_VERSION_MINOR >= 4
			if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND)
#endif
			glfwGetWindowPos(m_window, &m_prePIP.m_x, &m_prePIP.m_y);
			glfwGetWindowSize(m_window, &m_prePIP.m_width, &m_prePIP.m_height);
		}

		const int distanceFromEdge = 20;
		const int width = 320, height = 180;

		//GLFWmonitor* monitor = glfwGetWindowMonitor(m_window);
		GLFWmonitor* monitor = glfwGetPrimaryMonitor(); // TODO: find the monitor the window is on
		int x, y, monitorWidth, monitorHeight;
		glfwGetMonitorWorkarea(monitor, &x, &y, &monitorWidth, &monitorHeight);
		switch (quad)
		{
		case 0: x += distanceFromEdge; y += distanceFromEdge; break;
		case 1: x = monitorWidth - width - distanceFromEdge; y += distanceFromEdge; break;
		case 2: x += distanceFromEdge; y = monitorHeight - height - distanceFromEdge; break;
		case 3: x = monitorWidth - width - distanceFromEdge; y = monitorHeight - height - distanceFromEdge; break;
		}

		glfwSetWindowPos(m_window, x, y);
		glfwSetWindowSize(m_window, width, height);
		glfwSetWindowAttrib(m_window, GLFW_DECORATED, GLFW_FALSE);
		glfwSetWindowAttrib(m_window, GLFW_FLOATING, GLFW_TRUE);
	}
	m_pip = quad;
}

VulkanFramework::AppType VulkanFramework::getAppType() const
{
	return m_appType;
}

ImGui_ImplVulkanH_Window* VulkanFramework::getMainWindowData() const
{
	return &g_MainWindowData;
}

GLFWwindow* VulkanFramework::getMainWindow() const
{
	return m_window;
}

const char* VulkanFramework::getWindowTitle() const
{
	return m_windowTitle.c_str();
}

std::size_t VulkanFramework::getWindowHandle() const
{
#ifdef _WIN32
	return (std::size_t)glfwGetWin32Window(m_window);
#else
	return 0;
#endif
}

void VulkanFramework::onIconify(GLFWwindow* window, bool b)
{
	/*
	glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
    glfwSetWindowAttrib(window, GLFW_FLOATING, GLFW_TRUE);
	glfwRestoreWindow(window);
	glfwSetWindowPos(window, 100, 100);
	glfwSetWindowSize(window, 320, 180);
	*/
}

glm::vec4 VulkanFramework::getDesktopRect() const
{
#ifdef _WIN32
	RECT rect;
	LOG_IF_F(ERROR, !SystemParametersInfo(SPI_GETWORKAREA, 0, &rect, 0), "SystemParametersInfo(SPI_GETWORKAREA) failed\n");

	return { (float)rect.left, (float)rect.top, (float)rect.right, (float)rect.bottom };
#else
	const GLFWvidmode* mode = glfwGetVideoMode(glfwGetPrimaryMonitor());
	if (mode)
		return { 0.0f, 0.0f, (float)mode->width, (float)mode->height };
	return { 0.0f, 0.0f, 1920.0f, 1080.0f };
#endif
}

void VulkanFramework::scrollCallback(GLFWwindow* window, double xoffset, double yoffset)
{
	ResourcePtr<InputManager>()->setMouseWheel((float)yoffset);
	ResourcePtr<VulkanFramework> vf;
	if(vf->m_prevScrollCallback)
		vf->m_prevScrollCallback(window, xoffset, yoffset);
}

// All the ImGui_ImplVulkanH_XXX structures/functions are optional helpers used by the demo. 
// Your real engine/app may not use them.
void VulkanFramework::SetupVulkanWindow(ImGui_ImplVulkanH_Window* wd, VkSurfaceKHR surface, int width, int height)
{
	wd->Surface = surface;

	// Check for WSI support
	VkBool32 res;
	vkGetPhysicalDeviceSurfaceSupportKHR(g_PhysicalDevice, g_QueueFamily, wd->Surface, &res);
	if (res != VK_TRUE)
	{
		fprintf(stderr, "Error no WSI support on physical device 0\n");
		exit(-1);
	}

	// Select Surface Format
	const VkFormat requestSurfaceImageFormat[] = { VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_B8G8R8_UNORM, VK_FORMAT_R8G8B8_UNORM };
	const VkColorSpaceKHR requestSurfaceColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR;
	wd->SurfaceFormat = ImGui_ImplVulkanH_SelectSurfaceFormat(g_PhysicalDevice, wd->Surface, requestSurfaceImageFormat, (size_t)IM_ARRAYSIZE(requestSurfaceImageFormat), requestSurfaceColorSpace);

	// Select Present Mode
#ifdef IMGUI_UNLIMITED_FRAME_RATE
	VkPresentModeKHR present_modes[] = { VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_FIFO_KHR };
#else
	VkPresentModeKHR present_modes[] = { VK_PRESENT_MODE_FIFO_KHR };
#endif

	wd->PresentMode = ImGui_ImplVulkanH_SelectPresentMode(g_PhysicalDevice, wd->Surface, &present_modes[0], IM_ARRAYSIZE(present_modes));
	//printf("[vulkan] Selected PresentMode = %d\n", wd->PresentMode);

	// Create SwapChain, RenderPass, Framebuffer, etc.
	IM_ASSERT(g_MinImageCount >= 2);
	ImGui_ImplVulkanH_CreateWindow(g_Instance, g_PhysicalDevice, g_Device, wd, g_QueueFamily, g_Allocator, width, height, g_MinImageCount);
}

void VulkanFramework::CleanupVulkan()
{
#ifdef IMGUI_VULKAN_DEBUG_REPORT
	// Remove the debug report callback
	auto vkDestroyDebugReportCallbackEXT = (PFN_vkDestroyDebugReportCallbackEXT)vkGetInstanceProcAddr(g_Instance, "vkDestroyDebugReportCallbackEXT");
	vkDestroyDebugReportCallbackEXT(g_Instance, g_DebugReport, g_Allocator);
#endif // IMGUI_VULKAN_DEBUG_REPORT

	m_device.release();
}

void VulkanFramework::CleanupVulkanWindow()
{
#ifdef _WIN32
	if (m_hasSystemTray)
	{
		NOTIFYICONDATA	nid = { 0 };		// Data fields	
		nid.cbSize = sizeof(NOTIFYICONDATA);
		nid.hWnd = glfwGetWin32Window(m_window);
		nid.uID = NID_ICOID;
		//nid.guidItem = NID_GUID;
		Shell_NotifyIcon(NIM_DELETE, &nid);
	}
#endif
	ImGui_ImplVulkanH_DestroyWindow(g_Instance, g_Device, &g_MainWindowData, g_Allocator);
}

void VulkanFramework::FrameRender(ImGui_ImplVulkanH_Window* wd)
{
	ImGuiPlatformIO& platform_io = ImGui::GetPlatformIO();
	for (int i = 0; i < platform_io.Viewports.Size; i++)
	{
		ImGuiViewport* viewport = platform_io.Viewports[i];
		if (viewport->Flags & ImGuiViewportFlags_Minimized)
			continue;

		ImGui_ImplVulkan_UploadTextures(viewport->DrawData);
	}
	

	VkResult err;
	VkSemaphore image_acquired_semaphore = wd->FrameSemaphores[wd->SemaphoreIndex].ImageAcquiredSemaphore;
	VkSemaphore render_complete_semaphore = wd->FrameSemaphores[wd->SemaphoreIndex].RenderCompleteSemaphore;

	ImGui_ImplVulkanH_Frame* fd = &wd->Frames[wd->FrameIndex];
	/*{
		err = vkWaitForFences(g_Device, 1, &fd->Fence, VK_TRUE, UINT64_MAX);    // wait indefinitely instead of periodically checking
		check_vk_result(err);

		err = vkResetFences(g_Device, 1, &fd->Fence);
		check_vk_result(err);
	}*/
	{
		err = vkResetCommandPool(g_Device, fd->CommandPool, 0);
		check_vk_result(err);
		VkCommandBufferBeginInfo info = {};
		info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		info.flags |= VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		err = vkBeginCommandBuffer(fd->CommandBuffer, &info);
		check_vk_result(err);
	}
	{
		VkRenderPassBeginInfo info = {};
		info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
		info.renderPass = wd->RenderPass;
		info.framebuffer = fd->Framebuffer;
		info.renderArea.extent.width = wd->Width;
		info.renderArea.extent.height = wd->Height;
		info.clearValueCount = wd->ClearEnable ? 2 : 0;
		info.pClearValues = wd->ClearEnable ? wd->ClearValue : nullptr;
		vkCmdBeginRenderPass(fd->CommandBuffer, &info, VK_SUBPASS_CONTENTS_INLINE);
	}

	// Record Imgui Draw Data and draw funcs into command buffer
	ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), fd->CommandBuffer);

	// Submit command buffer
	vkCmdEndRenderPass(fd->CommandBuffer);
	{
		VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		VkSubmitInfo info = {};
		info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		info.waitSemaphoreCount = 1;
		info.pWaitSemaphores = &image_acquired_semaphore;
		info.pWaitDstStageMask = &wait_stage;
		info.commandBufferCount = 1;
		info.pCommandBuffers = &fd->CommandBuffer;
		info.signalSemaphoreCount = 1;
		info.pSignalSemaphores = &render_complete_semaphore;

		err = vkEndCommandBuffer(fd->CommandBuffer);
		check_vk_result(err);
		err = vkQueueSubmit(g_Queue, 1, &info, fd->Fence);
		check_vk_result(err);
	}
}

void VulkanFramework::FramePresent(ImGui_ImplVulkanH_Window* wd)
{
	VkSemaphore render_complete_semaphore = wd->FrameSemaphores[wd->SemaphoreIndex].RenderCompleteSemaphore;
	VkPresentInfoKHR info = {};
	info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
	info.waitSemaphoreCount = 1;
	info.pWaitSemaphores = &render_complete_semaphore;
	info.swapchainCount = 1;
	info.pSwapchains = &wd->Swapchain;
	info.pImageIndices = &wd->FrameIndex;
	VkResult err = vkQueuePresentKHR(g_Queue, &info);
	if(err != VK_ERROR_OUT_OF_DATE_KHR)
		check_vk_result(err);

	wd->SemaphoreIndex = (wd->SemaphoreIndex + 1) % wd->ImageCount; // Now we can use the next set of semaphores
}