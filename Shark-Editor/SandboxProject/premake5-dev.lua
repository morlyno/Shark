
SharkDir = os.getenv("SHARK_DIR")
outputdir = "%{cfg.buildcfg}-%{cfg.system}"

workspace "Sandbox-dev"
    configurations { "Debug", "Release" }
    startproject "Sandbox-dev"

group "Shark"
    includeexternal (path.join(SharkDir, "Shark", "dependencies", "Coral", "Coral.Managed"))
    includeexternal (path.join(SharkDir, "Shark-ScriptCore"))
group ""

project "Sandbox-dev"
    location "Assets/Scripts"
    kind "SharedLib"
    language "C#"
    framework "net9.0"

    targetname "Sandbox"
    targetdir "%{prj.location}/Binaries"
    objdir "%{prj.location}/Intermediates"

    vsprops {
        AssemblyName = "Sandbox",
        AppendTargetFrameworkToOutputPath = "false",
        Nullable = "enable",
        CopyLocalLockFileAssemblies = "true",
        EnableDynamicLoading = "true",
        RollForward = "Major",
    }

    files {
        "%{prj.location}/Source/**.cs"
    }
    
    links {
        "Shark-ScriptCore"
    }
    
    filter "configurations:Debug"
        optimize "Off"
        symbols "Default"

    filter "configurations:Release"
        optimize "On"
        symbols "Default"
