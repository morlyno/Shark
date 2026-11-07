#include "skpch.h"
#include "ImGuiLayer.h"

#include "Shark/Core/Allocator.h"
#include "Shark/Core/Application.h"
#include "Shark/Core/Window.h"

#include "Shark/Render/DeviceManager.h"
#include "Shark/Render/Renderer.h"
#include "Shark/Render/SwapChain.h"
#include "Shark/Render/Viewable.h"

#include "Shark/UI/Theme.h"
#include "Shark/UI/UICore.h"
#include "Shark/UI/ImGui/ImGuiRenderer.h"
#include "Shark/UI/ImGui/ImGuiFonts.h"

#include "Shark/File/FileSystem.h"
#include "Shark/Debug/Profiler.h"

#include <imgui_internal.h>
#include <ImGuizmo/ImGuizmo.h>

#include <backends/imgui_impl_win32.h>

namespace Shark {

	static ImGuiLayer* GetInstanceRaw() { return (ImGuiLayer*)ImGui::GetIO().UserData; }

	class Callbacks
	{
	public:
		static void CreateWindow(ImGuiViewport* viewport) { GetInstanceRaw()->CreateWindow(viewport); }
		static void DestroyWindow(ImGuiViewport* viewport) { GetInstanceRaw()->DestroyWindow(viewport); }
		static void SetWindowSize(ImGuiViewport* viewport, ImVec2 size) { GetInstanceRaw()->SetWindowSize(viewport, size); }
		static void RenderWindow(ImGuiViewport* viewport, void* ptr) { GetInstanceRaw()->RenderWindow(viewport, ptr); }
		static void SwapBuffers(ImGuiViewport* viewport, void* ptr) { GetInstanceRaw()->SwapBuffers(viewport, ptr); }
	};

	void ImGuiLayer::OnAttach()
	{
		SK_PROFILE_FUNCTION();

		IMGUI_CHECKVERSION();

#if SK_TRACK_MEMORY
		ImGui::SetAllocatorFunctions([](size_t size, void* userData) { return Allocator::ModuleAllocate("ImGui", size); },
									 [](void* memory, void* userData) { Allocator::ModuleFree("ImGui", memory); });
#endif

		ImGui::CreateContext();

		ImGuiIO& io = ImGui::GetIO(); (void)io;
		io.UserData = this;
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

		// Setup style, fonts and theme
		{
			auto& style = ImGui::GetStyle();
			style.FontSizeBase = 15.0f;

			UI::Fonts::Add(
				UI::FontConfiguration{
					.Name     = "Default",
					.Filepath = "Resources/Fonts/Roboto/Roboto-Medium.ttf",
					.Default  = true
				}
			);

			UI::Fonts::Add(
				UI::FontConfiguration{
					.Name     = "Default-Regular",
					.Filepath = "Resources/Fonts/Roboto/Roboto-Regular.ttf"
				}
			);

			UI::Fonts::Add(
				UI::FontConfiguration{
					.Name     = "Default-Bold",
					.Filepath = "Resources/Fonts/Roboto/Roboto-Bold.ttf"
				}
			);

			UI::Colors::LoadDarkTheme();
		}

		const auto& style = ImGui::GetStyle();
		if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
		{
			//style.WindowRounding = 0.0f;
			//style.Colors[ImGuiCol_WindowBg].w = 1.0f;
		}

		static_assert(SK_PLATFORM_WINDOWS, "ImGui currently only works with Windows!");
		Window& window = Application::Get().GetWindow();
		ImGui_ImplWin32_Init(window.GetHandle());

		m_Renderer = Scope<ImGuiRenderer>::Create(window.GetSwapChain());

		ImGuiPlatformIO& platformIO = ImGui::GetPlatformIO();
		platformIO.Renderer_CreateWindow = &Callbacks::CreateWindow;
		platformIO.Renderer_DestroyWindow = &Callbacks::DestroyWindow;
		platformIO.Renderer_SetWindowSize = &Callbacks::SetWindowSize;
		platformIO.Renderer_RenderWindow = &Callbacks::RenderWindow;
		platformIO.Renderer_SwapBuffers = &Callbacks::SwapBuffers;

		ImGuiContext& ctx = *ImGui::GetCurrentContext();
		if (!ctx.SettingsLoaded && !FileSystem::Exists(ctx.IO.IniFilename))
		{
			SK_CORE_INFO_TAG(Log::Tag::ImGui, "\"{}\" file not found, continue with defualt settings", ctx.IO.IniFilename);
			ImGui::LoadIniSettingsFromDisk("Resources/DefaultImGui.ini");
		}
	}

