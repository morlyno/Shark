#include "skpch.h"
#include "EditorResources.h"

#include "Shark/Core/Timer.h"

#include "Shark/Render/Renderer.h"
#include "Shark/Render/RenderCommandBuffer.h"

#include "Shark/Serialization/Import/TextureImporter.h"

#include "Shark/Debug/Profiler.h"

namespace Shark {

	// Custom Titlebar
	const uint8_t g_WindowCloseIcon[] = {
		0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
		0x00, 0x00, 0x00, 0x0e, 0x00, 0x00, 0x00, 0x0e, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x48, 0x2d,
		0xd1, 0x00, 0x00, 0x00, 0x77, 0x49, 0x44, 0x41, 0x54, 0x28, 0x91, 0xad, 0xd2, 0xdd, 0x0a, 0x80,
		0x20, 0x0c, 0x86, 0xe1, 0xd7, 0xb0, 0xbb, 0x0e, 0x9a, 0xd0, 0x65, 0x1b, 0x0b, 0x49, 0x43, 0xfc,
		0x2b, 0xaa, 0x81, 0x07, 0x7e, 0xdb, 0x33, 0x3c, 0x90, 0xb7, 0x65, 0x82, 0x53, 0xd5, 0x0d, 0xf0,
		0x80, 0xdc, 0xec, 0x09, 0x7d, 0x6b, 0x8c, 0x59, 0xa6, 0x18, 0xec, 0xc0, 0x7a, 0x03, 0x25, 0xce,
		0xf8, 0x2b, 0x51, 0xd5, 0x70, 0x9c, 0x9e, 0x25, 0xf1, 0x9e, 0x1f, 0xc9, 0x7b, 0x25, 0xec, 0x61,
		0x29, 0xb3, 0x16, 0x2c, 0x07, 0x2b, 0x34, 0x82, 0x39, 0xae, 0x50, 0x82, 0x13, 0x5f, 0xea, 0x8f,
		0xa7, 0xb6, 0x06, 0x53, 0xb6, 0xf6, 0x60, 0x73, 0x7b, 0x0b, 0xe7, 0x70, 0x84, 0x2a, 0x1c, 0x8c,
		0x8d, 0x76, 0x06, 0xdc, 0x83, 0x9f, 0x93, 0x66, 0x5f, 0x16, 0x70, 0x00, 0xf8, 0x25, 0x49, 0x6a,
		0x1b, 0xd2, 0x84, 0x22, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
	};

	const uint8_t g_WindowMinimizeIcon[] = {
		0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
		0x00, 0x00, 0x00, 0x0e, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x68, 0x8a, 0xed,
		0xaa, 0x00, 0x00, 0x00, 0x17, 0x49, 0x44, 0x41, 0x54, 0x08, 0x99, 0x63, 0xfc, 0xff, 0xff, 0xff,
		0x7f, 0x06, 0x32, 0x00, 0x13, 0x39, 0x9a, 0x18, 0x18, 0x18, 0x18, 0x00, 0xbd, 0xa7, 0x04, 0x00,
		0x48, 0xa5, 0x4e, 0xd9, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
	};

	const uint8_t g_WindowMaximizeIcon[] = {
		0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
		0x00, 0x00, 0x00, 0x0e, 0x00, 0x00, 0x00, 0x0e, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x48, 0x2d,
		0xd1, 0x00, 0x00, 0x00, 0x2b, 0x49, 0x44, 0x41, 0x54, 0x28, 0x91, 0x63, 0xfc, 0xff, 0xff, 0xff,
		0x7f, 0x06, 0x32, 0x00, 0x0b, 0x54, 0x0b, 0x23, 0x89, 0x5a, 0xff, 0x33, 0x91, 0x63, 0x1b, 0x08,
		0x8c, 0x6a, 0x1c, 0xd5, 0x48, 0x1e, 0x80, 0xa5, 0x55, 0xd2, 0x12, 0x3a, 0x03, 0x03, 0x03, 0x00,
		0x75, 0x70, 0x06, 0x1b, 0xf7, 0xa3, 0xe2, 0x95, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44,
		0xae, 0x42, 0x60, 0x82
	};

