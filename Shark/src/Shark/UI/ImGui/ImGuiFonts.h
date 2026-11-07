#pragma once

#include <imgui.h>

namespace Shark::UI {

	struct FontConfiguration
	{
		std::string Name;
		std::string Filepath;
		bool Default = false;
	};

	class Fonts
	{
	public:
		static void Clear();
		static void Add(const FontConfiguration& config);

		static void PushDefault();
		static void Push(std::string_view name, float size);
		static void PushSize(float size);
		static void Pop();
	};

}