	void ImGuiLayer::OnDetach()
	{
		SK_PROFILE_FUNCTION();

		UI::Fonts::Clear();
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyPlatformWindows();
		m_Renderer->DestroyTextures();
		m_Renderer = nullptr;
		ImGui::DestroyContext();
	}

	void ImGuiLayer::OnEvent(Event& event)
	{

	}

	void ImGuiLayer::Begin()
	{
		SK_PROFILE_FUNCTION();
		SK_CORE_VERIFY(!Renderer::IsOnRenderThread());

		ImGui_ImplWin32_NewFrame();

		ImGui::NewFrame();
		ImGuizmo::BeginFrame();
		UI::PushID();
	}

	void ImGuiLayer::End()
	{
		SK_PROFILE_FUNCTION();
		//SK_CORE_VERIFY(!Renderer::IsOnRenderThread());

		UI::PopID();

		ImGuiIO& io = ImGui::GetIO();
		auto& window = Application::Get().GetWindow();
		io.DisplaySize = ImVec2((float)window.GetWidth(), (float)window.GetHeight());

		ImGui::Render();

		Ref<SwapChain> swapchain = Application::Get().GetWindow().GetSwapChain();
		m_Renderer->Render(ImGui::GetMainViewport());

		if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable)
		{
			ImGui::UpdatePlatformWindows();
			ImGui::RenderPlatformWindowsDefault();
		}

		m_Viewables.clear();
	}

	void ImGuiLayer::AddViewable(Ref<ViewableResource> viewable)
	{
		m_Viewables.push_back(viewable);
	}

	ImGuiLayer::ImGuiLayer()
		: Layer("ImGuiLayer")
	{
	}

	void ImGuiLayer::CreateWindow(ImGuiViewport* viewport)
	{
		const HWND hwnd = viewport->PlatformHandleRaw ? (HWND)viewport->PlatformHandleRaw : (HWND)viewport->PlatformHandle;

		SwapChainSpecification specification;
		specification.Width = (uint32_t)viewport->Size.x;
		specification.Height = (uint32_t)viewport->Size.y;
		specification.Window = hwnd;
		specification.VSync = false;

		auto deviceManager = Renderer::GetDeviceManager();
		auto swapchain = deviceManager->CreateSwapchain(specification);

		auto renderer = sknew ImGuiRenderer(swapchain);
		viewport->RendererUserData = renderer;
	}

	void ImGuiLayer::DestroyWindow(ImGuiViewport* viewport)
	{
		// For the main viewport RendererUserData is null because the swapchain is not created through imgui
		if (!viewport->RendererUserData)
			return;

		auto renderer = static_cast<ImGuiRenderer*>(viewport->RendererUserData);
		skdelete renderer;
		viewport->RendererUserData = nullptr;
	}

	void ImGuiLayer::SetWindowSize(ImGuiViewport* viewport, ImVec2 size)
	{
		// #renderer-d3d11 #TODO resize swapchain
#if 0
		auto renderer = static_cast<ImGuiRenderer*>(viewport->RendererUserData);

		auto swapchain = renderer->GetSwapchain();
		swapchain->Resize((uint32_t)size.x, (uint32_t)size.y);
#endif
	}

	void ImGuiLayer::RenderWindow(ImGuiViewport* viewport, void*)
	{
		auto renderer = static_cast<ImGuiRenderer*>(viewport->RendererUserData);
		auto swapchain = renderer->GetSwapchain();

		Renderer::Submit([swapchain]()
		{
			swapchain->BeginFrame();
		});

		renderer->Render(viewport);
	}

	void ImGuiLayer::SwapBuffers(ImGuiViewport* viewport, void*)
	{
		auto renderer = static_cast<ImGuiRenderer*>(viewport->RendererUserData);
		auto swapchain = renderer->GetSwapchain();

		Renderer::Submit([swapchain]()
		{
			swapchain->Present();
		});
	}

}

