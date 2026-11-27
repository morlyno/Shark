#pragma once

#include "Shark/Core/Base.h"
#include "Shark/Render/TextureCommon.h"

#include <nvrhi/nvrhi.h>

namespace Shark {
	class Image2D;
}

namespace Shark {

	struct ClearColor
	{
		nvrhi::ClearColorValue Value;

		ClearColor() = default;
		ClearColor(nvrhi::ClearColorValue value) : Value(value) {}

		ClearColor(const glm::vec4& value)  : Value(nvrhi::ClearColorValue{ .float32 = { value.r, value.g, value.b, value.a } }) {}
		ClearColor(const glm::ivec4& value) : Value(nvrhi::ClearColorValue{ .int32 = { value.r, value.g, value.b, value.a } }) {}
		ClearColor(const glm::uvec4& value) : Value(nvrhi::ClearColorValue{ .uint32 = { value.r, value.g, value.b, value.a } }) {}

		ClearColor(float    r, float    g, float    b, float    a) : Value(nvrhi::ClearColorValue{ .float32 = { r, g, b, a } }) {}
		ClearColor(uint32_t r, uint32_t g, uint32_t b, uint32_t a) : Value(nvrhi::ClearColorValue{ .uint32  = { r, g, b, a } }) {}

		operator nvrhi::ClearValue() const { return Value; }
	};

	struct FrameBufferAttachment
	{
		ImageFormat Format;
		Ref<Image2D> ExistingImage;

		bool       ClearOnLoad = true;
		ClearColor ClearColor  = {};

		FrameBufferAttachment(ImageFormat format)
			: Format(format) {}
	};

	struct DepthStencilAttachment
	{
		ImageFormat Format;
		Ref<Image2D> ExistingImage;

		bool     ClearOnLoad       = true;
		float    ClearDepthValue   = 1.0f;
		uint32_t ClearStencilValue = 0;

		DepthStencilAttachment(ImageFormat format)
			: Format(format) {}
	};

	struct FrameBufferSpecification
	{
		uint32_t Width = 0, Height = 0;
		std::vector<FrameBufferAttachment> Attachments;
		DepthStencilAttachment DepthAttachment = ImageFormat::None;

		void ClearOnLoad(bool clear)             { ClearColorOnLoad(clear); ClearDepthOnLoad(clear); }
		void ClearDepthOnLoad(bool clear)        { DepthAttachment.ClearOnLoad = clear; }
		void ClearColorOnLoad(bool clear)        { std::ranges::fill(Attachments | std::views::transform(&FrameBufferAttachment::ClearOnLoad), clear); }
		void ClearColor(const ClearColor& value) { std::ranges::fill(Attachments | std::views::transform(&FrameBufferAttachment::ClearColor), value); }

		bool IsSwapChainTarget = false;

		std::string DebugName;
	};

	class FrameBuffer : public RefCount
	{
	public:
		static Ref<FrameBuffer> Create(const FrameBufferSpecification& specification) { return Ref<FrameBuffer>::Create(specification); }
		Ref<FrameBuffer> GetLoadFramebuffer(bool allowCached = true) const;

		void Resize(uint32_t width, uint32_t height, bool force = false);

		RefArg<Image2D> GetImage(uint32_t index) const;
		RefArg<Image2D> GetDepthImage() const;
		bool HasDepthAtachment() const { return m_DepthImage != nullptr; }

		nvrhi::FramebufferHandle GetHandle() const { return m_FramebufferHandle; }
		const nvrhi::Viewport& GetViewport() const { return m_Viewport; }
		const nvrhi::FramebufferInfo& GetFramebufferInfo() const { return m_FramebufferHandle->getFramebufferInfo(); }
		const FrameBufferSpecification& GetSpecification() const { return m_Specification; }

		uint32_t GetAttachmentCount() const { return static_cast<uint32_t>(m_ColorImages.size()); }

	public:
		FrameBuffer(const FrameBufferSpecification& specification);
		~FrameBuffer();

	private:
		struct RT_State
		{
			uint32_t Width, Height;
		};

		void InvalidateFromState(const RT_State& state);

	public:
		FrameBufferSpecification m_Specification;

		Ref<Image2D> m_DepthImage;
		nvrhi::static_vector<Ref<Image2D>, nvrhi::c_MaxRenderTargets> m_ColorImages;

		nvrhi::FramebufferHandle m_FramebufferHandle;
		nvrhi::Viewport m_Viewport;

		mutable Weak<FrameBuffer> m_LoadFramebuffer;
	};

}