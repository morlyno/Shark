#pragma once

#include "Shark/Core/Base.h"
#include "Shark/Render/ShaderReflection.h"

#include <nvrhi/nvrhi.h>

namespace Shark {
	class BindingLayout;
	class DescriptorSetLayout;
	struct DescriptorInfo;
}

namespace Shark {

	struct InputViewArgs
	{
		std::optional<nvrhi::Format>                Format;
		std::optional<nvrhi::TextureDimension>      Dimension;
		std::optional<nvrhi::TextureSubresourceSet> SubresourceSet;

		bool operator==(const InputViewArgs&) const = default;
	};

	struct DescriptorArgs
	{
		std::optional<nvrhi::TextureSubresourceSet> Subresource;
		std::optional<nvrhi::Format> Format;
	};

	struct InputKey
	{
		uint32_t Slot;
		GraphicsResourceType Type;
		uint32_t ArrayIndex = 0;

		InputKey WithIndex(uint32_t arrayIndex) const { return { Slot, Type, arrayIndex }; }
		InputKey& SetIndex(uint32_t arrayIndex) { ArrayIndex = arrayIndex; return *this; }
	};

	class DescriptorSetManager
	{
	public:
		DescriptorSetManager(Ref<BindingLayout> layout, uint32_t set, const std::string& debugName = {});
		~DescriptorSetManager();

		void Bake();
		bool Validate();
		bool Update(bool force = false);

		nvrhi::BindingSetHandle GetHandle() const { return m_Handle; }

		void SetModified() { m_Pending = true; }
		InputKey GetInputKey(std::string_view name, uint32_t arrayIndex = 0);
		nvrhi::BindingSetItem* GetDescriptor(uint32_t slot, GraphicsResourceType registertype, uint32_t arrayIndex);
		nvrhi::BindingSetItem* GetSamplerDescriptor(uint32_t slot, GraphicsResourceType registertype, uint32_t arrayIndex);

		nvrhi::BindingSetItem* GetDescriptor(std::string_view name);
		nvrhi::BindingSetItem* GetDescriptor(std::string_view name, uint32_t arrayIndex);
		void SetDescriptor(std::string_view name, const nvrhi::BindingSetItem& descriptor);
		void SetDescriptor(std::string_view name, const nvrhi::TextureSubresourceSet& subresource);
		void SetDescriptor(std::string_view name, const nvrhi::TextureSubresourceSet& subresource, nvrhi::Format format, nvrhi::TextureDimension dimension);

		void SetDescriptor(const InputKey& key, const InputViewArgs& viewArgs);
		void SetDescriptor(const InputKey& key, const nvrhi::TextureSubresourceSet& subresource, nvrhi::Format format, nvrhi::TextureDimension dimension);

		void SetFormat(std::string_view name, nvrhi::Format format)                                 { SetDescriptor(GetInputKey(name), { .Format = format }); }
		void SetDimension(std::string_view name, nvrhi::TextureDimension dimension)                 { SetDescriptor(GetInputKey(name), { .Dimension = dimension }); }
		void SetSubresource(std::string_view name, const nvrhi::TextureSubresourceSet& subresource) { SetDescriptor(GetInputKey(name), { .SubresourceSet = subresource }); }

		void SetInput(std::string_view name, nvrhi::BufferHandle buffer,   uint32_t arrayIndex);
		void SetInput(std::string_view name, nvrhi::TextureHandle texture, uint32_t arrayIndex);
		void SetInput(std::string_view name, nvrhi::SamplerHandle sampler, uint32_t arrayIndex);
		void SetInput(std::string_view name, nvrhi::SamplerHandle sampler, uint32_t arrayIndex, bool textureSampler);

		void SetInput(const InputKey& key, nvrhi::ResourceHandle resource, bool isTextureSampler = false);
		
	public:
		const DescriptorInfo* GetInputInfo(uint32_t slot, GraphicsResourceType graphicsType) const;

	private:
		std::optional<uint32_t> GetInputIndex(std::string_view name) const;

		std::pair<GraphicsResourceType, uint32_t> GetBindingFromIndex(uint32_t index) const;
		
		uint32_t GetIndexFor(const DescriptorInfo* info) const;
		uint32_t GetIndexFor(const DescriptorInfo* info, uint32_t arrayIndex, bool isTextureSampler = false) const;
		uint32_t GetIndexFor(const InputKey& key, bool isTextureSampler = false) const;

	private:
		uint32_t m_DescriptorSetIndex;
		Ref<BindingLayout> m_Layout;
		DescriptorSetLayout* m_Set = nullptr;
		std::string m_DebugName;

		bool m_Pending = false;

		nvrhi::BindingSetHandle m_Handle;
		nvrhi::BindingSetDesc m_Descriptors;

		std::map<std::pair<GraphicsResourceType, uint32_t>, const DescriptorInfo*> m_InputInfos;
		std::map<std::pair<GraphicsResourceType, uint32_t>, uint32_t> m_InputIndex;
	};

}
