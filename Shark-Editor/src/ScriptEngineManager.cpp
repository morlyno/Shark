#include "skpch.h"
#include "ScriptEngineManager.h"

#include "Shark/Core/Application.h"
#include "Shark/Core/Project.h"

#include "Shark/Scripting/ScriptEngine.h"

#include "Shark/File/FileSystem.h"
#include "Shark/Utils/PlatformUtils.h"

#include <choc/platform/choc_Execute.h>

namespace Shark {

	void ScriptEngineManager::OpenIDE(bool generateSolution, bool dev)
	{
		auto solutionPath = fmt::format("{}/{}{}.slnx",
										dev ? "-dev"sv : ""sv,
										Project::GetActiveDirectory(),
										Project::GetName());

		if (!FileSystem::Exists(solutionPath))
			GenerateSolution();

		Platform::Execute(ExecuteVerb::Run, solutionPath);
	}

	void ScriptEngineManager::GenerateSolution()
	{
		ExecuteSpecs specs;
		specs.Target = fmt::format(L"{}/Premake/premake5.exe", Project::GetActiveDirectory());
		specs.Params = L"vs2026";
		specs.WaitUntilFinished = true;
		specs.WorkingDirectory = Project::GetActiveDirectory();
		specs.InterhitConsole = true;

		std::error_code error;
		Platform::Execute(specs, &error);

		if (error)
		{
			SK_USER_ERROR("Failed to generate project files!\n{}", error);
		}

	}

	bool ScriptEngineManager::BuildAppAssembly(const ProjectConfig& config, bool configRelease)
	{
		choc::execute(fmt::format("dotnet restore {}/{}.slnx", config.GetDirectory(), config.Name));

		auto result = choc::execute(
			fmt::format("dotnet msbuild {}/{}.slnx -p:Configuration={}",
						config.GetDirectory(),
						config.Name,
						configRelease ? "Release"sv : "Debug"sv),
			true
		);

		if (result.statusCode != 0)
		{
			SK_USER_ERROR("Failed to compile app assembly!\n{}", result.output);
			return false;
		}

		SK_USER_INFO("App assembly compiled.\n{}", result.output);
		return true;
	}

	bool ScriptEngineManager::ReloadActiveScriptEngine(bool loadCoreFromAssets)
	{
		auto engine = Ref<ScriptEngine>::Create(*Application::Get().GetScriptHost(), Project::GetActive());
		if (!LoadScriptAssemblies(*engine, loadCoreFromAssets))
			return false;

		Project::SetScriptEngine(engine);
		return true;
	}

	bool ScriptEngineManager::LoadScriptAssemblies(ScriptEngine& engine, bool loadCoreFromAssets)
	{
		if (loadCoreFromAssets)
			engine.LoadCoreAssemblyFromAssets();
		else
			engine.LoadCoreAssembly();

		if (auto status = engine.GetCoreLoadStatus();
			status != Coral::AssemblyLoadStatus::Success)
		{
			if (loadCoreFromAssets)
			{
				SK_USER_ERROR("Failed to load script core from assets. Continue with prebuild assembly\nStatus: {}", status);

				engine.LoadCoreAssembly();
				status = engine.GetCoreLoadStatus();
			}

			if (status != Coral::AssemblyLoadStatus::Success)
			{
				SK_USER_ERROR("Failed to load script core! Make sure the prebuild binary is located at 'Resources/DotNet/Shark-ScriptCore.dll'\nStatus: {}", status);
				return false;
			}
		}

		if (!engine.LoadAppAssembly())
		{
			SK_USER_ERROR("Failed to load app assembly\nStatus: {}", engine.GetAppLoadStatus());
			return false;
		}

		m_LastModified = FileSystem::GetLastWriteTime(Project::GetActive()->GetScriptModulePath());

		SK_USER_INFO("App assembly loaded");
		return true;
	}

	void ScriptEngineManager::CheckForUpdates()
	{
		auto scriptModulePath = Project::GetActive()->GetScriptModulePath();
		if (FileSystem::Exists(scriptModulePath))
		{
			uint64_t scriptEngineLastModified = FileSystem::GetLastWriteTime(scriptModulePath);
			if (scriptEngineLastModified != m_LastModified)
			{
				m_LastModified = scriptEngineLastModified;
				m_OnReloadRequired();
			}
		}
	}

}
