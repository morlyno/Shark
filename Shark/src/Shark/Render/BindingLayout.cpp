#include "skpch.h"
#include "BindingLayout.h"

#include "Shark/Render/Renderer.h"
#include "Shark/Render/Shader.h"

#include "Shark/Utils/Utilities.h"

namespace Shark {

	namespace utils {

		static GraphicsResourceType GetGraphicsTypeFromInputType(ShaderInputType type)
		{
			switch (type)
			{
				case ShaderInputType::None:           return GraphicsResourceType::None;
				case ShaderInputType::ConstantBuffer: return GraphicsResourceType::ConstantBuffer;
				case ShaderInputType::StorageBuffer:  return GraphicsResourceType::ShaderResourceView;
				case ShaderInputType::Image:          return GraphicsResourceType::ShaderResourceView;
				case ShaderInputType::StorageImage:   return GraphicsResourceType::UnorderedAccessView;
				case ShaderInputType::Sampler:        return GraphicsResourceType::Sampler;

				case ShaderInputType::Texture:        return GraphicsResourceType::ShaderResourceView;
			}

			SK_CORE_VERIFY(false, "Invalid ShaderInputType");
			return GraphicsResourceType::None;
		}

	}

	BindingLayout::BindingLayout(const ShaderReflection& reflection, LayoutShareMode shareMode, std::string name)
		: m_PushConstant(reflection.PushConstant), m_ShareMode(shareMode), m_Name(std::move(name))
	{
		m_StartSet = MaxLayouts;
		m_EndSet   = 0;

		for (uint32_t descriptorSet = 0; descriptorSet < reflection.BindingLayouts.size(); descriptorSet++)
		{
			Set*  set    = nullptr;
			auto& layout = reflection.BindingLayouts[descriptorSet];

			if (!layout.Name.empty())
			{
				if (auto prebacked = Renderer::GetPrebackedLayout(layout.Name))
				{
					m_Sets.emplace(descriptorSet, *prebacked);
					set = &m_Sets.at(descriptorSet);
				}
				else
				{
					SK_CORE_WARNING_TAG(Log::Tag::Renderer, "Unknown prebacked set '{}'. Creating layout local", layout.Name);
				}
			}

			if (layout.InputInfos.empty())
				continue;

			if (!set)
			{
				set = &AddSet(descriptorSet, layout.Stage);

				for (const auto& [name, info] : layout.InputInfos)
				{
					set->Add(name, info.Type, info.Slot, info.Count);
				}
			}

			for (const auto& [name, info] : set->GetInfos())
			{
				m_ShaderInfo.emplace(name, &info);
			}

			m_StartSet = std::min(m_StartSet, descriptorSet);
			m_EndSet   = std::max(m_EndSet,   descriptorSet);
		}

		if (m_PushConstant)
			m_StartSet = 0;

		Bake();
	}

	bool BindingLayout::Compatible(RefArg<Shader> shader, uint8_t setsToCheck) const
	{
		std::string summary;
		if (!Compatible(shader, &summary, setsToCheck))
		{
			SK_CORE_WARNING_TAG(Log::Tag::Renderer, "BindingLayout is not compadible with shader '{}'.\n{}", shader->GetName(), summary);
			return false;
		}

		return true;
	}

	bool BindingLayout::Compatible(RefArg<Shader> shader, std::string* outSummary, uint8_t setsToCheck) const
	{
		fmt::memory_buffer buffer;
		Writer stream(outSummary ? &buffer : nullptr);
		bool anyMismatches = false;

		const auto& reflection = shader->GetReflectionData();

		for (uint32_t i = 0; i < MaxLayouts; i++)
		{
			if (!(setsToCheck & BIT(i)))
				continue;

			if (anyMismatches && !outSummary)
				break;

			const bool contains = ContainsSet(i);
			const bool required = i < reflection.BindingLayouts.size() && !reflection.BindingLayouts[i].InputInfos.empty() || m_PushConstant.has_value() && i == 0;

			bool setMismatch = false;

			if (required && !contains)
			{
				setMismatch = true;
				stream.print(" - Required set {} missing\n", i);
			}

			if (!required && contains)
			{
				setMismatch = true;
				stream.print(" - set {} not defined in shader\n", i);
			}

			anyMismatches |= setMismatch;
			if (setMismatch || !contains)
				continue;

			const auto& set = GetSet(i);
			const auto& layout = reflection.BindingLayouts[i];

			for (const auto& requirement : layout.InputInfos | std::views::values)
			{
				auto* info = set.FindInfo(requirement.Name);
				if (!info)
				{
					anyMismatches = true;
					stream.print(" - Layout Missing {} in set {}\n", requirement.Name, i);
					continue;
				}

				if (info->Slot != requirement.Slot)
				{
					anyMismatches = true;
					stream.print(" - Binding slot for '{}' differs! Layout: {}, Shader: {}\n", info->Name, info->Slot, requirement.Slot);
				}

				if (info->Type != requirement.Type)
				{
					anyMismatches = true;
					stream.print(" - Type for '{}' differs! Layout: {}, Shader: {}\n", info->Name, info->Type, requirement.Type);
				}
			}

			for (const auto& info : set.GetInfos() | std::views::values)
			{
				if (!layout.InputInfos.contains(info.Name))
				{
					anyMismatches = true;
					stream.print(" - Binding '{}' not defined in shader\n", info.Name);
				}
			}
		}

		if (outSummary)
			*outSummary = fmt::to_string(buffer);

		return !anyMismatches;
	}

