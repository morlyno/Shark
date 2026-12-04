#pragma once

#include "Shark/Core/Base.h"

#include "Shark/Render/ShaderReflection.h"
#include "Shark/Render/DescriptorSetManager.h"

#include <nvrhi/nvrhi.h>

namespace Shark {
	class BindingLayout;
	class BindingLayoutSubset;

	class RendererResource;
	class ConstantBuffer;
	class StorageBuffer;
	class Sampler;
	class ViewableResource;
	class Image2D;
	class ImageView;
	class Texture2D;
	class TextureCube;
}

namespace Shark {

#if 0
	// Defined in DescriptorSetManager.h
	struct InputViewArgs
	{
		std::optional<nvrhi::Format>                Format;
		std::optional<nvrhi::TextureDimension>      Dimension;
		std::optional<nvrhi::TextureSubresourceSet> SubresourceSet;
	};
#endif

	enum class RenderInputType : uint8_t
	{
		None = 0,
		ConstantBuffer,
		StorageBuffer,
		Sampler,
		Viewable,
		Image2D,
		ImageView,
		Texture2D,
		TextureCube
	};

	struct InputResource
	{
		Ref<RendererResource> Item;
		RenderInputType       Type = RenderInputType::None;
		InputViewArgs         ViewArgs;
	};

	struct BindingSetInput
	{
		ShaderInputType Type = ShaderInputType::None;
		std::vector<InputResource> Items;

		bool IsSame(uint32_t arrayIndex, Ref<RendererResource> resource, const InputViewArgs& viewArgs = {}) const;

		BindingSetInput() = default;
		BindingSetInput(ShaderInputType type, size_t arraySize);
	};

	struct InputUpdate
	{
		GraphicsBinding       Binding;
		uint32_t              ArrayIndex;
		Ref<RendererResource> Input;
		RenderInputType       Type;

		InputViewArgs         ViewArgs;
	};

#if TODO
	struct InputUpdatePacked
	{
		Ref<RendererResource> Input;
		uint32_t Slot;
		uint32_t ArrayElement;
		
		uint8_t                 Set;
		RenderInputType         Type : 8;
		nvrhi::Format           Format : 8;
		nvrhi::TextureDimension Dimension : 8;

		nvrhi::TextureSubresourceSet SubresourceSet;

		bool HasFormat;
		bool HasDimension;
		bool HasSubresourceSet;
	};
#endif

	struct ShaderInputManagerSpecification
	{
		Ref<BindingLayout> Layout;

		uint32_t StartSet = 1;
		uint32_t EndSet = nvrhi::c_MaxBindingLayouts;

		std::string DebugName;
	};

	// 
	// ActiveThread:
	//  - SetInput
	//  - Package
	//  - PrepareAll
	//  - Validate
	// 
	//  - GetUpdates
	// 
	// RenderThread:
	//  - Update (with updates from package)
	// 
	// Optional use DescriptorSetManager on the Render Thread
	// 

	class ShaderInputManager
	{
	public:
		ShaderInputManager();
		ShaderInputManager(const ShaderInputManagerSpecification& specification);
		~ShaderInputManager();

		void Initialize(const ShaderInputManagerSpecification& specification);

		bool Package(std::vector<InputUpdate>& outUpdates);
		void PrepareAll();

		void Update(std::span<const InputUpdate> updates, bool force = false);
		bool Validate() const;

		void SetInput(std::string_view name, RefArg<ConstantBuffer>   constantBuffer, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<StorageBuffer>    storageBuffer,  uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<ViewableResource> viewable,       uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Image2D>          image,          uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<ImageView>        imageView,      uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Texture2D>        texture,        uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<TextureCube>      textureCube,    uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Sampler>          sampler,        uint32_t arrayIndex = 0);

		void SetInput(std::string_view name, RefArg<ViewableResource> viewable,    const InputViewArgs& viewArgs, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Image2D>          image,       const InputViewArgs& viewArgs, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<ImageView>        imageView,   const InputViewArgs& viewArgs, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<Texture2D>        texture,     const InputViewArgs& viewArgs, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<TextureCube>      textureCube, const InputViewArgs& viewArgs, uint32_t arrayIndex = 0);

		uint32_t GetUpdateCount() const { return static_cast<uint32_t>(m_Updates.size()); }
		uint32_t GetInputCount() const { return m_InputCount; }

		uint32_t GetStartSet() const { return m_Specification.StartSet; }
		uint32_t GetEndSet() const { return m_Specification.EndSet; }
		nvrhi::BindingSetHandle GetHandle(uint32_t set) const { return m_Handles[set]; }

		RefArg<BindingLayout> GetLayout() const { return m_Specification.Layout; }

	private:
		void SetInput(std::string_view name, Ref<RendererResource> resource, RenderInputType type, const InputViewArgs& viewArgs, uint32_t arrayIndex);
		bool IsWritable(const InputResource& input) const;

	private:
		template<typename T>
		using LayoutArray = std::array<T, nvrhi::c_MaxBindingLayouts>;

	private:
		ShaderInputManagerSpecification m_Specification;
		bool m_EnableValidation = false;
		uint32_t m_SetCount = 0;
		uint32_t m_InputCount = 0;

		Scope<BindingLayoutSubset> m_LayoutSubset;
		LayoutArray<Scope<DescriptorSetManager>> m_Managers;
		LayoutArray<nvrhi::BindingSetHandle> m_Handles;

		std::map<GraphicsBinding, BindingSetInput> m_Inputs;
		std::vector<InputUpdate> m_Updates;

	};

}
