#include "skpch.h"
#include "Shader.h"

#include "Shark/Render/DeviceManager.h"
#include "Shark/Render/Renderer.h"
#include "Shark/Render/BindingLayout.h"
#include "Shark/Render/ShaderCompiler/ShaderCompiler.h"

#include "Shark/Debug/Profiler.h"

namespace Shark {

	Shader::Shader(Scope<CompilerResult> result, const std::string& name)
		: m_Name(name)
	{
		SK_PROFILE_FUNCTION();

		m_ReflectionData = result->Reflection;
		m_LayoutMode = result->LayoutMode;

		auto deviceManager = Renderer::GetDeviceManager();
		auto device = deviceManager->GetDevice();

		const auto& platformBinary = result->PlatformBinary.at(deviceManager->GetGraphicsAPI());

		for (const auto& [stage, binary] : platformBinary)
		{
			auto shaderDesc = nvrhi::ShaderDesc()
				.setShaderType(stage)
				.setDebugName(m_Name);

			nvrhi::ShaderHandle shader = device->createShader(shaderDesc, binary.Data, binary.Size);
			m_ShaderHandles[stage] = shader;
		}
	}

	Shader::~Shader()
	{
	}

	nvrhi::ShaderHandle Shader::GetHandle(nvrhi::ShaderType stage) const
	{
		if (m_ShaderHandles.contains(stage))
			return m_ShaderHandles.at(stage);
		return nullptr;
	}

	Ref<BindingLayout> Shader::CreateLayout(std::string name) const
	{
		if (name.empty())
			name = GetName();

		return Ref<BindingLayout>::Create(m_ReflectionData, m_LayoutMode, std::move(name));
	}

	void Shader::SetLayout(RefArg<BindingLayout> layout)
	{
		m_BindingLayout = layout;
	}

	auto Shader::GetLayout() -> RefArg<BindingLayout>
	{
		if (!m_BindingLayout)
		{
			m_BindingLayout = CreateLayout();
			m_BindingLayout->Compatible(this);
		}

		return m_BindingLayout;
	}

	auto Shader::GetBindingLayouts() -> const nvrhi::BindingLayoutVector&
	{
		return GetLayout()->GetHandle();
	}

	auto Shader::GetBindingLayoutsCached() const -> const nvrhi::BindingLayoutVector&
	{
		SK_CORE_VERIFY(m_BindingLayout, "Binding layout was not created. Call GetLayout, SetLayout or GetBindingLayouts before");
		return m_BindingLayout->GetHandle();
	}

	//////////////////////////////////////////////////////////////////////////
	//// Shader Library
	//////////////////////////////////////////////////////////////////////////

	ShaderLibrary::ShaderLibrary()
	{

	}

	ShaderLibrary::~ShaderLibrary()
	{
	}

	Ref<Shader> ShaderLibrary::Load(const std::filesystem::path& filepath, const LoadArgs& options)
	{
		SK_PROFILE_FUNCTION();

		CompilerOptions compilerOptions;
		compilerOptions.Force = options.ForceCompile.value_or(m_DefaultOptions.ForceCompile);
		compilerOptions.Optimize = options.Optimize.value_or(m_DefaultOptions.Optimize);
		compilerOptions.GenerateDebugInfo = options.GenerateDebugInfo.value_or(m_DefaultOptions.GenerateDebugInfo);

		ShaderCompiler compiler(filepath, compilerOptions);
		if (!compiler.Reload())
			return nullptr;

		Scope<CompilerResult> result;
		compiler.GetResult(result);

		auto shader = Shader::Create(std::move(result), compiler.GetName());

		SK_CORE_VERIFY(!Exists(shader->GetName()));
		m_ShaderMap[shader->GetName()] = shader;
		return shader;
	}

	Ref<Shader> ShaderLibrary::Get(std::string_view name)
	{
		SK_CORE_VERIFY(Exists(name), "The shader {} is not loaded!", name);
		return m_ShaderMap.at(name);
	}

	Ref<Shader> ShaderLibrary::TryGet(std::string_view name)
	{
		if (Exists(name))
			return m_ShaderMap.at(name);
		return nullptr;
	}

	RefArg<BindingLayout> ShaderLibrary::RegisterLayout(std::string name, Ref<Shader> shader)
	{
		if (m_LayoutMap.contains(name))
		{
			SK_CORE_ERROR_TAG(Log::Tag::Renderer, "ShaderLibrary.RegisterLayout called with already registered name '{}'. Continue with registered layout");
			return m_LayoutMap.at(name);
		}

		auto& layout = m_LayoutMap[name];
		layout = shader->CreateLayout(std::move(name));
		return layout;
	}

	RefArg<BindingLayout> ShaderLibrary::GetLayout(std::string_view name)
	{
		SK_CORE_ASSERT(m_LayoutMap.contains(name) == true);
		return m_LayoutMap.at(name);
	}

	void ShaderLibrary::Clear()
	{
		m_ShaderMap.clear();
		m_LayoutMap.clear();
	}

}