	void BindingLayout::Bake()
	{
		m_Mapping.fill(-1);
		m_Layout = {};

		auto* pc = m_PushConstant.transform(Projection::ToAddress).value_or(nullptr);

		if (pc && !m_Sets.contains(0)/* && m_ShareMode == LayoutShareMode::PassAndMaterial*/)
		{
			AddSet(0, pc->Stage);
		}

		for (auto&& [index, set] : m_Sets)
		{
			set.Bake(pc);
			pc = nullptr;

			m_Mapping[index] = m_Layout.size();
			m_Layout.push_back(set.GetHandle());
		}
	}

	auto BindingLayout::GetHandle() const -> const nvrhi::BindingLayoutVector&
	{
		return m_Layout;
	}

	auto BindingLayout::GetHandle(uint32_t set) const -> nvrhi::BindingLayoutHandle
	{
		SK_CORE_ASSERT(m_Mapping[set] != -1);
		return m_Layout[m_Mapping[set]];
	}

	auto BindingLayout::GetShareMode() const -> LayoutShareMode
	{
		return m_ShareMode;
	}

	auto BindingLayout::GetPushConstant() const -> const ShaderResource::PushConstant&
	{
		return m_PushConstant.value();
	}

	auto BindingLayout::GetName() const -> const std::string&
	{
		return m_Name;
	}

	bool BindingLayout::HasPushConstant() const
	{
		return m_PushConstant.has_value();
	}

	uint32_t BindingLayout::GetSetCount() const
	{
		return m_Sets.size();
	}

	uint32_t BindingLayout::GetSetIndex(uint32_t set) const
	{
		SK_CORE_ASSERT(m_Mapping[set] != -1);
		return m_Mapping[set];
	}

	uint32_t BindingLayout::GetStartSet() const
	{
		return m_StartSet;
	}

	uint32_t BindingLayout::GetEndSet() const
	{
		return m_EndSet;
	}

	bool BindingLayout::ContainsSet(uint32_t set) const
	{
		return m_Sets.contains(set);
	}

	DescriptorSetLayout& BindingLayout::AddSet(uint32_t set, ShaderTypeFlags defaultVisibility)
	{
		SK_CORE_ASSERT(m_Sets.contains(set) == false);
		return m_Sets.try_emplace(set, set, defaultVisibility).first->second;
	}

	DescriptorSetLayout& BindingLayout::GetSet(uint32_t set)
	{
		SK_CORE_ASSERT(m_Sets.contains(set) == true);
		return m_Sets.at(set);
	}

	const DescriptorSetLayout& BindingLayout::GetSet(uint32_t set) const
	{
		SK_CORE_ASSERT(m_Sets.contains(set) == true);
		return m_Sets.at(set);
	}

	auto BindingLayout::FindInfo(std::string_view name) const -> const Info*
	{
		const auto info = m_ShaderInfo.find(name);
		if (info == m_ShaderInfo.end())
			return nullptr;

		return info->second;
	}

	auto BindingLayout::GetInfos() const -> const std::unordered_map<std::string_view, const Info*>&
	{
		return m_ShaderInfo;
	}

	DescriptorSetLayout::DescriptorSetLayout(uint32_t set, ShaderTypeFlags visibility, DescriptorSetFlags flags)
		: m_Visibility(visibility), m_Flags(flags), m_DescriptorSet(set)
	{

	}

	DescriptorSetLayout::DescriptorSetLayout(const DescriptorSetLayout& other)
		: m_Visibility(other.m_Visibility), m_Flags(other.m_Flags), m_DescriptorSet(other.m_DescriptorSet), m_PrebackedID(other.m_PrebackedID), m_Handle(other.m_Handle)
	{
		for (Info info : other.m_Info | std::views::values)
		{
			m_Info.try_emplace(info.Name);
			auto node = m_Info.extract(info.Name);

			node.mapped() = info;
			node.key() = node.mapped().Name;

			m_Info.insert(std::move(node));
		}
	}

