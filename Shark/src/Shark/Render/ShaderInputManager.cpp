#include "skpch.h"
#include "ShaderInputManager.h"

#include "Shark/Render/DeviceManager.h"
#include "Shark/Render/Renderer.h"

#include "Shark/Render/BindingLayout.h"
#include "Shark/Render/ShaderReflection.h"
#include "Shark/Render/DescriptorSetManager.h"

#include "Shark/Render/Image.h"
#include "Shark/Render/Texture.h"
#include "Shark/Render/TextureCommon.h"
#include "Shark/Render/ConstantBuffer.h"
#include "Shark/Render/StorageBuffer.h"

#include "Shark/Utils/String.h"
#include "Shark/Debug/Profiler.h"

namespace Shark {

	namespace utils {

		static bool IsImageType(RenderInputType type)
		{
			switch (type)
			{
				case RenderInputType::ConstantBuffer:
				case RenderInputType::StorageBuffer:
				case RenderInputType::Sampler:
					return false;

				case RenderInputType::Image2D:
				case RenderInputType::Texture2D:
				case RenderInputType::TextureCube:
				case RenderInputType::Viewable:
				case RenderInputType::ImageView:
					return true;
			}
			SK_CORE_ASSERT(false, "Unknown RenderInputType");
			return false;
		}

		static bool IsImageInput(ShaderInputType type)
		{
			switch (type)
			{
				case ShaderInputType::ConstantBuffer:
				case ShaderInputType::StorageBuffer:
				case ShaderInputType::Sampler:
					return false;

				case ShaderInputType::Image:
				case ShaderInputType::Texture:
				case ShaderInputType::StorageImage:
					return true;
			}
			SK_CORE_ASSERT(false, "Unknown ShaderInputType");
			return false;
		}

		static std::string_view GetInputName(Ref<ConstantBuffer> input)
		{
			if (!input)
				return "<null>";

			return input->GetDebugName();
		}

		static std::string_view GetInputName(Ref<StorageBuffer> input)
		{
			if (!input)
				return "<null>";

			return input->GetDebugName();
		}

		static std::string_view GetInputName(Ref<Sampler> input)
		{
			if (!input)
				return "<null>";

			const auto& specification = input->GetSpecification();
			switch (specification.Address)
			{
				case AddressMode::Repeat: return specification.Filter == FilterMode::Linear ? "Linear-Repeat" : "Point-Repeat";
				case AddressMode::ClampToEdge: return specification.Filter == FilterMode::Linear ? "Linear-ClampToEdge" : "Point-ClampToEdge";
				case AddressMode::MirrorRepeat: return specification.Filter == FilterMode::Linear ? "Linear-MirrorRepeat" : "Point-MirrorRepeat";
			}

			return "<Sampler>";
		}

		static std::string_view GetInputName(Ref<Image2D> input)
		{
			if (!input)
				return "<null>";

			return input->GetSpecification().DebugName;
		}

		static std::string_view GetInputName(Ref<ImageView> input)
		{
			if (!input)
				return "<null>";

			return input->GetImage()->GetSpecification().DebugName;
		}

		static std::string_view GetInputName(Ref<Texture2D> input)
		{
			if (!input)
				return "<null>";

			return input->GetSpecification().DebugName;
		}

		static std::string_view GetInputName(Ref<TextureCube> input)
		{
			if (!input)
				return "<null>";

			return input->GetSpecification().DebugName;
		}

		static std::string_view GetInputName(Ref<ViewableResource> input)
		{
			if (!input)
				return "<null>";

			if (auto i = input.AsSafe<Image2D>())
				return GetInputName(i);

			if (auto i = input.AsSafe<Texture2D>())
				return GetInputName(i);

			if (auto i = input.AsSafe<ImageView>())
				return GetInputName(i);

			return "<Viewable>";
		}

