#pragma once

#include "Shark/Core/Base.h"
#include <Coral/HostInstance.hpp>

namespace Shark {

	class ScriptHost
	{
	public:
		ScriptHost();
		~ScriptHost();

		bool IsInitialized() const                                { return m_Host && m_InitStatus == Coral::CoralInitStatus::Success; }
		auto GetCoralInitStatus() const -> Coral::CoralInitStatus { return m_InitStatus; }

		auto CreateAssemblyLoadContext(std::string_view name) -> Coral::AssemblyLoadContext;
		void DestroyAssemblyLoadContext(Coral::AssemblyLoadContext& loadContext);

	private:
		static void OnCoralMessage(std::string_view message, Coral::MessageLevel level);
		static void OnCSException(std::string_view message);

	private:
		Scope<Coral::HostInstance> m_Host = nullptr;
		Coral::CoralInitStatus m_InitStatus = Coral::CoralInitStatus::Success;

	};

}