	DescriptorSetLayout& DescriptorSetLayout::operator=(const DescriptorSetLayout& other)
	{
		if (this == std::addressof(other))
			return *this;

		m_Info.clear();

		m_Visibility    = other.m_Visibility;
		m_Flags         = other.m_Flags;
		m_DescriptorSet = other.m_DescriptorSet;
		m_PrebackedID   = other.m_PrebackedID;
		m_Handle        = other.m_Handle;

		for (const auto& info : other.m_Info | std::views::values)
		{
			m_Info.try_emplace(info.Name);
			auto node = m_Info.extract(info.Name);

			node.mapped() = info;
			node.key() = node.mapped().Name;

			m_Info.insert(std::move(node));
		}

		return *this;
	}

	bool DescriptorSetLayout::HasFlag(DescriptorSetFlag flag) const
	{
		return m_Flags.Has(flag);
	}

	auto DescriptorSetLayout::GetVisibility() const -> ShaderTypeFlags
	{
		return m_Visibility;
	}

	DescriptorSetLayout& DescriptorSetLayout::SetVisibility(ShaderTypeFlags visibility)
	{
		m_Visibility = visibility;
		return *this;
	}

	DescriptorSetLayout& DescriptorSetLayout::SetFlag(DescriptorSetFlag flag, bool set)
	{
		m_Flags.Set(flag, set);
		return *this;
	}

	DescriptorSetLayout& DescriptorSetLayout::Add(std::string name, ShaderInputType type, uint32_t slot, uint32_t count)
	{
		Info info = {
			.Name = std::move(name),
			.Set = m_DescriptorSet,
			.Slot = slot,
			.Count = count,
			.Type = type,
			.GraphicsType = utils::GetGraphicsTypeFromInputType(type)
		};

		// 
		// The following code breaks with small string optimizations
		// because key references the stack allocated string in std::string.
		// Thats the reason why node_handles are used
		// 
		// std::string_view key = info.Name;
		// m_Info.emplace(key, std::move(info));
		// 

		m_Info.try_emplace(info.Name);
		auto node = m_Info.extract(info.Name);

		node.mapped() = info;
		node.key() = node.mapped().Name;

		m_Info.insert(std::move(node));

		return *this;
	}

	void DescriptorSetLayout::MarkPrebacked(uint64_t prebackedID)
	{
		SetFlag(DescriptorSetFlag::PreBacked);
		m_PrebackedID = prebackedID;
	}

	uint64_t DescriptorSetLayout::GetPrebackedID() const
	{
		return m_PrebackedID;
	}

	void DescriptorSetLayout::Bake(ShaderResource::PushConstant* pushConstant, bool force)
	{
		if (HasFlag(DescriptorSetFlag::PreBacked) && m_Handle)
			return;

		nvrhi::BindingLayoutDesc desc;
		desc.visibility = m_Visibility;
		desc.registerSpace = m_DescriptorSet;
		desc.registerSpaceIsDescriptorSet = true;

		auto infos = m_Info |
			std::views::values |
			std::views::transform(Projection::ToAddress) |
			std::ranges::to<std::vector>();

		std::ranges::sort(infos, std::ranges::less{}, [](const BindingLayout::Info* info)
		{
			return std::tie(info->GraphicsType, info->Slot);
		});

		for (const auto* info : infos)
		{
			switch (info->Type)
			{
				case ShaderInputType::ConstantBuffer: desc.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(info->Slot));                   break;
				case ShaderInputType::StorageBuffer:  desc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(info->Slot));             break;
				case ShaderInputType::Sampler:        desc.addItem(nvrhi::BindingLayoutItem::Sampler(info->Slot)    .setSize(info->Count)); break;
				case ShaderInputType::Image:          desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(info->Slot).setSize(info->Count)); break;
				case ShaderInputType::StorageImage:   desc.addItem(nvrhi::BindingLayoutItem::Texture_UAV(info->Slot).setSize(info->Count)); break;

