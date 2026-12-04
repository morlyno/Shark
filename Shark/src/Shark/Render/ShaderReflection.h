#pragma once

#include "Shark/Core/Base.h"
#include "Shark/Core/Enum.h"

#include <nvrhi/nvrhi.h>

namespace Shark {

	enum class GraphicsResourceType : uint8_t
	{
		None = 0,
		ConstantBuffer,
		ShaderResourceView,
		UnorderedAccessView,
		Sampler
	};

	struct GraphicsBinding
	{
		uint32_t Space = 0, Slot = 0;
		GraphicsResourceType Register = GraphicsResourceType::None;

		auto operator<=>(const GraphicsBinding&) const = default;
	};


	enum class ShaderInputType : uint8_t
	{
		None = 0,
		ConstantBuffer,
		StorageBuffer,
		Sampler,
		Image,
		Texture,
		StorageImage,
	};

	struct ShaderInputInfo
	{
		std::string Name;
		uint32_t Set = 0;
		uint32_t Slot = 0;
		uint32_t Count = 0;
		GraphicsResourceType GraphicsType = GraphicsResourceType::None;
		ShaderInputType Type = ShaderInputType::None;

		GraphicsBinding GetGraphicsBinding() const { return { Set, Slot, GraphicsType }; }
	};

	enum class ResourceDimension : uint8_t
	{
		None = 0,
		Image2D,
		ImageCube
	};

	namespace ShaderResource {

		struct Buffer
		{
			std::string Name;
			uint32_t StructSize = 0;
			uint32_t Slot = 0;
			Enum::Flags<nvrhi::ShaderType> Stage = nvrhi::ShaderType::None;
		};
		
		struct Image
		{
			std::string Name;
			uint32_t Slot = 0;
			uint32_t ArraySize = 1;
			uint32_t Dimension = 0;
			Enum::Flags<nvrhi::ShaderType> Stage = nvrhi::ShaderType::None;
		};

		struct Sampler
		{
			std::string Name;
			uint32_t Slot = 0;
			uint32_t ArraySize = 1;
			Enum::Flags<nvrhi::ShaderType> Stage = nvrhi::ShaderType::None;
		};

		struct SampledImage
		{
			std::string Name;
			Enum::Flags<nvrhi::ShaderType> Stage = nvrhi::ShaderType::None;

			Image SeparateImage;
			Sampler SeparateSampler;
		};

		struct PushConstant
		{
			static constexpr uint32_t Slot = 0;
			uint32_t StructSize = 0;
			Enum::Flags<nvrhi::ShaderType> Stage = nvrhi::ShaderType::None;
		};

	}


	struct D3D11BindingSetOffsets
	{
		uint32_t ShaderResource = 0;
		uint32_t Sampler = 0;
		uint32_t ConstantBuffer = 0;
		uint32_t UnorderedAccess = 0;
	};

	struct ShaderBindingLayout
	{
		std::map<uint32_t, ShaderResource::Buffer> ConstantBuffers;
		std::map<uint32_t, ShaderResource::Buffer> StorageBuffers;
		std::map<uint32_t, ShaderResource::Image> Images;
		std::map<uint32_t, ShaderResource::Image> StorageImages;
		std::map<uint32_t, ShaderResource::SampledImage> SampledImages;
		std::map<uint32_t, ShaderResource::Sampler> Samplers;

		std::string Name;
		std::map<std::string, ShaderInputInfo> InputInfos;
		D3D11BindingSetOffsets BindingOffsets;

		Enum::Flags<nvrhi::ShaderType> Stage = nvrhi::ShaderType::None;
	};

	struct ShaderReflection
	{
		static constexpr uint32_t MaxLayouts = nvrhi::c_MaxBindingLayouts;

		nvrhi::static_vector<ShaderBindingLayout, MaxLayouts> BindingLayouts;
		std::optional<ShaderResource::PushConstant> PushConstant;
	};

	// Helper to decide how Graphics-/ComputePasses and Materials should share the binding layout
	enum class LayoutShareMode
	{
		PassOnly,
		MaterialOnly,
		PassAndMaterial,

		Default = PassAndMaterial
	};

}

