#pragma once

#include "Shark/Core/Base.h"
#include "Shark/Core/Buffer.h"

namespace Shark {

	enum class ImageFormat : uint16_t
	{
		None = 0,
		RGBA,
		sRGBA,

		RG16F,
		RGBA16F,
		RGBA32F,

		RED32SI,
		RED32UI,

		Depth32,
		Depth24UNormStencil8UINT
	};

	enum class ImageUsage
	{
		Texture,
		Attachment,
	};

	enum class FilterMode : uint16_t
	{
		Nearest,
		Linear
	};

	enum class AddressMode : uint16_t
	{
		Repeat,
		ClampToEdge,
		MirrorRepeat
	};

	struct ImageSlice
	{
		uint32_t Mip;
		uint32_t Layer;
		
		ImageSlice(uint32_t mip, uint32_t layer)
			: Mip(mip), Layer(layer) {}

		static ImageSlice Zero()                { return ImageSlice(0,   0); }
	};

	struct ImageData
	{
		uint32_t Width = 0;
		uint32_t Height = 0;
		ImageFormat Format = ImageFormat::None;

		BufferHandle Data;
	};

}