		static std::string_view GetInputName(Ref<RendererResource> input)
		{
			if (!input)
				return "<null>";

			if (auto i = input.AsSafe<ConstantBuffer>())   return GetInputName(i);
			if (auto i = input.AsSafe<StorageBuffer>())    return GetInputName(i);
			if (auto i = input.AsSafe<Sampler>())          return GetInputName(i);
			if (auto i = input.AsSafe<Image2D>())          return GetInputName(i);
			if (auto i = input.AsSafe<ImageView>())        return GetInputName(i);
			if (auto i = input.AsSafe<Texture2D>())        return GetInputName(i);
			if (auto i = input.AsSafe<TextureCube>())      return GetInputName(i);
			if (auto i = input.AsSafe<ViewableResource>()) return GetInputName(i);

			return "<unknown>";
		}

		static GraphicsBinding GetGraphicsBinding(const DescriptorInfo& info)
		{
			return { info.Set, info.Slot, info.GraphicsType };
		}

	}
	
#if 1
	#define SK_LOG_INPUT(_item, _name, _arrayIndex) SK_CORE_TRACE_TAG(Log::Tag::Renderer, "[ShaderInputManager '{}'] Input set '{}':{} => {}:'{}'", m_Specification.DebugName, _name, _arrayIndex, fmt::ptr(_item.Raw()), utils::GetInputName(_item));
#else
	#define SK_LOG_INPUT(_item, _name, _arrayIndex) (void)0
#endif

	ShaderInputManager::ShaderInputManager()
	{
		m_Specification.StartSet = 1;
		m_Specification.EndSet = 0;
	}

	ShaderInputManager::ShaderInputManager(const ShaderInputManagerSpecification& specification)
	{
		Initialize(specification);
	}

	ShaderInputManager::~ShaderInputManager()
	{
	}

	void ShaderInputManager::Initialize(const ShaderInputManagerSpecification& specification)
	{
		SK_PROFILE_FUNCTION();

		m_Specification = specification;

		if (m_Specification.DebugName.empty())
			m_Specification.DebugName = "<UNNAMED>";

		auto deviceManager = Renderer::GetDeviceManager();
		m_EnableValidation = deviceManager->GetSpecification().EnableNvrhiValidationLayer;

		auto layout = m_Specification.Layout;
		if (layout->GetSetCount() == 0)
		{
			m_Specification.StartSet = 1;
			m_Specification.EndSet = 0;
			return;
		}

		m_Specification.EndSet   = std::min(m_Specification.EndSet,   layout->GetEndSet());
		m_Specification.StartSet = std::max(m_Specification.StartSet, layout->GetStartSet());

		for (uint32_t set = m_Specification.StartSet; set <= m_Specification.EndSet; set++)
		{
			if (!m_Specification.Layout->ContainsSet(set))
				continue;

			auto& setLayout = m_Specification.Layout->GetSet(set);
			if (setLayout.HasFlag(DescriptorSetFlag::PreBacked))
			{
				m_Handles[set] = Renderer::GetPrebackedSet(setLayout);
				continue;
			}

			m_SetCount += 1;
			m_Managers[set] = Scope<DescriptorSetManager>::Create(m_Specification.Layout, set, m_Specification.DebugName);

			for (const auto& inputInfo : setLayout.GetInfos() | std::views::values)
			{
				m_InputCount += inputInfo.Count;
				m_Inputs.try_emplace(utils::GetGraphicsBinding(inputInfo), inputInfo.Type, inputInfo.Count);
			}
		}

		m_Updates.reserve(m_InputCount);
	}

	bool ShaderInputManager::Package(std::vector<InputUpdate>& outUpdates)
	{
		if (m_Updates.empty())
			return false;

		outUpdates = m_Updates;
		m_Updates.clear();
		return true;
	}

	void ShaderInputManager::PrepareAll()
	{
		m_Updates.clear();

		for (const auto& [binding, input] : m_Inputs)
		{
			for (uint32_t i = 0; i < input.Items.size(); i++)
			{
				m_Updates.push_back(
					InputUpdate{
						binding, i,
						input.Items[i].Item,
						input.Items[i].Type,
						input.Items[i].ViewArgs
					}
				);
			}
		}
	}

