#pragma once

#include "Shark/Core/Base.h"
#include "Shark/Core/stl.h"
#include "Shark/Render/ShaderReflection.h"
#include "Shark/Render/ShaderCompiler/Common.h"

#include <nvrhi/nvrhi.h>

namespace Shark {
	class BindingLayout;
}

template<>
struct magic_enum::customize::enum_range<nvrhi::ShaderType>
{
	static constexpr bool is_flags = true;
};

namespace Shark {

	class Shader : public RefCount
	{
	public:
		static Ref<Shader> Create(Scope<CompilerResult> result, const std::string& name) { return Ref<Shader>::Create(std::move(result), name); }

		const std::string& GetName() const { return m_Name; }
		nvrhi::ShaderHandle GetHandle(nvrhi::ShaderType stage) const;
		Ref<BindingLayout> CreateLayout(std::string name = {}) const;

		void SetLayout(RefArg<BindingLayout> layout);
		auto GetLayout() -> RefArg<BindingLayout>;

		auto GetBindingLayouts()             -> const nvrhi::BindingLayoutVector&;
		auto GetBindingLayoutsCached() const -> const nvrhi::BindingLayoutVector&;
		auto GetReflectionData() const       -> const ShaderReflection& { return m_ReflectionData; }

		LayoutShareMode GetLayoutMode() const { return m_LayoutMode; }

	public:
		Shader(Scope<CompilerResult> result, const std::string& name);
		~Shader();

	private:
		const std::string m_Name;

		ShaderReflection m_ReflectionData;
		std::map<nvrhi::ShaderType, nvrhi::ShaderHandle> m_ShaderHandles;
		Ref<BindingLayout> m_BindingLayout;

		LayoutShareMode m_LayoutMode;
	};

	struct DefaultCompilerOptions
	{
		bool ForceCompile = false;
		bool Optimize = false;
		bool GenerateDebugInfo = false;
	};

	class ShaderLibrary : public RefCount
	{
	private:
		struct LoadArgs
		{
			std::optional<bool> ForceCompile;
			std::optional<bool> Optimize;
			std::optional<bool> GenerateDebugInfo;
		};

	public:
		using ShadersMap = stl::unordered_map<std::string, Ref<Shader>>;
		using LayoutsMap = stl::unordered_map<std::string, Ref<BindingLayout>>;

	public:
		ShaderLibrary();
		~ShaderLibrary();

		void SetCompilerOptions(const DefaultCompilerOptions& defaultOptions) { m_DefaultOptions = defaultOptions; }

		Ref<Shader> Load(const std::filesystem::path& filepath, const LoadArgs& options = {});
		Ref<Shader> Get(std::string_view name);
		Ref<Shader> TryGet(std::string_view name);

		RefArg<BindingLayout> RegisterLayout(std::string name, Ref<Shader> shader);
		RefArg<BindingLayout> GetLayout(std::string_view name);

		bool Exists(std::string_view name) { return m_ShaderMap.contains(name); }
		void Clear();

		ShadersMap& GetShadersMap() { return m_ShaderMap; }
		const ShadersMap& GetShadersMap() const { return m_ShaderMap; }

		ShadersMap::const_iterator begin() const { return m_ShaderMap.cbegin(); }
		ShadersMap::const_iterator end() const { return m_ShaderMap.cend(); }
	private:
		ShadersMap m_ShaderMap;
		LayoutsMap m_LayoutMap;
		DefaultCompilerOptions m_DefaultOptions;
	};

}