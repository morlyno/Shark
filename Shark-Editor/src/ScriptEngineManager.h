#pragma once

#include "Shark/Core/Concepts.h"

namespace Shark {
	class ScriptEngine;
}

namespace Shark {

	class ScriptEngineManager
	{
	public:
		void OpenIDE(bool generateSolution = true, bool dev = false);
		void GenerateSolution();

		bool BuildAppAssembly(const ProjectConfig& config, bool configRelease);
		bool ReloadActiveScriptEngine(bool loadCoreFromAssets = false);
		bool LoadScriptAssemblies(ScriptEngine& engine, bool loadCoreFromAssets = false);

		void CheckForUpdates();
		void RegisterReloadRequired(std::move_only_function<void()> function) { m_OnReloadRequired = std::move(function); }

	private:
		uint64_t m_LastModified = 0;
		std::move_only_function<void()> m_OnReloadRequired;

	};

}