	void ShaderInputManager::Update(std::span<const InputUpdate> updates, bool force)
	{
		SK_PROFILE_FUNCTION();

		for (const auto& input : updates)
		{
			auto* manager = m_Managers[input.Binding.Space].Raw();
			auto* info = manager->GetInputInfo(input.Binding.Slot, input.Binding.Register);

			InputKey key = {
				input.Binding.Slot,
				input.Binding.Register,
				input.ArrayIndex
			};

			manager->SetInput(key, input.Input->GetResourceHandle());

			if (utils::IsImageInput(info->Type))
			{
				auto viewable = input.Input.As<ViewableResource>();
				const auto& view = viewable->GetViewInfo();

				auto subresourceSet = input.ViewArgs.SubresourceSet.value_or(view.SubresourceSet);
				auto format = input.ViewArgs.Format.value_or(view.Format);
				auto dimension = input.ViewArgs.Dimension.value_or(view.Dimension);

				#if 1
				if (info->Type == ShaderInputType::StorageImage)
				{
					SK_CORE_ASSERT(dimension != nvrhi::TextureDimension::Unknown);
					if (dimension == nvrhi::TextureDimension::TextureCube)
						dimension = nvrhi::TextureDimension::Texture2DArray;
				}
				#endif

				manager->SetDescriptor(key, subresourceSet, format, dimension);

				if (info->Type == ShaderInputType::Texture)
				{
					manager->SetInput(key, view.TextureSampler, true);
				}
			}
		}

		uint8_t setsUpdated = 0;
		for (uint32_t set = m_Specification.StartSet; set <= m_Specification.EndSet; set++)
		{
			if (!m_Managers[set])
				continue;

			auto& manager = m_Managers[set];
			if (m_EnableValidation && !manager->Validate())
			{
				continue;
			}

			if (manager->Update(force))
			{
				m_Handles[set] = manager->GetHandle();
				setsUpdated |= BIT(set);
			}
		}

		SK_CORE_INFO_TAG(Log::Tag::Renderer, "[ShaderInputManager '{}'] {} out of {} sets {} ({:08b})", m_Specification.DebugName, std::popcount(setsUpdated), m_SetCount, force ? "created" : "updated", setsUpdated);
	}

	namespace utils {

		static bool InputCompadible(RenderInputType providedType, ShaderInputType requiredType)
		{
			switch (requiredType)
			{
				case ShaderInputType::None: return providedType == RenderInputType::None;
				case ShaderInputType::ConstantBuffer: return providedType == RenderInputType::ConstantBuffer;
				case ShaderInputType::StorageBuffer: return providedType == RenderInputType::StorageBuffer;
				case ShaderInputType::Sampler: return providedType == RenderInputType::Sampler;
				case ShaderInputType::Texture: return providedType == RenderInputType::Texture2D || providedType == RenderInputType::TextureCube || providedType == RenderInputType::Viewable;

				case ShaderInputType::Image:
				case ShaderInputType::StorageImage:
					return providedType == RenderInputType::Image2D || providedType == RenderInputType::ImageView ||
						   providedType == RenderInputType::Texture2D || providedType == RenderInputType::TextureCube ||
						   providedType == RenderInputType::Viewable;
			}
			SK_CORE_ASSERT(false, "Unknown ShaderInputType");
			return false;
		}

		static std::string_view GetBindingPrefix(GraphicsResourceType type)
		{
			switch (type)
			{
				case GraphicsResourceType::ConstantBuffer: return "b";
				case GraphicsResourceType::ShaderResourceView: return "t";
				case GraphicsResourceType::UnorderedAccessView: return "u";
				case GraphicsResourceType::Sampler: return "s";
			}
			return "<UNKNOWN>";
		}

	}