	const uint8_t g_WindowRestoreIcon[] = {
		0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
		0x00, 0x00, 0x00, 0x0e, 0x00, 0x00, 0x00, 0x0e, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x48, 0x2d,
		0xd1, 0x00, 0x00, 0x00, 0x77, 0x49, 0x44, 0x41, 0x54, 0x28, 0x91, 0xed, 0xd2, 0x21, 0x0e, 0x83,
		0x40, 0x10, 0x85, 0xe1, 0x8f, 0x86, 0x4b, 0x60, 0xab, 0xb9, 0x41, 0x91, 0x5c, 0x81, 0x13, 0xd6,
		0xf5, 0x0a, 0xf5, 0x75, 0xb8, 0xde, 0xa0, 0x49, 0x45, 0x65, 0x39, 0xc0, 0x90, 0x49, 0x40, 0x55,
		0xb0, 0x08, 0x5c, 0xff, 0x64, 0xb3, 0x2f, 0x9b, 0xfd, 0x33, 0x62, 0x9e, 0x88, 0xc8, 0xd3, 0xc5,
		0x4e, 0x6a, 0xf4, 0x68, 0xf1, 0xc6, 0xcd, 0x36, 0x57, 0x8c, 0x29, 0xde, 0xf1, 0x40, 0x60, 0xd8,
		0xd0, 0x1a, 0x7c, 0x33, 0xd4, 0xcb, 0xc3, 0xa5, 0x60, 0x52, 0xf2, 0x59, 0xc3, 0xa9, 0x50, 0xf8,
		0xe1, 0x2f, 0x1e, 0x21, 0x56, 0x59, 0xb4, 0xbc, 0x0b, 0xff, 0xe7, 0x1e, 0x27, 0x9c, 0xd7, 0x02,
		0x94, 0xf2, 0x5a, 0x2a, 0xf7, 0xcc, 0x82, 0xef, 0xa5, 0x8b, 0x08, 0x33, 0x0d, 0x1f, 0x7c, 0xf7,
		0xc7, 0x6d, 0xb0, 0xbe, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
	};

	// Content Browser
	std::filesystem::path g_GenericFileIconPath = "Resources/Icons/ContentBrowser/GenericFile.png";
	std::filesystem::path g_FolderIconPath = "Resources/Icons/ContentBrowser/Folder.png";
	std::filesystem::path g_PNGIconPath = "Resources/Icons/ContentBrowser/PNG.png";
	std::filesystem::path g_JPGIconPath = "Resources/Icons/ContentBrowser/JPG.png";
	std::filesystem::path g_SceneIconPath = "Resources/Icons/ContentBrowser/Scene.png";
	std::filesystem::path g_ScriptIconPath = "Resources/Icons/ContentBrowser/Script.png";
	std::filesystem::path g_TextureIconPath = "Resources/Icons/ContentBrowser/Texture.png";

	// Viewport Toolbar
	std::filesystem::path g_PlayIconPath = "Resources/Icons/Toolbar/Play.png";
	std::filesystem::path g_StopIconPath = "Resources/Icons/Toolbar/Stop.png";
	std::filesystem::path g_PauseIconPath = "Resources/Icons/Toolbar/Pause.png";
	std::filesystem::path g_SimulateIconPath = "Resources/Icons/Toolbar/Simulate.png";
	std::filesystem::path g_StepIconPath = "Resources/Icons/Toolbar/Step.png";

	// Misc
	std::filesystem::path g_ClearIconPath = "Resources/Icons/Misc/Clear.png";
	std::filesystem::path g_ReloadIconPath = "Resources/Icons/Misc/Reload.png";
	std::filesystem::path g_AngleLeftIconPath = "Resources/Icons/Misc/AngleLeft.png";
	std::filesystem::path g_AngleRightIconPath = "Resources/Icons/Misc/AngleRight.png";
	std::filesystem::path g_SettingsIconPath = "Resources/Icons/Misc/Settings.png";
	std::filesystem::path g_SearchIconPath = "Resources/Icons/Misc/Search.png";
	std::filesystem::path g_AlphaBackgroundPath = "Resources/Textures/AlphaBackground.png";

