#include "skpch.h"
#include "RenderPass.h"

#include "Shark/Render/Renderer.h"
#include "Shark/Render/BindingLayout.h"
#include "Shark/Render/FrameBuffer.h"
#include "Shark/Render/Image.h"
#include "Shark/Render/Texture.h"
#include "Shark/Render/ConstantBuffer.h"
#include "Shark/Render/StorageBuffer.h"

namespace Shark {

	RenderPass::RenderPass(const RenderPassSpecification& specification)
		: m_Specification(specification)
	{
		const auto layoutMode = m_Specification.Layout->GetShareMode();
		if (layoutMode == LayoutShareMode::MaterialOnly)
			return;

		ShaderInputManagerSpecification inputManagerSpec;
		inputManagerSpec.Layout = m_Specification.Layout;
		inputManagerSpec.DebugName = m_Specification.DebugName;
		if (layoutMode == LayoutShareMode::PassOnly)
			inputManagerSpec.StartSet = 0;

		m_InputManager.Initialize(inputManagerSpec);
	}

	RenderPass::~RenderPass()
	{

	}

	void RenderPass::Bake()
	{
		std::vector<InputUpdate> updates;
		m_InputManager.Package(updates);

		SK_CORE_ASSERT(!updates.empty());

		Ref instance = this;
		Renderer::Submit([instance, temp = std::move(updates)]()
		{
			instance->m_InputManager.Update(temp, true);
		});
	}

	bool RenderPass::Validate() const
	{
		return m_InputManager.Validate();
	}

	void RenderPass::Update()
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

	void RenderPass::UpdateDescriptors()
	{
		m_InputManager.PrepareAll();
		Bake(); // Force updates
	}

	void RenderPass::SetInput(std::string_view name, RefArg<ConstantBuffer> constantBuffer)
	{
		m_InputManager.SetInput(name, constantBuffer);
	}

	void RenderPass::SetInput(std::string_view name, RefArg<StorageBuffer> storageBuffer)
	{
		m_InputManager.SetInput(name, storageBuffer);
	}

	void RenderPass::SetInput(std::string_view name, RefArg<Image2D> image, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, image, arrayIndex);
	}

	void RenderPass::SetInput(std::string_view name, RefArg<Texture2D> texture, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, texture, arrayIndex);
	}

	void RenderPass::SetInput(std::string_view name, RefArg<TextureCube> textureCube, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, textureCube, arrayIndex);
	}

	void RenderPass::SetInput(std::string_view name, RefArg<Sampler> sampler, uint32_t arrayIndex)
	{
		m_InputManager.SetInput(name, sampler, arrayIndex);
	}

	RefArg<Image2D> RenderPass::GetOutput(uint32_t index) const
	{
		return m_Specification.TargetFramebuffer->GetImage(index);
	}

	RefArg<Image2D> RenderPass::GetDepthOutput() const
	{
		return m_Specification.TargetFramebuffer->GetDepthImage();
	}

	RefArg<BindingLayout> RenderPass::GetLayout() const
	{
		return m_Specification.Layout;
	}

	RefArg<FrameBuffer> RenderPass::GetTargetFramebuffer() const
	{
		return m_Specification.TargetFramebuffer;
	}

	void RenderPass::SetTargetFramebuffer(Ref<FrameBuffer> targetFramebuffer)
	{
		m_Specification.TargetFramebuffer = targetFramebuffer;
	}

}
