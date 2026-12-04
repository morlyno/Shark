#pragma once

#include "Shark/Core/Base.h"
#include "Shark/Render/ShaderInputManager.h"

namespace Shark {
	class FrameBuffer;
	class BindingLayout;

	class ConstantBuffer;
	class StorageBuffer;
	class Image2D;
	class Texture2D;
	class TextureCube;
	class Sampler;
}

namespace Shark {

	struct RenderPassSpecification
	{
		Ref<BindingLayout> Layout;
		Ref<FrameBuffer> TargetFramebuffer;
		std::string DebugName;
	};

	class RenderPass : public RefCount
	{
	public:
		static Ref<RenderPass> Create(const RenderPassSpecification& specification) { return Ref<RenderPass>::Create(specification); }

		void Bake();
		bool Validate() const;
		void Update();
		void UpdateDescriptors();

		void SetInput(std::string_view name, RefArg<ConstantBuffer> constantBuffer);
		void SetInput(std::string_view name, RefArg<StorageBuffer> storageBuffer);
		void SetInput(std::string_view name, RefArg<Image2D> image, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Texture2D> image, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<TextureCube> textureCube, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Sampler> sampler, uint32_t arrayIndex = 0);

		RefArg<Image2D> GetOutput(uint32_t index) const;
		RefArg<Image2D> GetDepthOutput() const;

		RefArg<BindingLayout> GetLayout() const;
		RefArg<FrameBuffer> GetTargetFramebuffer() const;
		void SetTargetFramebuffer(Ref<FrameBuffer> targetFramebuffer);

		const ShaderInputManager& GetInputManager() const { return m_InputManager; }
		const RenderPassSpecification& GetSpecification() const { return m_Specification; }

	public:
		RenderPass(const RenderPassSpecification& specification);
		~RenderPass();

	private:
		RenderPassSpecification m_Specification;
		ShaderInputManager m_InputManager;
	};

}