	namespace utils {

		static Ref<Texture2D> LoadTexture(RefArg<RenderCommandBuffer> commandBuffer, const std::filesystem::path& filepath)
		{
			TextureSpecification specification;
			specification.HasMips = false;
			specification.DebugName = filepath.filename().string();

			auto data = TextureImporter::ToBufferFromFile(filepath, specification.Format, specification.Width, specification.Height);

			auto texture = Texture2D::Create(specification);
			Renderer::RT_WriteImage(commandBuffer, texture->GetImage(), ImageSlice::Zero(), data);

			return texture;
		}

	}

	void EditorResources::Init()
	{
		SK_PROFILE_FUNCTION();
		SK_CORE_INFO_TAG(Log::Tag::Editor, "Loading Icons...");
		ScopedTimer timer("Loading Icons");
		
		auto uploader = RenderCommandBuffer::Create(nvrhi::CommandQueue::Graphics, "LoadIcons");
		uploader->RT_Begin();

		FileIcon        = utils::LoadTexture(uploader, g_GenericFileIconPath);
		FolderIcon      = utils::LoadTexture(uploader, g_FolderIconPath);
		PNGIcon         = utils::LoadTexture(uploader, g_PNGIconPath);
		JPGIcon         = utils::LoadTexture(uploader, g_JPGIconPath);
		SceneIcon       = utils::LoadTexture(uploader, g_SceneIconPath);
		ScriptIcon      = utils::LoadTexture(uploader, g_ScriptIconPath);
		TextureIcon     = utils::LoadTexture(uploader, g_TextureIconPath);

		PlayIcon        = utils::LoadTexture(uploader, g_PlayIconPath);
		StopIcon        = utils::LoadTexture(uploader, g_StopIconPath);
		PauseIcon       = utils::LoadTexture(uploader, g_PauseIconPath);
		SimulateIcon    = utils::LoadTexture(uploader, g_SimulateIconPath);
		StepIcon        = utils::LoadTexture(uploader, g_StepIconPath);

		ClearIcon       = utils::LoadTexture(uploader, g_ClearIconPath);
		ReloadIcon      = utils::LoadTexture(uploader, g_ReloadIconPath);
		AngleLeftIcon   = utils::LoadTexture(uploader, g_AngleLeftIconPath);
		AngleRightIcon  = utils::LoadTexture(uploader, g_AngleRightIconPath);
		SettingsIcon    = utils::LoadTexture(uploader, g_SettingsIconPath);
		SearchIcon      = utils::LoadTexture(uploader, g_SearchIconPath);

		AlphaBackground = utils::LoadTexture(uploader, g_AlphaBackgroundPath);
		
		{
			UniqueBuffer textureData;
			TextureSpecification specification;
			specification.HasMips = false;

			specification.DebugName = "Window close icon";
			textureData = TextureImporter::ToBufferFromMemory(g_WindowCloseIcon, specification.Format, specification.Width, specification.Height);
			WindowCloseIcon = Texture2D::Create(specification);
			Renderer::RT_WriteImage(uploader, WindowCloseIcon->GetImage(), ImageSlice::Zero(), textureData);

			specification.DebugName = "Window minimize icon";
			textureData = TextureImporter::ToBufferFromMemory(g_WindowMinimizeIcon, specification.Format, specification.Width, specification.Height);
			WindowMinimizeIcon = Texture2D::Create(specification);
			Renderer::RT_WriteImage(uploader, WindowMinimizeIcon->GetImage(), ImageSlice::Zero(), textureData);

			specification.DebugName = "Window maximize icon";
			textureData = TextureImporter::ToBufferFromMemory(g_WindowMaximizeIcon, specification.Format, specification.Width, specification.Height);
			WindowMaximizeIcon = Texture2D::Create(specification);
			Renderer::RT_WriteImage(uploader, WindowMaximizeIcon->GetImage(), ImageSlice::Zero(), textureData);

			specification.DebugName = "Window restore icon";
			textureData = TextureImporter::ToBufferFromMemory(g_WindowRestoreIcon, specification.Format, specification.Width, specification.Height);
			WindowRestoreIcon = Texture2D::Create(specification);
			Renderer::RT_WriteImage(uploader, WindowRestoreIcon->GetImage(), ImageSlice::Zero(), textureData);
		}

		Logo = Texture2D::Create(
			TextureSpecification{
				.Width = 1, .Height = 1,
				.Format = ImageFormat::RGBA,
				.HasMips = false,
				.DebugName = "Logo Placeholder"
			}
		);

		Renderer::RT_WriteImage(uploader, Logo->GetImage(), ImageSlice::Zero(), 0xF01414FF);

		uploader->RT_End();
		uploader->RT_Execute();
	}

