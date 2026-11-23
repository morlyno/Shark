#include "skpch.h"
#include "ScriptEngine.h"

#include "Shark/Core/Hash.h"
#include "Shark/Core/Project.h"

#include "Shark/Scene/Scene.h"
#include "Shark/Scene/Entity.h"
#include "Shark/Scene/Components/SceneComponents.h"

#include "Shark/Scripting/ScriptHost.h"
#include "Shark/Scripting/ScriptGlue.h"
#include "Shark/Scripting/ScriptTypes.h"

#include "Shark/File/FileSystem.h"
#include "Shark/Debug/Profiler.h"

#include <Coral/Attribute.hpp>
#include <Coral/FieldInfo.hpp>
#include <Coral/TypeCache.hpp>

namespace Shark {

	ScriptEngine::ScriptEngine(ScriptHost& host, Ref<ProjectConfig> projectConfig)
		: m_Host(host)
	{
		SK_PROFILE_FUNCTION();

		static uint32_t s_Index = 0;
		char alcName[21];
		sprintf(alcName, "Shark-Load-Context-%d", s_Index);
		++s_Index %= 10;

		m_ProjectConfig = projectConfig;
		m_LoadContext = m_Host.CreateAssemblyLoadContext(alcName);
	}

	ScriptEngine::~ScriptEngine()
	{
		SK_PROFILE_FUNCTION();

		ScriptGlue::Shutdown();

		m_CoreAssembly = nullptr;
		m_AppAssembly = nullptr;
		m_Host.DestroyAssemblyLoadContext(m_LoadContext);
		m_ScriptMetadata.clear();

		Coral::TypeCache::Get().Clear();
		m_ProjectConfig = nullptr;
	}

	ScriptEngine& ScriptEngine::Get()
	{
		return *Project::GetScriptEngine();
	}

	static bool LoadCoreAssemblyAndInitializeScriptGlue(std::string_view assemblyPath, Coral::AssemblyLoadContext& alc, Coral::ManagedAssembly** outAssembly)
	{
		auto& assembly = alc.LoadAssembly(assemblyPath);
		SK_CORE_DEBUG_TAG(Log::Tag::Scripting, "Core assembly loaded with status {}", assembly.GetLoadStatus());

		*outAssembly = &assembly;
		if (assembly.GetLoadStatus() == Coral::AssemblyLoadStatus::Success)
		{
			ScriptGlue::Initialize(assembly);
			return true;
		}

		return false;
	}

	bool ScriptEngine::LoadCoreAssembly()
	{
		return LoadCoreAssemblyAndInitializeScriptGlue("DotNet/Shark-ScriptCore.dll", m_LoadContext, &m_CoreAssembly);
	}

	bool ScriptEngine::LoadCoreAssemblyFromAssets()
	{
		const auto coreAssemblyPath = std::filesystem::path(m_ProjectConfig->GetScriptModulePath()).replace_filename("Shark-ScriptCore.dll");
		return LoadCoreAssemblyAndInitializeScriptGlue(coreAssemblyPath.string(), m_LoadContext, &m_CoreAssembly);
	}

	bool ScriptEngine::LoadAppAssembly()
	{
		SK_PROFILE_FUNCTION();
		if (!m_CoreAssembly)
		{
			SK_CORE_ERROR_TAG(Log::Tag::Scripting, "Shark-ScriptCore must be loaded before loading the app assembly");
			return false;
		}

		const auto assemblyPath = m_ProjectConfig->GetScriptModulePath();
		m_AppAssembly = &m_LoadContext.LoadAssembly(assemblyPath);
		SK_CORE_DEBUG_TAG(Log::Tag::Scripting, "App assembly loaded with status {}", m_AppAssembly->GetLoadStatus());

		if (m_AppAssembly->GetLoadStatus() == Coral::AssemblyLoadStatus::Success)
		{
			BuildScriptCache();
			return true;
		}

		return false;
	}

	auto ScriptEngine::GetCoreLoadStatus() const -> Coral::AssemblyLoadStatus
	{
		if (!m_CoreAssembly)
			return Coral::AssemblyLoadStatus::UnknownError;
		return m_CoreAssembly->GetLoadStatus();
	}

	auto ScriptEngine::GetAppLoadStatus() const -> Coral::AssemblyLoadStatus
	{
		if (!m_AppAssembly)
			return Coral::AssemblyLoadStatus::UnknownError;
		return m_AppAssembly->GetLoadStatus();
	}

	bool ScriptEngine::IsValidScriptID(uint64_t scriptID)
	{
		if (!m_ScriptMetadata.contains(scriptID))
			return false;

		Coral::Type* type = m_ScriptMetadata.at(scriptID).Type;
		return type && *type;
	}

