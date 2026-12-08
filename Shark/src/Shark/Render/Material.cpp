#include "skpch.h"
#include "Material.h"

#include "Shark/Render/Renderer.h"
#include "Shark/Render/Shader.h"
#include "Shark/Render/BindingLayout.h"

#include "Shark/Render/Image.h"
#include "Shark/Render/Texture.h"
#include "Shark/Render/ConstantBuffer.h"

namespace Shark {

	namespace utils {

		static std::string GetMaterialName(std::string name)
		{
			if (name.empty())
				return "<UNNAMED>";

			return std::move(name);
		}

	}

	MaterialResourceInfo MaterialResourceInfo::None()
	{
		return {};
	}

	MaterialResourceInfo MaterialResourceInfo::PBR()
	{
		MaterialResourceInfo info;
		info.Buffers.push_back({ .Name = "u_MaterialUniforms", .StructSize = 32 });
		return info;
	}

	Material::Material(RefArg<BindingLayout> layout, const MaterialResourceInfo& resourceInfo, std::string name)
		:
		m_Name(utils::GetMaterialName(std::move(name))),
		m_Layout(layout),
		m_InputManager({ .Layout = layout, .StartSet = 0, .EndSet = 0, .DebugName = m_Name })
	{
		SK_CORE_VERIFY(m_Layout->GetShareMode() != LayoutShareMode::PassOnly);

		if (!m_Layout->ContainsSet(0))
			return;

		auto& set = m_Layout->GetSet(0);

		for (const auto& buffer : resourceInfo.Buffers)
		{
			auto constantBuffer = ConstantBuffer::Create(buffer.StructSize, fmt::format("{}.{}", m_Name, buffer.Name));
			m_ConstantBuffers[buffer.Name] = constantBuffer;
			m_InputManager.SetInput(buffer.Name, constantBuffer);
		}

		SK_CORE_TRACE_TAG(Log::Tag::Renderer, "Material '{}' created", m_Name);
	}

	Material::~Material()
	{

	}

	void Material::Bake()
	{
		std::vector<InputUpdate> updates;
		m_InputManager.Package(updates);

		Ref instance = this;
		Renderer::Submit([instance, temp = std::move(updates)]()
		{
			instance->m_InputManager.Update(temp, true);
		});
	}

	void Material::MT_Bake()
	{
		std::vector<InputUpdate> updates;
		m_InputManager.Package(updates);

		Ref instance = this;
		Renderer::MT::Submit([instance, temp = std::move(updates)]()
		{
			instance->m_InputManager.Update(temp, true);
		});
	}

	void Material::Update()
	{
		std::vector<InputUpdate> updates;
		if (!m_InputManager.Package(updates))
			return; // No update needed

		Ref instance = this;
		Renderer::Submit([instance, temp = std::move(updates)]()
		{
			instance->m_InputManager.Update(temp);
		});
	}

	bool Material::Validate() const
	{
		return m_InputManager.Validate();
	}

	void Material::Set(std::string_view name, RefArg<Image2D> image, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, image, arrayIndex);
	}

	void Material::Set(std::string_view name, RefArg<Texture2D> texture, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, texture, arrayIndex);
	}

	void Material::Set(std::string_view name, RefArg<TextureCube> textureCube, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, textureCube, arrayIndex);
	}

	void Material::Set(std::string_view name, RefArg<Sampler> sampler, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, sampler, arrayIndex);
	}

	void Material::SetInput(std::string_view name, RefArg<ViewableResource> viewable, const InputViewArgs& viewArgs, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, viewable, viewArgs, arrayIndex);
	}

	void Material::SetInput(std::string_view name, RefArg<TextureCube> textureCube, const InputViewArgs& viewArgs, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, textureCube, viewArgs, arrayIndex);
	}

	void Material::Write(RefArg<RenderCommandBuffer> commandBuffer, std::string_view name, BufferHandle data)
	{
		auto buffer = GetInputBuffer(name);
		if (!buffer)
			return;

		Renderer::WriteBuffer(commandBuffer, buffer, std::move(data));
	}

	auto Material::GetInputBuffer(std::string_view name) -> RefArg<ConstantBuffer>
	{
		const auto i = m_ConstantBuffers.find(name);
		if (i == m_ConstantBuffers.end())
		{
			SK_CORE_WARNING_TAG(Log::Tag::Renderer, "[Material '{}'] Input '{}' not found", m_Name, name);
			return nullptr;
		}

		return i->second;
	}

}
