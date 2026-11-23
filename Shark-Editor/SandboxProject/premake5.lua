
SharkDir = os.getenv("SHARK_DIR")

workspace "Sandbox"
    configurations { "Debug", "Release" }
    startproject "Sandbox"

project "Sandbox"
    location "Assets/Scripts"
    kind "SharedLib"
    language "C#"
    framework "net9.0"

    targetname "Sandbox"
    targetdir "%{prj.location}/Binaries"
    objdir "%{prj.location}/Intermediates"

    vsprops {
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
        "%{SharkDir}/Shark-Editor/DotNet/Shark-ScriptCore"
    }
    
    filter "configurations:Debug"
        optimize "Off"
        symbols "Default"

    filter "configurations:Release"
        optimize "On"
        symbols "Default"