	static const std::unordered_map<std::string_view, ManagedFieldType> s_DataTypeLookupTable = {
		{ "System.Boolean", ManagedFieldType::Bool },
		{ "System.Byte", ManagedFieldType::Byte },
		{ "System.SByte", ManagedFieldType::SByte },
		{ "System.Int16", ManagedFieldType::Short },
		{ "System.UInt16", ManagedFieldType::UShort },
		{ "System.Int32", ManagedFieldType::Int },
		{ "System.UInt32", ManagedFieldType::UInt },
		{ "System.Int64", ManagedFieldType::Long },
		{ "System.UInt64", ManagedFieldType::ULong },
		{ "System.Single", ManagedFieldType::Float },
		{ "System.Double", ManagedFieldType::Double },
		{ "System.String", ManagedFieldType::String },

		{ "Shark.Entity", ManagedFieldType::Entity },
		{ "Shark.Prefab", ManagedFieldType::Prefab },
		{ "Shark.SoundConfig", ManagedFieldType::SoundConfig },
		{ "Shark.Animation", ManagedFieldType::Animation },
		{ "Shark.Vector2", ManagedFieldType::Vector2 },
		{ "Shark.Vector3", ManagedFieldType::Vector3 },
		{ "Shark.Vector4", ManagedFieldType::Vector4 }
	};

	void ScriptEngine::BuildScriptCache()
	{
		SK_PROFILE_FUNCTION();
		SK_CORE_ASSERT(m_ScriptMetadata.empty());

		Coral::Type& entityType = m_AppAssembly->GetType("Shark.Entity");
		Coral::Type& componentType = m_AppAssembly->GetType("Shark.Component");

		Coral::Type& showInEditorAttribute = m_CoreAssembly->GetType("Shark.ShowInEditorAttribute");
		Coral::Type& hideFromEditorAttribute = m_CoreAssembly->GetType("Shark.HideFromEditorAttribute");

		SK_CORE_VERIFY((bool)showInEditorAttribute);
		SK_CORE_VERIFY((bool)hideFromEditorAttribute);

		auto& types = m_AppAssembly->GetTypes();
		for (Coral::Type* type : types)
		{
			if (!type->IsSubclassOf(entityType))
				continue;

			Coral::String fullNameMS = type->GetFullName();
			std::string fullName = fullNameMS;
			uint64_t hash = Hash::GenerateFNV(fullName);
			m_ScriptMetadata[hash] = { fullName, type };


			Coral::ManagedObject tempInstance = type->CreateInstance();
			ScriptMetadata& scriptMetadata = m_ScriptMetadata.at(hash);

			auto fields = type->GetFields();
			for (auto& fieldInfo : fields)
			{
				Coral::ScopedString nameMS = fieldInfo.GetName();
				uint64_t fieldHash = Hash::GenerateFNV(fieldHash);
				Coral::Type& fieldType = fieldInfo.GetType();
				Coral::ScopedString typeNameMS = fieldType.GetFullName();

				std::string name = nameMS;
				std::string typeName = typeNameMS;

				bool isDerivedComponent = false;
				if (!s_DataTypeLookupTable.contains(typeName))
					continue;

				auto attributes = fieldInfo.GetAttributes();
				const auto hasAttribute = [&attributes](const Coral::Type& attributeType)
				{
					return std::ranges::find(attributes, attributeType, &Coral::Attribute::GetType) != attributes.end();
				};

				if (hasAttribute(hideFromEditorAttribute))
					continue;

				Coral::TypeAccessibility accessibility = fieldInfo.GetAccessibility();
				if (!hasAttribute(showInEditorAttribute) && accessibility != Coral::TypeAccessibility::Public)
					continue;

				UniqueBuffer defaultValue;
				ManagedFieldType dataType = s_DataTypeLookupTable.at(typeName);

				// #TODO(moro): Arrays
				switch (dataType)
				{
					case ManagedFieldType::Bool:
					case ManagedFieldType::Byte:
					case ManagedFieldType::SByte:
					case ManagedFieldType::Short:
					case ManagedFieldType::UShort:
					case ManagedFieldType::Int:
					case ManagedFieldType::UInt:
					case ManagedFieldType::Long:
					case ManagedFieldType::ULong:
					case ManagedFieldType::Float:
					case ManagedFieldType::Double:
					case ManagedFieldType::Vector2:
					case ManagedFieldType::Vector3:
					case ManagedFieldType::Vector4:
					{
						defaultValue.Allocate(fieldType.GetSize());
						tempInstance.GetFieldValueRaw(name, defaultValue.Data);
						break;
					}

					case ManagedFieldType::String:
					{
						Coral::String managedString = tempInstance.GetFieldValue<Coral::String>(name);
						if (managedString.Data())
						{
							std::string str = managedString;
							defaultValue.Allocate(str.size());
							defaultValue.Write(str.data(), str.size());
						}
						Coral::String::Free(managedString);
						break;
					}

					// nothing to do for those types (no default value possible)
					case ManagedFieldType::Entity:
					{
						defaultValue.Allocate(sizeof(UUID));
						defaultValue.WriteZero();
						break;
					}

					case ManagedFieldType::Prefab:
					case ManagedFieldType::SoundConfig:
					case ManagedFieldType::Animation:
					{
						defaultValue.Allocate(sizeof(UUID));
						defaultValue.WriteZero();
						break;
					}

				}

				scriptMetadata.Fields[Hash::GenerateFNV(name)] = { name, &fieldType, dataType, std::move(defaultValue) };
			}

			tempInstance.Destroy();
		}
	}

