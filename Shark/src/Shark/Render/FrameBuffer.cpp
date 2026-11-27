#include "skpch.h"
#include "FrameBuffer.h"

#include "Shark/Render/Renderer.h"
#include "Shark/Render/Image.h"

namespace Shark {

	FrameBuffer::FrameBuffer(const FrameBufferSpecification& specification)
		: m_Specification(specification)
	{
		ImageSpecification imageSpec;
		imageSpec.Width = m_Specification.Width;
		imageSpec.Height = m_Specification.Height;
		imageSpec.Usage = ImageUsage::Attachment;

		auto framebufferDesc = nvrhi::FramebufferDesc();

		for (const auto& attachment : m_Specification.Attachments)
		{
			SK_CORE_VERIFY(ImageUtils::IsDepthFormat(attachment.Format) == false, "Adding the Depth attachment to FrameBufferSpecification::Attachments is no longer supported. Please set FrameBufferSpecification::DepthAttachment instead.");

			auto nextImage = attachment.ExistingImage;

			if (!nextImage)
			{
				imageSpec.Format = attachment.Format;
				imageSpec.DebugName = fmt::format("{}-ColorAttachment-{}", m_Specification.DebugName, m_ColorImages.size());
				nextImage = Image2D::Create(imageSpec);
			}

			m_ColorImages.push_back(nextImage);
			framebufferDesc.addColorAttachment(
				nvrhi::FramebufferAttachment()
					.setTexture(nextImage->GetHandle())
					.setClearOnLoad(attachment.ClearOnLoad)
					.setClearValue(attachment.ClearColor)
			);
		}

		if (const auto& attachment = m_Specification.DepthAttachment;
			attachment.Format != ImageFormat::None)
		{
			m_DepthImage = attachment.ExistingImage;

			if (!m_DepthImage)
			{
				imageSpec.Format = attachment.Format;
				imageSpec.DebugName = fmt::format("{}-DepthAttachment", m_Specification.DebugName);
				m_DepthImage = Image2D::Create(imageSpec);
			}

			framebufferDesc.setDepthAttachment(
				nvrhi::FramebufferAttachment()
					.setTexture(m_DepthImage->GetHandle())
					.setClearOnLoad(attachment.ClearOnLoad)
					.setClearValue(nvrhi::ClearDepthStencilValue{ attachment.ClearDepthValue, attachment.ClearStencilValue })
			);
		}

		auto device = Renderer::GetGraphicsDevice();
		m_FramebufferHandle = device->createFramebuffer(framebufferDesc);

		m_Viewport = nvrhi::Viewport(static_cast<float>(m_Specification.Width), static_cast<float>(m_Specification.Height));
	}

	FrameBuffer::~FrameBuffer()
	{

	}

	Ref<FrameBuffer> FrameBuffer::GetLoadFramebuffer(bool allowCached) const
	{
		// #investigate #renderer should GetloadFramebuffer return this when ClearOnLoad is false
		if (allowCached && m_LoadFramebuffer)
			return m_LoadFramebuffer.GetRef();

		FrameBufferSpecification specification = m_Specification;
		specification.DepthAttachment.ClearOnLoad = false;
		specification.DepthAttachment.ExistingImage = m_DepthImage;

		for (size_t i = 0; i < m_ColorImages.size(); i++)
		{
			specification.Attachments[i].ClearOnLoad = false;
			specification.Attachments[i].ExistingImage = m_ColorImages[i];
		}

		auto load = FrameBuffer::Create(specification);
		m_LoadFramebuffer = load;

		return load;
	}

	void FrameBuffer::Resize(uint32_t width, uint32_t height, bool force)
	{
		if (!force && m_Specification.Width == width && m_Specification.Height == height)
			return;

		m_Specification.Width = width;
		m_Specification.Height = height;
		
		for (Ref<Image2D> attachmentImage : m_ColorImages)
			attachmentImage->Resize(width, height);

		if (m_DepthImage)
			m_DepthImage->Resize(width, height);

		Ref instance = this;
		Renderer::Submit([instance, state = RT_State{ .Width = width, .Height = height }]()
		{
			instance->InvalidateFromState(state);
		});
	}

	RefArg<Image2D> FrameBuffer::GetImage(uint32_t index) const
	{
		return m_ColorImages[index];
	}

	RefArg<Image2D> FrameBuffer::GetDepthImage() const
	{
		return m_DepthImage;
	}

	void FrameBuffer::InvalidateFromState(const RT_State& state)
	{
		auto framebufferDesc = m_FramebufferHandle->getDesc();
		SK_CORE_ASSERT(framebufferDesc.colorAttachments.size() == m_ColorImages.size());

		for (size_t i = 0; i < framebufferDesc.colorAttachments.size(); i++)
			framebufferDesc.colorAttachments[i].texture = m_ColorImages[i]->GetHandle();

		if (m_DepthImage)
			framebufferDesc.depthAttachment.texture = m_DepthImage->GetHandle();

		auto device = Renderer::GetGraphicsDevice();
		m_FramebufferHandle = device->createFramebuffer(framebufferDesc);

		m_Viewport = nvrhi::Viewport(static_cast<float>(state.Width), static_cast<float>(state.Height));

		SK_CORE_TRACE_TAG(Log::Tag::Renderer, "Framebuffer Invalidated from state. '{}' {} ({}:{})", m_Specification.DebugName, fmt::ptr(m_FramebufferHandle.Get()), state.Width, state.Height);

		for (uint32_t i = 0; i < framebufferDesc.colorAttachments.size(); i++)
		{
			nvrhi::ITexture* texture = framebufferDesc.colorAttachments[i].texture;
			SK_CORE_TRACE_TAG(Log::Tag::Renderer, " - [Color {}] '{}' {} ({}:{})", i, texture->getDesc().debugName, fmt::ptr(texture), texture->getDesc().width, texture->getDesc().height);
		}

		if (nvrhi::ITexture* texture = framebufferDesc.depthAttachment.texture)
		{
			SK_CORE_TRACE_TAG(Log::Tag::Renderer, " - [Depth] '{}' {} ({}:{})", texture->getDesc().debugName, fmt::ptr(texture), texture->getDesc().width, texture->getDesc().height);
		}
	}

}
