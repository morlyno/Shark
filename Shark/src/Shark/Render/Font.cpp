#include "skpch.h"
#include "Font.h"

#include "Shark/Core/Timer.h"

#include "Shark/Render/DeviceManager.h"
#include "Shark/Render/Renderer.h"
#include "Shark/Render/Texture.h"
#include "Shark/Render/MSDFData.h"

#include "Shark/Debug/Profiler.h"

#undef INFINITE
#include <msdf-atlas-gen/msdf-atlas-gen.h>

namespace Shark {

	template <typename T, typename S, int N, ImageFormat F, msdf_atlas::GeneratorFunction<S, N> GEN_FN>
	static Ref<Texture2D> CreateTextureAltas(const std::vector<msdf_atlas::GlyphGeometry>& glyphs, uint32_t width, uint32_t height)
	{
		msdf_atlas::GeneratorAttributes attributes;
		attributes.config.overlapSupport = true;
		attributes.scanlinePass = true;

		msdf_atlas::ImmediateAtlasGenerator<S, N, GEN_FN, msdf_atlas::BitmapAtlasStorage<T, N>> generator(width, height);
		generator.setAttributes(attributes);
		generator.setThreadCount(std::thread::hardware_concurrency());
		generator.generate(glyphs.data(), (int)glyphs.size());

		auto bitmap = (msdfgen::BitmapConstRef<T, N>)generator.atlasStorage();

		//msdfgen::savePng(bitmap, "FontAtlas.png");

		TextureSpecification textureSpecification;
		textureSpecification.Format = F;
		textureSpecification.Width = bitmap.width;
		textureSpecification.Height = bitmap.height;
		textureSpecification.HasMips = false;

		auto texture = Texture2D::Create(textureSpecification);

		Renderer::GetDeviceManager()->ExecuteCommand(nvrhi::CommandQueue::Graphics, [texture, &bitmap](nvrhi::ICommandList* commandList)
		{
			commandList->writeTexture(texture->GetHandle(), 0, 0, bitmap.pixels, bitmap.width * N * sizeof(T));
		});

		return texture;
	}

	Font::Font()
	{

	}

	Font::Font(const std::filesystem::path& fontPath)
	{
		m_MSDFData = sknew MSDFData();
		Init(fontPath);
	}

	Font::~Font()
	{
		skdelete m_MSDFData;
	}

	void Font::Load(const std::filesystem::path& fontPath)
	{
		if (m_MSDFData)
			skdelete m_MSDFData;

		m_MSDFData = sknew MSDFData();
		Init(fontPath);
	}

	void Font::Init(const std::filesystem::path& fontPath)
	{
		SK_PROFILE_FUNCTION();

		msdfgen::FreetypeHandle* freetype = msdfgen::initializeFreetype();

		std::string fontPathString = fontPath.string();

		msdfgen::FontHandle* font = msdfgen::loadFont(freetype, fontPathString.c_str());
		if (!font)
		{
			SK_CORE_ERROR_TAG(Log::Tag::Font, "Failed to load Font: {}", fontPathString);
			return;
		}

		SK_CORE_TRACE_TAG(Log::Tag::Font, "Font Loaded: {}", fontPathString);

		static const uint32_t charsetRange[] =
		{
			0x0020, 0x00FF
		};

		msdf_atlas::Charset charset;
		for (uint32_t i = 0; i < std::size(charsetRange); i += 2)
		{
			const uint32_t begin = charsetRange[i + 0];
			const uint32_t end   = charsetRange[i + 1];

			for (uint32_t c = begin; c <= end; c++)
				charset.add(c);
		}

		m_MSDFData->FontGeometry = msdf_atlas::FontGeometry(&m_MSDFData->Glyphs);
		int glyphsLoaded = m_MSDFData->FontGeometry.loadCharset(font, 1.0, charset);
		SK_CORE_TRACE_TAG(Log::Tag::Font, "Loaded {} glyphs out of {}", glyphsLoaded, charset.size());

		msdf_atlas::TightAtlasPacker atlasPacker;
		atlasPacker.setPixelRange(2);
		atlasPacker.setMiterLimit(1.0);
		atlasPacker.setPadding(0);
		//atlasPacker.setScale(40);
		atlasPacker.setMinimumScale(40.0);
		int result = atlasPacker.pack(m_MSDFData->Glyphs.data(), (int)m_MSDFData->Glyphs.size());
		SK_CORE_ASSERT(result == 0);

		int width, height;
		atlasPacker.getDimensions(width, height);
		double glyphScale = atlasPacker.getScale();
		SK_CORE_TRACE_TAG(Log::Tag::Font, "Scale: {}", glyphScale);

		Timer timer;

		{
			SK_PROFILE_SCOPED("Edge Coloring");

			for (msdf_atlas::GlyphGeometry& glyph : m_MSDFData->Glyphs)
				glyph.edgeColoring(msdfgen::edgeColoringInkTrap, 3.0, 0);
			SK_CORE_TRACE_TAG(Log::Tag::Font, "Edge Coloring took {}", timer.Elapsed());
		}

		{
			SK_PROFILE_SCOPED("Create Texture Atlas");

			timer.Reset();
			m_FontAtlas = CreateTextureAltas<uint8_t, float, 4, ImageFormat::RGBA, msdf_atlas::mtsdfGenerator>(m_MSDFData->Glyphs, width, height);
			SK_CORE_TRACE_TAG(Log::Tag::Font, "Generated Atlas in {}", timer.Elapsed());
		}

		msdfgen::destroyFont(font);
		msdfgen::deinitializeFreetype(freetype);
	}

}
