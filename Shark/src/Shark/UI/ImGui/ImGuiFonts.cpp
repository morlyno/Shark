#include "skpch.h"
#include "ImGuiFonts.h"

#include "Shark/Core/Hash.h"

namespace Shark::UI {

	static std::unordered_map<std::string, ImFont*, Hasher, std::ranges::equal_to> s_Fonts;

	void Fonts::Clear()
	{
		s_Fonts.clear();
	}

	void Fonts::Add(const FontConfiguration& config)
	{
		SK_CORE_VERIFY(!s_Fonts.contains(config.Name), "Font with name {} is already added", config.Name);

		ImGuiIO& io = ImGui::GetIO();
		ImFont* font = io.Fonts->AddFontFromFileTTF(config.Filepath.c_str());
		SK_CORE_VERIFY(font, "Failed to load font! {}", config.Filepath);
		s_Fonts[config.Name] = font;

		if (config.Default)
			io.FontDefault = font;
	}

	void Fonts::PushDefault()
	{
		auto& io = ImGui::GetIO();
		ImGui::PushFont(io.FontDefault, io.FontDefault->LegacySize);
	}

	void Fonts::Push(std::string_view name, float size)
	{
		if (name.empty())
		{
			ImGui::PushFont(nullptr, size);
			return;
		}

		const auto font = s_Fonts.find(name);
		if (font == s_Fonts.end())
		{
			auto& io = ImGui::GetIO();
			ImGui::PushFont(io.FontDefault, size);
			return;
		}

		ImGui::PushFont(font->second, size);
	}

	void Fonts::PushSize(float size)
	{
		ImGui::PushFont(nullptr, size);
	}

	void Fonts::Pop()
	{
		ImGui::PopFont();
	}

}
