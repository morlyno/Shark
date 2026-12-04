#pragma once

#include "Shark/Core/Base.h"
#include "Shark/Render/ShaderInputManager.h"

namespace Shark {
	class BindingLayout;

	class ConstantBuffer;
	class StorageBuffer;
	class Image2D;
	class Image2D;
	class Texture2D;
	class TextureCube;
	class Sampler;
}

namespace Shark {

	struct ComputePassSpecification
	{
		Ref<BindingLayout> Layout;
		std::string DebugName;
	};

	class ComputePass : public RefCount
	{
	public:
		static Ref<ComputePass> Create(const ComputePassSpecification& specification) { return Ref<ComputePass>::Create(specification); }
		static Ref<ComputePass> Create(RefArg<BindingLayout> layout, const std::string& debugName = {}) { return Ref<ComputePass>::Create(layout, debugName); }

	public:
		void Bake();
		void Update();
		bool Validate() const;

		void SetInput(std::string_view name, RefArg<ConstantBuffer> constantBuffer);
		void SetInput(std::string_view name, RefArg<StorageBuffer> storageBuffer);
		void SetInput(std::string_view name, RefArg<Image2D> image, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Image2D> image, const nvrhi::TextureSubresourceSet& subresource, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Texture2D> image, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<TextureCube> textureCube, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Sampler> sampler, uint32_t arrayIndex = 0);

		const ShaderInputManager& GetInputManager() const { return m_InputManager; }
		const ComputePassSpecification& GetSpecification() const { return m_Specification; }
		RefArg<BindingLayout> GetLayout() const { return m_Specification.Layout; }

	public:
		ComputePass(const ComputePassSpecification& specification);
		ComputePass(RefArg<BindingLayout> layout, const std::string& debugName);
		~ComputePass();

	private:
		ComputePassSpecification m_Specification;
		ShaderInputManager m_InputManager;

	};

}