				case ShaderInputType::Texture:
					desc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(info->Slot).setSize(info->Count));
					desc.addItem(nvrhi::BindingLayoutItem::Sampler(info->Slot).setSize(info->Count));
					break;

				default:
					SK_CORE_VERIFY(false, "Unknown input type");
					break;
			}
		}

		if (pushConstant)
		{
			desc.visibility |= pushConstant->Stage;
			desc.addItem(nvrhi::BindingLayoutItem::PushConstants(pushConstant->Slot, pushConstant->StructSize));
		}

		auto device = Renderer::GetGraphicsDevice();
		m_Handle = device->createBindingLayout(desc);
	}

	auto DescriptorSetLayout::GetHandle() const -> nvrhi::BindingLayoutHandle
	{
		return m_Handle;
	}

	auto DescriptorSetLayout::ConvertToSetDesc() const -> nvrhi::BindingSetDesc
	{
		nvrhi::BindingSetDesc desc;

		std::optional<nvrhi::BindingSetItem> pushConstant;

		for (const auto& item : m_Handle->getDesc()->bindings)
		{
			nvrhi::BindingSetItem setItem;
			switch (item.type)
			{
				case nvrhi::ResourceType::Texture_SRV:          setItem = nvrhi::BindingSetItem::Texture_SRV(item.slot, nullptr); break;
				case nvrhi::ResourceType::Texture_UAV:          setItem = nvrhi::BindingSetItem::Texture_UAV(item.slot, nullptr); break;
				case nvrhi::ResourceType::StructuredBuffer_SRV: setItem = nvrhi::BindingSetItem::StructuredBuffer_SRV(item.slot, nullptr); break;
				case nvrhi::ResourceType::ConstantBuffer:       setItem = nvrhi::BindingSetItem::ConstantBuffer(item.slot, nullptr); break;
				case nvrhi::ResourceType::Sampler:              setItem = nvrhi::BindingSetItem::Sampler(item.slot, nullptr); break;

				case nvrhi::ResourceType::PushConstants:
				{
					pushConstant = nvrhi::BindingSetItem::PushConstants(item.slot, item.size);
					// continue here, push constants get added later
					continue;
				}

				case nvrhi::ResourceType::TypedBuffer_SRV:
				case nvrhi::ResourceType::TypedBuffer_UAV:
				case nvrhi::ResourceType::StructuredBuffer_UAV:
				case nvrhi::ResourceType::RawBuffer_SRV:
				case nvrhi::ResourceType::RawBuffer_UAV:
				case nvrhi::ResourceType::VolatileConstantBuffer:
				case nvrhi::ResourceType::RayTracingAccelStruct:
				case nvrhi::ResourceType::SamplerFeedbackTexture_UAV:
				case nvrhi::ResourceType::Count:
				default:
				{
					SK_CORE_VERIFY(false, "Invalid ResourceType");
					setItem = nvrhi::BindingSetItem::None(item.slot);
					break;
				}

			}

			for (uint32_t i = 0; i < item.size; i++)
			{
				setItem.arrayElement = i;
				desc.addItem(setItem);
			}
		}

		if (pushConstant)
		{
			desc.addItem(*pushConstant);
		}

		return desc;
	}

	auto DescriptorSetLayout::GetInfos() const -> const std::unordered_map<std::string_view, Info>&
	{
		return m_Info;
	}

	auto DescriptorSetLayout::FindInfo(std::string_view name) const -> const Info*
	{
		const auto info = m_Info.find(name);
		if (info == m_Info.end())
			return nullptr;

		return &info->second;
	}

	bool DescriptorSetLayout::Contains(std::string_view name) const
	{
		return m_Info.contains(name);
	}

	namespace utils {

		static uint8_t BuildSetMask(uint32_t start, uint32_t end)
		{
			uint8_t mask = 0;
			for (uint32_t i = start; i < end; i++)
				mask |= BIT(i);
			return mask;
		}

	}

	BindingLayoutSubset::BindingLayoutSubset(Ref<BindingLayout> layout)
		: m_Layout(layout)
	{
	}

	BindingLayoutSubset::BindingLayoutSubset(Ref<BindingLayout> layout, uint8_t setMask)
		: m_Layout(layout)
	{
		static_assert(BindingLayout::MaxLayouts == 8);
		for (uint32_t i = 0; i < BindingLayout::MaxLayouts; i++)
		{
			if (!(setMask & BIT(i)))
				continue;

			AddSet(i);
		}
	}

	BindingLayoutSubset::BindingLayoutSubset(Ref<BindingLayout> layout, uint32_t startSet, uint32_t endSet)
		: BindingLayoutSubset(layout, utils::BuildSetMask(startSet, endSet))
	{
	}

	bool BindingLayoutSubset::ContainsSet(uint32_t set) const
	{
		return m_Sets.contains(set);
	}

	bool BindingLayoutSubset::AddSet(uint32_t setIndex)
	{
		if (!m_Layout->ContainsSet(setIndex))
			return false;

		auto& set = m_Layout->GetSet(setIndex);
		m_Sets.emplace(setIndex, &set);
		m_SetMask |= BIT(setIndex);

		for (const auto& [name, info] : set.GetInfos())
		{
			m_Info.emplace(name, &info);
		}

		return true;
	}

	const BindingLayoutSubset::Set& BindingLayoutSubset::GetSet(uint32_t set) const
	{
		SK_CORE_ASSERT(m_Sets.contains(set) == true);
		return *m_Sets.at(set);
	}

	auto BindingLayoutSubset::FindInfo(std::string_view name) const -> const Info*
	{
		const auto info = m_Info.find(name);
		if (info == m_Info.end())
			return nullptr;

		return info->second;
	}

	auto BindingLayoutSubset::GetInfos() const -> const InfoRefMap&
	{
		return m_Info;
	}

}