	Coral::ManagedObject* ScriptEngine::Instantiate(UUID entityID, ScriptStorage& storage)
	{
		SK_PROFILE_FUNCTION();

		if (!m_CurrentScene->IsValidEntityID(entityID))
			return nullptr;

		auto& entityStorage = storage.EntityInstances.at(entityID);

		Entity entity = m_CurrentScene->GetEntityByID(entityID);
		auto& scriptComponent = entity.GetComponent<ScriptComponent>();

		// Invalid Script
		if (!IsValidScriptID(scriptComponent.ScriptID))
			return nullptr;

		const auto& metadata = m_ScriptMetadata.at(scriptComponent.ScriptID);
		entityStorage.Instance = metadata.Type->CreateInstance((uint64_t)entityID);
		scriptComponent.Instance = &entityStorage.Instance;

		Coral::ManagedObject& instance = entityStorage.Instance;
		for (auto& [fieldID, fieldStorage] : entityStorage.Fields)
		{
			if (!metadata.Fields.contains(fieldID))
			{
				SK_CORE_ERROR_TAG(Log::Tag::Scripting, "entity storage for entity {} contains invalid field {}", entityID, fieldStorage.GetName());
				continue;
			}

			const auto& fieldMetadata = metadata.Fields.at(fieldID);

			if (fieldMetadata.DataType == ManagedFieldType::Entity)
			{
				Coral::ManagedObject value = fieldMetadata.Type->CreateInstance(fieldStorage.GetValue<uint64_t>());
				instance.SetFieldValue(fieldMetadata.Name, value);
				value.Destroy();
			}
			else if (fieldMetadata.DataType == ManagedFieldType::Prefab || fieldMetadata.DataType == ManagedFieldType::SoundConfig || fieldMetadata.DataType == ManagedFieldType::Animation)
			{
				Coral::ManagedObject value = fieldMetadata.Type->CreateInstance(fieldStorage.GetValue<AssetHandle>());
				instance.SetFieldValue(fieldMetadata.Name, value);
				value.Destroy();
			}
			else if (fieldMetadata.DataType == ManagedFieldType::String)
			{
				instance.SetFieldValue<std::string>(fieldMetadata.Name, fieldStorage.GetValue<std::string>());
			}
			else
			{
				instance.SetFieldValueRaw(fieldMetadata.Name, fieldStorage.m_ValueBuffer.Data);
			}

			fieldStorage.m_Instance = &instance;
		}
		return &entityStorage.Instance;
	}

	void ScriptEngine::Destoy(UUID entityID, ScriptStorage& storage)
	{
		SK_PROFILE_FUNCTION();

		if (!m_CurrentScene->IsValidEntityID(entityID))
			return;

		auto& entityStorage = storage.EntityInstances.at(entityID);

		Entity entity = m_CurrentScene->GetEntityByID(entityID);
		auto& scriptComponent = entity.GetComponent<ScriptComponent>();

		entityStorage.Instance.InvokeMethod("InvokeOnDestroyed");
		scriptComponent.OnCreateCalled = false;
		scriptComponent.Instance = nullptr;
		entityStorage.Instance.Destroy();
	}

	void ScriptEngine::SetCurrentScene(Ref<Scene> scene)
	{
		m_CurrentScene = scene;
	}

	Ref<Scene> ScriptEngine::GetCurrentSceen() const
	{
		return m_CurrentScene;
	}

	const ScriptMetadata& ScriptEngine::GetScriptMetadata(uint64_t scriptID) const
	{
		return m_ScriptMetadata.at(scriptID);
	}

	uint64_t ScriptEngine::FindScriptMetadata(std::string_view fullName) const
	{
		uint64_t id = Hash::GenerateFNV(fullName);
		if (m_ScriptMetadata.contains(id))
			return id;

		const auto i = std::ranges::find(m_ScriptMetadata, fullName, [](auto& entry) { return entry.second.FullName; });
		if (i != m_ScriptMetadata.end())
			return i->first;

		return 0;
	}

	const std::unordered_map<uint64_t, ScriptMetadata>& ScriptEngine::GetScripts() const
	{
		return m_ScriptMetadata;
	}

}