	void EditorResources::Shutdown()
	{
		SK_PROFILE_FUNCTION();
		//SettingsIcon  = nullptr;

		FileIcon      = nullptr;
		FolderIcon    = nullptr;
		PNGIcon       = nullptr;
		JPGIcon       = nullptr;
		SceneIcon     = nullptr;
		ScriptIcon    = nullptr;
		TextureIcon   = nullptr;

		PlayIcon      = nullptr;
		StopIcon      = nullptr;
		PauseIcon     = nullptr;
		SimulateIcon  = nullptr;
		StepIcon      = nullptr;

		ClearIcon = nullptr;
		ReloadIcon = nullptr;
		AngleLeftIcon = nullptr;
		AngleRightIcon = nullptr;
		SettingsIcon = nullptr;
		SearchIcon = nullptr;

		WindowCloseIcon = nullptr;
		WindowMinimizeIcon = nullptr;
		WindowMaximizeIcon = nullptr;
		WindowRestoreIcon = nullptr;

		AlphaBackground = nullptr;
		Logo = nullptr;
	}

	static void ReloadIconFromDisc(RefArg<RenderCommandBuffer> uploader, Ref<Texture2D> icon, const std::filesystem::path& filepath)
	{
		TextureSpecification& specification = icon->GetSpecification();
		auto imageData = TextureImporter::ToBufferFromFile(filepath, specification.Format, specification.Width, specification.Height);

		icon->Invalidate();
		Renderer::WriteImage(uploader, icon->GetImage(), ImageSlice::Zero(), std::move(imageData));
	}

	void EditorResources::ReloadIcons()
	{
		auto uploader = RenderCommandBuffer::Create(nvrhi::CommandQueue::Graphics, "ReloadIcons");
		uploader->Begin();

		ReloadIconFromDisc(uploader, FileIcon, g_GenericFileIconPath);
		ReloadIconFromDisc(uploader, FolderIcon, g_FolderIconPath);
		ReloadIconFromDisc(uploader, PNGIcon, g_PNGIconPath);
		ReloadIconFromDisc(uploader, JPGIcon, g_JPGIconPath);
		ReloadIconFromDisc(uploader, SceneIcon, g_SceneIconPath);
		ReloadIconFromDisc(uploader, ScriptIcon, g_ScriptIconPath);
		ReloadIconFromDisc(uploader, TextureIcon, g_TextureIconPath);
		ReloadIconFromDisc(uploader, PlayIcon, g_PlayIconPath);
		ReloadIconFromDisc(uploader, StopIcon, g_StopIconPath);
		ReloadIconFromDisc(uploader, PauseIcon, g_PauseIconPath);
		ReloadIconFromDisc(uploader, SimulateIcon, g_SimulateIconPath);
		ReloadIconFromDisc(uploader, StepIcon, g_StepIconPath);
		ReloadIconFromDisc(uploader, ClearIcon, g_ClearIconPath);
		ReloadIconFromDisc(uploader, ReloadIcon, g_ReloadIconPath);
		ReloadIconFromDisc(uploader, AngleLeftIcon, g_AngleLeftIconPath);
		ReloadIconFromDisc(uploader, AngleRightIcon, g_AngleRightIconPath);
		ReloadIconFromDisc(uploader, SettingsIcon, g_SettingsIconPath);
		ReloadIconFromDisc(uploader, SearchIcon, g_SearchIconPath);
		ReloadIconFromDisc(uploader, AlphaBackground, g_AlphaBackgroundPath);

		uploader->End();
		uploader->Execute();
	}

}