	bool ShaderInputManager::Validate() const
	{
		SK_PROFILE_FUNCTION();

		std::map<uint32_t, fmt::memory_buffer> setErrors;

		for (const auto& [name, inputInfo] : m_Specification.Layout->GetInfos())
		{
			if (inputInfo->Set < m_Specification.StartSet || inputInfo->Set > m_Specification.EndSet || m_Specification.Layout->GetSet(inputInfo->Set).HasFlag(DescriptorSetFlag::PreBacked))
				continue;

			auto stream = fmt::appender(setErrors[inputInfo->Set]);

			const auto& input = m_Inputs.at(utils::GetGraphicsBinding(*inputInfo));

			for (uint32_t i = 0; i < inputInfo->Count; i++)
			{
				if (!input.Items[i].Item)
				{
					if (inputInfo->Type == ShaderInputType::Texture)
					{
						fmt::format_to(stream, " - Input for (t{} s{}) index {} is null\n", inputInfo->Slot, inputInfo->Slot, i);
						fmt::format_to(stream, "   Required is Texture '{}'\n", inputInfo->Name);
					}
					else
					{
						fmt::format_to(stream, " - Input for {}{} index {} is null\n", utils::GetBindingPrefix(inputInfo->GraphicsType), inputInfo->Slot, i);
						fmt::format_to(stream, "   Required is {} '{}'\n", inputInfo->Type, inputInfo->Name);
					}
					continue;
				}

				if (!utils::InputCompadible(input.Items[i].Type, input.Type))
				{
					if (inputInfo->Type == ShaderInputType::ConstantBuffer || inputInfo->Type == ShaderInputType::StorageBuffer)
					{
						fmt::format_to(stream, " - Incompatible type for '{}' slot {}{}\n", inputInfo->Name, utils::GetBindingPrefix(inputInfo->GraphicsType), inputInfo->Slot);
						fmt::format_to(stream, "   Required is {} but {} is provided\n", inputInfo->Type, input.Items[i].Type);
					}
					else if (inputInfo->Type == ShaderInputType::Texture)
					{
						fmt::format_to(stream, " - Incompatible type for '{}' (t{}, s{}) index {}\n", inputInfo->Name, inputInfo->Slot, inputInfo->Slot, i);
						fmt::format_to(stream, "   Required is Texture but {} is provided\n", input.Items[i].Type);
					}
					else
					{
						fmt::format_to(stream, " - Incompatible type for '{}' slot {}{} index {}\n", inputInfo->Name, utils::GetBindingPrefix(inputInfo->GraphicsType), inputInfo->Slot, i);
						fmt::format_to(stream, "   Required is {} but {} is provided\n", inputInfo->Type, input.Items[i].Type);
					}
				}
				else if (input.Items[i].Type == RenderInputType::Viewable && input.Type == ShaderInputType::Texture)
				{
					auto viewable = input.Items[i].Item.As<ViewableResource>();
					if (!viewable->HasSampler())
					{
						fmt::format_to(stream, " - Incompatible type for '{}' (t{}, s{}) index {}\n", inputInfo->Name, inputInfo->Slot, inputInfo->Slot, i);
						fmt::format_to(stream, "   Required is Texture but Viewable without Sampler is provided\n");
					}
				}

				if (inputInfo->Type == ShaderInputType::StorageImage && !IsWritable(input.Items[i]))
				{
					fmt::format_to(stream, " - Input '{}' for u{} index {} is not writable\n", inputInfo->Name, inputInfo->Slot, i);
				}

			}

		}

		std::string errorMessage;
		for (auto& [set, message] : setErrors)
		{
			if (message.size())
			{
				errorMessage += fmt::format("Invalid inputs in set {}:\n{}", set, fmt::to_string(message));
			}
		}

		if (!errorMessage.empty())
		{
			std::string_view finalMsg = errorMessage;
			String::StripBack(finalMsg, "\n");
			SK_CORE_ERROR_TAG(Log::Tag::Renderer, "[ShaderInputManager '{}'] Invalid inputs for layout '{}'\n{}", m_Specification.DebugName, m_Specification.Layout->GetName(), finalMsg);

		}

		return errorMessage.empty();
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<ConstantBuffer> constantBuffer, uint32_t arrayIndex)
	{
		SetInput(name, constantBuffer, RenderInputType::ConstantBuffer, {}, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<StorageBuffer> storageBuffer, uint32_t arrayIndex)
	{
		SetInput(name, storageBuffer, RenderInputType::StorageBuffer, {}, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<ViewableResource> viewable, uint32_t arrayIndex)
	{
		SetInput(name, viewable, RenderInputType::Viewable, {}, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<Image2D> image, uint32_t arrayIndex)
	{
		SetInput(name, image, RenderInputType::Image2D, {}, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<ImageView> imageView, uint32_t arrayIndex)
	{
		SetInput(name, imageView, RenderInputType::ImageView, {}, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<Texture2D> texture, uint32_t arrayIndex)
	{
		SetInput(name, texture, RenderInputType::Texture2D, {}, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<TextureCube> textureCube, uint32_t arrayIndex)
	{
		SetInput(name, textureCube, RenderInputType::TextureCube, {}, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<Sampler> sampler, uint32_t arrayIndex)
	{
		SetInput(name, sampler, RenderInputType::Sampler, {}, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<ViewableResource> viewable, const InputViewArgs& viewArgs, uint32_t arrayIndex)
	{
		SetInput(name, viewable, RenderInputType::Viewable, viewArgs, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<Image2D> image, const InputViewArgs& viewArgs, uint32_t arrayIndex)
	{
		SetInput(name, image, RenderInputType::Image2D, viewArgs, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<ImageView> imageView, const InputViewArgs& viewArgs, uint32_t arrayIndex)
	{
		SetInput(name, imageView, RenderInputType::ImageView, viewArgs, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<Texture2D> texture, const InputViewArgs& viewArgs, uint32_t arrayIndex)
	{
		SetInput(name, texture, RenderInputType::Texture2D, viewArgs, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, RefArg<TextureCube> textureCube, const InputViewArgs& viewArgs, uint32_t arrayIndex)
	{
		SetInput(name, textureCube, RenderInputType::TextureCube, viewArgs, arrayIndex);
	}

	void ShaderInputManager::SetInput(std::string_view name, Ref<RendererResource> resource, RenderInputType type, const InputViewArgs& viewArgs, uint32_t arrayIndex)
	{
		const auto* info = m_Specification.Layout->FindInfo(name);
		if (!info)
		{
			SK_CORE_WARNING_TAG(Log::Tag::Renderer, "[ShaderInputManager '{}'] Input '{}' not found", m_Specification.DebugName, name);
			return;
		}

		SK_CORE_ASSERT(resource);
		auto& input = m_Inputs.at(utils::GetGraphicsBinding(*info));
		if (input.IsSame(arrayIndex, resource, viewArgs))
			return;

		auto& item = input.Items[arrayIndex];
		item.Item = resource;
		item.Type = type;
		item.ViewArgs = viewArgs;

		SK_LOG_INPUT(resource, name, arrayIndex);

		m_Updates.push_back(
			InputUpdate{
				.Binding = utils::GetGraphicsBinding(*info),
				.ArrayIndex = arrayIndex,
				.Input = resource,
				.Type = type,
				.ViewArgs = viewArgs
			}
		);
	}

	bool ShaderInputManager::IsWritable(const InputResource& input) const
	{
		switch (input.Type)
		{
			case RenderInputType::ConstantBuffer:
			case RenderInputType::StorageBuffer:
			case RenderInputType::Sampler:
				return false;

			case RenderInputType::Image2D:
			{
				auto item = input.Item.AsSafe<Image2D>();
				return item && item->GetSpecification().Storage && ImageUtils::SupportsUAV(item->GetSpecification().Format);
			}
			case RenderInputType::ImageView:
			{
				auto item = input.Item.AsSafe<ImageView>();
				return item && item->SupportsStorage();
			}
			case RenderInputType::Texture2D:
			{
				auto item = input.Item.AsSafe<Texture2D>();
				return item && item->GetSpecification().Storage && ImageUtils::SupportsUAV(item->GetSpecification().Format);
			}
			case RenderInputType::TextureCube:
			{
				auto item = input.Item.AsSafe<TextureCube>();
				return item && item->GetSpecification().Storage && ImageUtils::SupportsUAV(item->GetSpecification().Format);
			}
		}
		SK_CORE_ASSERT(false, "Unknown RenderInputType");
		return false;
	}

	bool BindingSetInput::IsSame(uint32_t arrayIndex, Ref<RendererResource> resource, const InputViewArgs& viewArgs) const
	{
		return Items[arrayIndex].Item == resource && Items[arrayIndex].ViewArgs == viewArgs;
	}

	BindingSetInput::BindingSetInput(ShaderInputType type, size_t arraySize)
		: Type(type), Items(arraySize)
	{

	}

}
