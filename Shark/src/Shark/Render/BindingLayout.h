#pragma once

#include "Shark/Core/Base.h"

#include "Shark/Render/ShaderReflection.h"

#include <map>

namespace Shark {
	class Shader;
	using ShaderTypeFlags = Enum::Flags<nvrhi::ShaderType>;
}

namespace Shark {

	enum class DescriptorSetFlag
	{
		None = 0,
		PreBacked = BIT(1)
	};
	using DescriptorSetFlags = Enum::Flags<DescriptorSetFlag>;

	struct DescriptorInfo
	{
		std::string Name;
		uint32_t Set;
		uint32_t Slot;
		uint32_t Count;
		ShaderInputType Type;
		GraphicsResourceType GraphicsType;
	};

	class DescriptorSetLayout;

	class BindingLayout : public RefCount
	{
	public:
		using Set = DescriptorSetLayout;
		using Info = DescriptorInfo;
		using InfoRefMap = std::unordered_map<std::string_view, const Info*>;

		static constexpr uint32_t MaxLayouts = nvrhi::c_MaxBindingLayouts;

	public:
		BindingLayout(const ShaderReflection& reflection, LayoutShareMode shareMode, std::string name = {});

		BindingLayout(const BindingLayout&) = delete;
		BindingLayout& operator=(const BindingLayout&) = delete;

		bool Compatible(RefArg<Shader> shader, uint8_t setsToCheck = 0xff) const;
		bool Compatible(RefArg<Shader> shader, std::string* outSummary, uint8_t setsToCheck = 0xff) const;

		void Bake();
		auto GetHandle() const             -> const nvrhi::BindingLayoutVector&;
		auto GetHandle(uint32_t set) const -> nvrhi::BindingLayoutHandle;
		auto GetShareMode() const          -> LayoutShareMode;
		auto GetPushConstant() const       -> const ShaderResource::PushConstant&;
		auto GetName() const               -> const std::string&;

		bool HasPushConstant() const;
		bool ContainsSet(uint32_t set) const;
		uint32_t GetSetCount() const;
		uint32_t GetSetIndex(uint32_t set) const;
		uint32_t GetStartSet() const;
		uint32_t GetEndSet() const;

		Set& AddSet(uint32_t set, ShaderTypeFlags defaultVisibility = nvrhi::ShaderType::None);
		Set& GetSet(uint32_t set);
		const Set& GetSet(uint32_t set) const;

		auto FindInfo(std::string_view name) const -> const Info*;
		auto GetInfos() const                      -> const InfoRefMap&;

	private:
		std::string m_Name;
		nvrhi::BindingLayoutVector  m_Layout;
		std::array<int, MaxLayouts> m_Mapping;

		uint32_t m_StartSet = 0;
		uint32_t m_EndSet   = MaxLayouts;

		std::map<uint32_t, Set> m_Sets;
		std::optional<ShaderResource::PushConstant> m_PushConstant;
		InfoRefMap m_ShaderInfo;
		LayoutShareMode m_ShareMode;
	};

	class DescriptorSetLayout
	{
	public:
		using Info = DescriptorInfo;
		using InfoMap = std::unordered_map<std::string_view, Info>;

	public:
		DescriptorSetLayout() = default;
		DescriptorSetLayout(uint32_t set, ShaderTypeFlags visibility = nvrhi::ShaderType::None, DescriptorSetFlags flags = DescriptorSetFlag::None);

		DescriptorSetLayout(const DescriptorSetLayout& other);
		DescriptorSetLayout& operator=(const DescriptorSetLayout& other);

		DescriptorSetLayout(DescriptorSetLayout&&) = default;
		DescriptorSetLayout& operator=(DescriptorSetLayout&&) = default;

		void Bake(ShaderResource::PushConstant* pushConstant = nullptr, bool force = false);

		auto GetHandle() const                     -> nvrhi::BindingLayoutHandle;
		auto ConvertToSetDesc() const              -> nvrhi::BindingSetDesc;

		auto GetInfos() const                      -> const InfoMap&;
		auto FindInfo(std::string_view name) const -> const Info*;
		bool Contains(std::string_view name) const;

		bool HasFlag(DescriptorSetFlag flag) const;
		auto GetVisibility() const -> ShaderTypeFlags;
		DescriptorSetLayout& SetVisibility(ShaderTypeFlags visibility);
		DescriptorSetLayout& SetFlag(DescriptorSetFlag flag, bool set = true);
		DescriptorSetLayout& Add(std::string name, ShaderInputType type, uint32_t slot, uint32_t count);
		
		void MarkPrebacked(uint64_t prebackedID);
		uint64_t GetPrebackedID() const;

	private:
		ShaderTypeFlags    m_Visibility    = nvrhi::ShaderType::None;
		DescriptorSetFlags m_Flags         = DescriptorSetFlag::None;
		uint32_t           m_DescriptorSet = 0;
		uint64_t           m_PrebackedID  = 0;

		nvrhi::BindingLayoutHandle m_Handle;
		InfoMap m_Info;
	};

	class BindingLayoutSubset
	{
	public:
		using Set        = DescriptorSetLayout;
		using Info       = DescriptorInfo;
		using SetRefMap  = std::unordered_map<uint32_t, const Set*>;
		using InfoRefMap = std::unordered_map<std::string_view, const Info*>;

	public:
		BindingLayoutSubset(Ref<BindingLayout> layout);
		BindingLayoutSubset(Ref<BindingLayout> layout, uint8_t setMask);
		BindingLayoutSubset(Ref<BindingLayout> layout, uint32_t startSet, uint32_t endSet);

		bool ContainsSet(uint32_t set) const;

		bool AddSet(uint32_t set);
		Set& GetSet(uint32_t set);
		const Set& GetSet(uint32_t set) const;

		auto FindInfo(std::string_view name) const -> const Info*;
		auto GetInfos() const -> const InfoRefMap&;

	private:
		Ref<BindingLayout> m_Layout;

		SetRefMap m_Sets;
		InfoRefMap m_Info;
		uint8_t m_SetMask = 0;
	};

}
