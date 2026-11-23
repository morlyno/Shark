
newoption {
	trigger = "with-d3d11",
	description = "Allow the use of D3D11"
}

newoption {
	trigger = "with-d3d12",
	description = "Allow the use of D3D12"
}

newoption {
	trigger = "with-vulkan",
	description = "Allow the use of Vulkan"
}

include "Dependencies.lua"

workspace "Shark"
	configurations { "Debug", "Debug-AS", "Release" }
	startproject "Shark-Editor"
	conformancemode "On"
	editandcontinue "Off"

	multiprocessorcompile "On"
	externalwarnings "Off"

	platforms { "x64", "Any CPU" }

	filter "language:C++ or Language:C"
		language "C++"
		cppdialect "C++23"
		staticruntime "Off"

		defines {
			"_CRT_SECURE_NO_WARNINGS",
			"NOMINMAX",

			"TRACY_ENABLE",
			"TRACY_ON_DEMAND",
			"TRACY_CALLSTACK=10",

			"YAML_CPP_STATIC_DEFINE",

			"FMT_HEADER_ONLY",
			"FMT_UNICODE=0",

			"IMGUI_DISABLE_OBSOLETE_FUNCTIONS",
			"IMGUI_DEFINE_MATH_OPERATORS",
			
			"MAGIC_ENUM_NO_ASSERT"
		}

	filter "options:with-d3d11"
		defines { "SK_WITH_DX11" }
	filter "options:with-d3d12"
		defines { "SK_WITH_DX12" }
	filter "options:with-vulkan"
		defines { "SK_WITH_VULKAN" }

	filter "tags:Shark"
		warnings "Extra"
		fatalwarnings {
			-- "All",
			"4150", -- deletion of pointer to incomplete type
			"4390", -- empty controlled statement found
			"4706", -- assignment used as a condition
			"5205", -- delete of an abstract class with non-virtual destructor
		}
		
		disablewarnings {
			"4100", -- unreferenced formal parameter
			"4505", -- unreferenced function with internal linkage has been removed
		}

	filter "action:vs*"
		linkoptions { "/ignore:4099" } -- ignore no PDB found warning
	
	filter "language:C++ or Language:C"
		architecture "x86_64"
		
	filter "configurations:Debug or configurations:Debug-AS"
		optimize "Off"
		symbols "On"
        defines { "SK_DEBUG", "_DEBUG" }

	filter "configurations:Debug-AS"
		sanitize { "Address" }
		runtimechecks "Off"
		incrementallink "Off"
		defines { "SK_DEBUG_ADDRESS" }
	
	filter "configurations:Release"
		optimize "On"
		symbols "Default"
        -- vectorextensions "AVX2"
        defines { "SK_RELEASE", "NDEBUG" }

	filter "system:windows"
		buildoptions { "/Zc:preprocessor", "/Zc:__cplusplus" }
        systemversion "latest"
        defines { "SK_PLATFORM_WINDOWS" }

outputdir = "%{cfg.buildcfg}-%{cfg.system}"

group "Dependencies"
	include "Shark/dependencies/Box2D"
	include "Shark/dependencies/imgui-node-editor"
	include "Shark/dependencies/ImGui"
	include "Shark/dependencies/msdf-atlas-gen"
	include "Shark/dependencies/spdlog"
	include "Shark/dependencies/yaml-cpp"
group "Dependencies/Coral"
	include "Shark/dependencies/Coral/Coral.Native"
	include "Shark/dependencies/Coral/Coral.Managed"
group "Dependencies/NVRHI"
	include "Shark/dependencies/NVRHI"
group ""

group "Core"
	include "Shark"
	include "Shark-ScriptCore"
group ""

group "Runtime"
	include "Shark-Runtime"
group ""

group "Tools"
	include "Shark-Editor"
group ""


-- enable Coral.Natvie symbols in Release
project "Coral.Native"
	filter { "configurations:Release" }
		symbols "On"
