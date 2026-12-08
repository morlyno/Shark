#include "skpch.h"
#include "Renderer2D.h"

#include "Shark/Core/Allocator.h"

#include "Shark/Render/Renderer.h"
#include "Shark/Render/RenderCommandBuffer.h"

#include "Shark/Render/Shader.h"
#include "Shark/Render/BindingLayout.h"
#include "Shark/Render/Pipeline.h"
#include "Shark/Render/RenderPass.h"
#include "Shark/Render/FrameBuffer.h"

#include "Shark/Render/Image.h"
#include "Shark/Render/Texture.h"
#include "Shark/Render/ConstantBuffer.h"
#include "Shark/Render/Buffers.h"
#include "Shark/Render/Material.h"

#include "Shark/Render/Font.h"
#include "Shark/Render/MSDFData.h"

#include "Shark/Math/Math.h"
#include "Shark/Debug/Profiler.h"

#include <glm/gtc/matrix_transform.hpp>

namespace Shark {

	Renderer2D::Renderer2D(Ref<FrameBuffer> targetFramebuffer, const Renderer2DSpecifications& specifications)
		: m_Specifications(specifications)
	{
		Init(targetFramebuffer);
	}

	Renderer2D::~Renderer2D()
	{
		ShutDown();
	}

	Ref<FrameBuffer> Renderer2D::GetTargetFramebuffer() const
	{
		return m_QuadPass->GetTargetFramebuffer();
	}

	void Renderer2D::SetTargetFramebuffer(Ref<FrameBuffer> framebuffer)
	{
		if (framebuffer == m_QuadPass->GetTargetFramebuffer())
			return;

		m_QuadPass->SetTargetFramebuffer(framebuffer);
		m_CirclePass->SetTargetFramebuffer(framebuffer);
		m_LinePass->SetTargetFramebuffer(framebuffer);
		m_TextPass->SetTargetFramebuffer(framebuffer);
	}

	void Renderer2D::Init(Ref<FrameBuffer> targetFramebuffer)
	{
		SK_PROFILE_FUNCTION();

		uint32_t width = m_Specifications.Width;
		uint32_t height = m_Specifications.Height;

		m_CommandBuffer = RenderCommandBuffer::Create("Renderer2D", true);
		m_CBCamera = ConstantBuffer::Create(sizeof(CBCamera), "Camera2D");

		if (!targetFramebuffer)
		{
			FrameBufferSpecification framebufferSpecification;
			framebufferSpecification.Width = m_Specifications.Width;
			framebufferSpecification.Height = m_Specifications.Height;
			framebufferSpecification.Attachments = { ImageFormat::RGBA32F, ImageFormat::RED32UI };
			framebufferSpecification.DepthAttachment = ImageFormat::Depth32;
			framebufferSpecification.ClearColorOnLoad(false);
			framebufferSpecification.ClearColor({ 0.1f, 0.1f, 0.1f, 1.0f });
			framebufferSpecification.DebugName = "Renderer2D-Main";
			framebufferSpecification.Attachments[1].ClearColor = { ~0u, ~0u, ~0u, ~0u };
			targetFramebuffer = FrameBuffer::Create(framebufferSpecification);
		}

		VertexLayout quadVertexLayout = {
			{ VertexDataType::Float3, "Position" },
			{ VertexDataType::Float4, "Color" },
			{ VertexDataType::Float2, "TexCoord" },
			{ VertexDataType::Int, "TexIndex" },
			{ VertexDataType::Float2, "TilingFactor" },
			{ VertexDataType::UInt, "ID" }
		};

		VertexLayout circleVertexLayout = {
			{ VertexDataType::Float3, "WorldPosition" },
			{ VertexDataType::Float2, "LocalPosition" },
			{ VertexDataType::Float4, "Color" },
			{ VertexDataType::Float, "Thickness" },
			{ VertexDataType::Float, "Fade" },
			{ VertexDataType::UInt, "ID" }
		};

		VertexLayout lineVertexLayout = {
			{ VertexDataType::Float3, "Position" },
			{ VertexDataType::Float4, "Color" }
		};

		// Quad
		{
			PipelineSpecification quadPipelineSpecs;
			quadPipelineSpecs.Shader = Renderer::GetShaderLibrary()->Get("Quad");
			quadPipelineSpecs.Layout = quadVertexLayout;
			quadPipelineSpecs.DebugName = "Renderer2D-Quad";
			quadPipelineSpecs.DepthEnabled = m_Specifications.UseDepthTesting;
			m_QuadPipeline = Pipeline::Create(quadPipelineSpecs, targetFramebuffer->GetFramebufferInfo());

			RenderPassSpecification renderPassSpecification;
			renderPassSpecification.Layout = quadPipelineSpecs.Shader->GetLayout();
			renderPassSpecification.TargetFramebuffer = targetFramebuffer;
			renderPassSpecification.DebugName = quadPipelineSpecs.DebugName;

			m_QuadPass = RenderPass::Create(renderPassSpecification);
			m_QuadPass->SetInput("u_Camera", m_CBCamera);
			SK_CORE_VERIFY(m_QuadPass->Validate());
			m_QuadPass->Bake();

			m_QuadVertexBuffer = VertexBuffer::Create(DefaultQuadVertices * sizeof(QuadVertex));

			uint32_t* quadIndices = sknew uint32_t[DefaultQuadIndices];
			for (uint32_t i = 0, j = 0; i < DefaultQuadIndices; i += 6, j += 4)
			{
				quadIndices[i + 0] = j + 0;
				quadIndices[i + 1] = j + 1;
				quadIndices[i + 2] = j + 2;

				quadIndices[i + 3] = j + 2;
				quadIndices[i + 4] = j + 3;
				quadIndices[i + 5] = j + 0;
			}
			m_QuadIndexBuffer = IndexBuffer::Create(Buffer(quadIndices, DefaultQuadIndices));
			skdelete[] quadIndices;

			m_QuadVertexData.Allocate(DefaultQuadVertices * sizeof QuadVertex);
		}
		
		// Circle
		{
			PipelineSpecification pipelineSpec;
			pipelineSpec.Shader = Renderer::GetShaderLibrary()->Get("Circle");
			pipelineSpec.Layout = circleVertexLayout;
			pipelineSpec.DebugName = "Renderer2D-Circle";
			pipelineSpec.DepthEnabled = m_Specifications.UseDepthTesting;
			m_CirclePipeline = Pipeline::Create(pipelineSpec, targetFramebuffer->GetFramebufferInfo());

			RenderPassSpecification renderPassSpecification;
			renderPassSpecification.Layout = pipelineSpec.Shader->GetLayout();
			renderPassSpecification.TargetFramebuffer = targetFramebuffer;
			renderPassSpecification.DebugName = pipelineSpec.DebugName;

			m_CirclePass = RenderPass::Create(renderPassSpecification);
			m_CirclePass->SetInput("u_Camera", m_CBCamera);
			SK_CORE_VERIFY(m_CirclePass->Validate());
			m_CirclePass->Bake();

			m_CircleVertexBuffer = VertexBuffer::Create(DefaultCircleVertices * sizeof CircleVertex);
			m_CircleVertexData.Allocate(DefaultCircleVertices * sizeof CircleVertex);
			m_CircleIndexBuffer = m_QuadIndexBuffer;
		}
		
		// Line
		{
			PipelineSpecification pipelineSpecs;
			pipelineSpecs.Shader = Renderer::GetShaderLibrary()->Get("Line");
			pipelineSpecs.Layout = lineVertexLayout;
			pipelineSpecs.DebugName = "Renderer2D-Line";
			pipelineSpecs.Primitve = PrimitiveType::Line;
			pipelineSpecs.DepthEnabled = m_Specifications.UseDepthTesting;
			pipelineSpecs.WriteDepth = true;
			pipelineSpecs.DepthOperator = CompareOperator::LessEqual;
			m_LinePipeline = Pipeline::Create(pipelineSpecs, targetFramebuffer->GetFramebufferInfo());

			RenderPassSpecification specification;
			specification.Layout = pipelineSpecs.Shader->GetLayout();
			specification.TargetFramebuffer = targetFramebuffer;
			specification.DebugName = pipelineSpecs.DebugName;

			m_LinePass = RenderPass::Create(specification);
			m_LinePass->SetInput("u_Camera", m_CBCamera);
			SK_CORE_VERIFY(m_LinePass->Validate());
			m_LinePass->Bake();

			m_LineVertexBuffer = VertexBuffer::Create(DefaultLineVertices * sizeof LineVertex);
			m_LineVertexData.Allocate(DefaultLineVertices * sizeof LineVertex);
		}

		// Text
		{
			PipelineSpecification pipelineSpec;
			pipelineSpec.Shader = Renderer::GetShaderLibrary()->Get("Text");
			pipelineSpec.Layout = {
				{ VertexDataType::Float3, "Position" },
				{ VertexDataType::Float4, "Color" },
				{ VertexDataType::Float2, "TexCoord" },
				{ VertexDataType::UInt, "ID" }
			};
			pipelineSpec.DebugName = "Renderer2D-Text";
			pipelineSpec.DepthEnabled = m_Specifications.UseDepthTesting;
			pipelineSpec.WriteDepth = true;
			pipelineSpec.DepthOperator = CompareOperator::Less;
			m_TextPipeline = Pipeline::Create(pipelineSpec, targetFramebuffer->GetFramebufferInfo());

			RenderPassSpecification renderPassSpecification;
			renderPassSpecification.Layout = pipelineSpec.Shader->GetLayout();
			renderPassSpecification.TargetFramebuffer = targetFramebuffer;
			renderPassSpecification.DebugName = pipelineSpec.DebugName;
			m_TextPass = RenderPass::Create(renderPassSpecification);
			m_TextPass->SetInput("u_Camera", m_CBCamera);
			SK_CORE_VERIFY(m_TextPass->Validate());
			m_TextPass->Bake();

			m_TextMaterial = Material::Create(pipelineSpec.Shader->GetLayout(), MaterialResourceInfo::None(), "Text");
			m_TextMaterial->Set("g_FontAtlas", Renderer::GetBlackTexture()); // #TODO default font
			m_TextMaterial->Bake();

			m_TextVertexBuffer = VertexBuffer::Create(DefaultTextVertices * sizeof(TextVertex));
			m_TextIndexBuffer = m_QuadIndexBuffer;

			m_TextVertexData.Allocate(DefaultTextVertices * sizeof TextVertex);
		}

		constexpr float delta = (2.0f * Math::PI) / (float)MaxCircleVertexPositions;
		for (uint32_t i = 0; i < MaxCircleVertexPositions; i++)
		{
			const float r0 = (float)i * delta;
			float x = glm::sin(r0) * 0.5f;
			float y = glm::cos(r0) * 0.5f;

			m_CircleVertexPositions[i] = { x, y, 0.0f, 1.0f };
		}

	}

	void Renderer2D::ShutDown()
	{
		SK_PROFILE_FUNCTION();

		m_QuadVertexData.Release();
		m_CircleVertexData.Release();
		m_LineVertexData.Release();
		m_TextVertexData.Release();
	}

	void Renderer2D::Resize(uint32_t width, uint32_t height)
	{
		m_Specifications.Width = width;
		m_Specifications.Height = height;

		//m_QuadPass->GetTargetFramebuffer()->Resize(width, height);
		//m_CirclePass->GetTargetFramebuffer()->Resize(width, height);
		m_LinePass->GetTargetFramebuffer()->Resize(width, height);
		//m_TextPass->GetTargetFramebuffer()->Resize(width, height);
	}

	void Renderer2D::BeginScene(const glm::mat4& viewProj)
	{
		SK_PROFILE_FUNCTION();
		
		SK_CORE_VERIFY(!m_Active);

		m_Active = true;

		m_ViewProj = viewProj;

		m_QuadBatches.clear();
		m_QuadIndexCount = 0;
		m_QuadVertexCount = 0;
		m_QuadBatch = &m_QuadBatches.emplace_back(0);
		m_CircleIndexCount = 0;
		m_CircleVertexCount = 0;
		m_LineVertexCount = 0;
		m_TextIndexCount = 0;
		m_TextVertexCount = 0;

		m_Statistics = Statistics();
	}

	void Renderer2D::EndScene()
	{
		SK_PROFILE_FUNCTION();

		SK_CORE_VERIFY(m_Active);

		m_CommandBuffer->Begin();

		Renderer::Submit([commandBuffer = m_CommandBuffer, camera = m_CBCamera, viewProjection = m_ViewProj]()
		{
			Renderer::RT_WriteBuffer(commandBuffer, camera, viewProjection);
		});

		GeometryPass();

		m_CommandBuffer->End();
		m_CommandBuffer->Execute();

		m_Statistics.GeometryPassTime += m_CommandBuffer->GetGPUExecutionTime("GeometryPass");
		m_Statistics.QuadPassTime += m_CommandBuffer->GetGPUExecutionTime("QuadPass");
		m_Statistics.CirclePassTime += m_CommandBuffer->GetGPUExecutionTime("CirclePass");
		m_Statistics.LinePassTime += m_CommandBuffer->GetGPUExecutionTime("LinePass");
		m_Statistics.TextPassTime += m_CommandBuffer->GetGPUExecutionTime("TextPass");

		m_Active = false;
	}

	void Renderer2D::DrawQuad(const glm::vec2& position, const glm::vec2& scaling, const glm::vec4& color, uint32_t id)
	{
		DrawQuad({ position.x, position.y, 0.0f }, { scaling.x, scaling.y, 1.0f }, color, id);
	}

	void Renderer2D::DrawQuad(const glm::vec3& position, const glm::vec3& scaling, const glm::vec4& color, uint32_t id)
	{
		DrawQuad(position, scaling, Renderer::GetWhiteTexture(), glm::vec2(1.0f), color, id);
	}

	void Renderer2D::DrawQuad(const glm::vec2& position, const glm::vec2& scaling, const Ref<Texture2D>& texture, const glm::vec2& tilingfactor, const glm::vec4& tintcolor, uint32_t id)
	{
		DrawQuad({ position.x, position.y, 0.0f }, { scaling.x, scaling.y, 1.0f }, texture, tilingfactor, tintcolor, id);
	}

	void Renderer2D::DrawQuad(const glm::vec3& position, const glm::vec3& scaling, const Ref<Texture2D>& texture, const glm::vec2& tilingfactor, const glm::vec4& tintcolor, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), position) *
			glm::scale(glm::mat4(1), scaling);

		DrawQuad(transform, texture, tilingfactor, tintcolor, id);
	}

	void Renderer2D::DrawRotatedQuad(const glm::vec2& position, float rotation, const glm::vec2& scaling, const glm::vec4& color, uint32_t id)
	{
		DrawRotatedQuad({ position.x, position.y, 0.0f }, { 0.0f, 0.0f, rotation }, { scaling.x, scaling.y, 1.0f }, color, id);
	}

	void Renderer2D::DrawRotatedQuad(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scaling, const glm::vec4& color, uint32_t id)
	{
		DrawRotatedQuad(position, rotation, scaling, Renderer::GetWhiteTexture(), glm::vec2(1.0f), color, id);
	}

	void Renderer2D::DrawRotatedQuad(const glm::vec2& position, float rotation, const glm::vec2& scaling, const Ref<Texture2D>& texture, const glm::vec2& tilingfactor, const glm::vec4& tintcolor, uint32_t id)
	{
		DrawRotatedQuad({ position.x, position.y, 0.0f }, { 0.0f, 0.0f, rotation }, { scaling.x, scaling.y, 1.0f }, texture, tilingfactor, tintcolor, id);
	}

	void Renderer2D::DrawRotatedQuad(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scaling, const Ref<Texture2D>& texture, const glm::vec2& tilingfactor, const glm::vec4& tintcolor, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), position) *
			glm::toMat4(glm::quat(rotation)) *
			glm::scale(glm::mat4(1), scaling);

		DrawQuad(transform, texture, tilingfactor, tintcolor, id);
	}

	void Renderer2D::DrawQuad(const glm::mat4& transform, const glm::vec4& color, uint32_t id)
	{
		DrawQuad(transform, Renderer::GetWhiteTexture(), glm::vec2(1.0f), color, id);
	}

	void Renderer2D::DrawQuad(const glm::mat4& transform, Ref<Texture2D> texture, const glm::vec2& tilingfactor, const glm::vec4& color, uint32_t id)
	{
		SK_CORE_VERIFY(m_Active);

		uint32_t textureSlot = AddTexture(texture ? texture : Renderer::GetWhiteTexture());

		auto& batch = *m_QuadBatch;
		AssureQuadVertexDataSize();

		QuadVertex* memory = m_QuadVertexData.At<QuadVertex>(batch.VertexOffset + batch.VertexCount);
		for (uint32_t i = 0; i < 4; i++)
		{
			memory->WorldPosition = transform * m_QuadVertexPositions[i];
			memory->Color = color;
			memory->Tex = m_TextureCoords[i];
			memory->TextureSlot = textureSlot;
			memory->TilingFactor = tilingfactor;
			memory->ID = id;
			memory++;
		}

		batch.VertexCount += 4;
		batch.IndexCount += 6;
		m_QuadIndexCount += 6;
		m_QuadVertexCount += 4;

		m_Statistics.QuadCount++;
		m_Statistics.VertexCount += 4;
		m_Statistics.IndexCount += 6;
	}

	void Renderer2D::DrawFilledCircle(const glm::vec2& position, const glm::vec2& scaling, const glm::vec4& color, float thickness, float fade, uint32_t id)
	{
		DrawFilledCircle({ position.x, position.y, 0.0f }, { scaling.x, scaling.y, 1.0f }, color, thickness, fade, id);
	}

	void Renderer2D::DrawFilledCircle(const glm::vec3& position, const glm::vec3& scaling, const glm::vec4& color, float thickness, float fade, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), position) *
			glm::scale(glm::mat4(1), scaling);

		DrawFilledCircle(transform, color, thickness, fade, id);
	}

	void Renderer2D::DrawFilledCircle(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scaling, const glm::vec4& color, float thickness, float fade, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), position) *
			glm::toMat4(glm::quat(rotation)) /*glm::eulerAngleXYZ(rotation.x, rotation.y, rotation.z)*/ *
			glm::scale(glm::mat4(1), scaling);

		DrawFilledCircle(transform, color, thickness, fade, id);
	}

	void Renderer2D::DrawFilledCircle(const glm::mat4& transform, const glm::vec4& color, float thickness, float fade, uint32_t id)
	{
		SK_CORE_VERIFY(m_Active);

		AssureCircleVertexDataSize();

		CircleVertex* memory = m_CircleVertexData.At<CircleVertex>(m_CircleVertexCount);
		for (uint32_t i = 0; i < 4; i++)
		{
			memory->WorldPosition = transform * m_QuadVertexPositions[i];
			memory->LocalPosition = m_QuadVertexPositions[i] * 2.0f;
			memory->Color = color;
			memory->Thickness = thickness;
			memory->Fade = fade;
			memory->ID = id;
			memory++;
		}

		m_CircleVertexCount += 4;
		m_CircleIndexCount += 6;

		m_Statistics.CircleCount++;
		m_Statistics.VertexCount += 4;
		m_Statistics.IndexCount += 6;
	}

	void Renderer2D::DrawCircle(const glm::vec2& position, float radius, const glm::vec4& color, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), glm::vec3(position, 0.0f)) *
			glm::scale(glm::mat4(1), glm::vec3(radius * 2.0f));

		DrawCircle(transform, color, id);
	}

	void Renderer2D::DrawCircle(const glm::vec3& position, const glm::vec3& rotation, float radius, const glm::vec4& color, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), position) *
			glm::toMat4(glm::quat(rotation)) /*glm::eulerAngleXYZ(rotation.x, rotation.y, rotation.z)*/ *
			glm::scale(glm::mat4(1), glm::vec3(radius * 2.0f));

		DrawCircle(transform, color, id);
	}

	void Renderer2D::DrawCircle(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scale, const glm::vec4& color, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), position) *
			glm::toMat4(glm::quat(rotation)) /*glm::eulerAngleXYZ(rotation.x, rotation.y, rotation.z)*/ *
			glm::scale(glm::mat4(1), scale);

		DrawCircle(transform, color, id);
	}

	void Renderer2D::DrawCircle(const glm::mat4& transform, const glm::vec4& color, uint32_t id)
	{
		SK_CORE_VERIFY(m_Active);
		for (uint32_t i = 0; i < m_CircleVertexPositions.size() - 1; i++)
		{
			glm::vec3 p0 = (transform * m_CircleVertexPositions[i + 0]).xyz;
			glm::vec3 p1 = (transform * m_CircleVertexPositions[i + 1]).xyz;
			DrawLine(p0, p1, color, id);
		}
		glm::vec3 p0 = (transform * m_CircleVertexPositions.back()).xyz;
		glm::vec3 p1 = (transform * m_CircleVertexPositions.front()).xyz;
		DrawLine(p0, p1, color, id);
	}

	void Renderer2D::DrawLine(const glm::vec2& pos0, const glm::vec2& pos1, const glm::vec4& color, uint32_t id)
	{
		DrawLine({ pos0.x, pos0.y, 0.0f }, { pos1.x, pos1.y, 0.0f }, color, id);
	}

	void Renderer2D::DrawLine(const glm::vec3& pos0, const glm::vec3& pos1, const glm::vec4& color, uint32_t id)
	{
		SK_CORE_VERIFY(m_Active);

		AssureLineVertexDataSize();

		LineVertex* memory = m_LineVertexData.At<LineVertex>(m_LineVertexCount);
		memory->WorldPosition = pos0;
		memory->Color = color;

		memory++;
		memory->WorldPosition = pos1;
		memory->Color = color;

		m_LineVertexCount += 2;

		m_Statistics.LineCount++;
		m_Statistics.VertexCount += 2;
	}


	void Renderer2D::DrawRect(const glm::vec2& position, const glm::vec2& scaling, const glm::vec4& color, uint32_t id)
	{
		DrawRect({ position.x, position.y, 0.0f }, { scaling.x, scaling.y, 1.0f }, color, id);
	}

	void Renderer2D::DrawRect(const glm::vec3& position, const glm::vec3& scaling, const glm::vec4& color, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), position) *
			glm::scale(glm::mat4(1), scaling);

		DrawRect(transform, color, id);
	}

	void Renderer2D::DrawRect(const glm::vec2& position, float rotation, const glm::vec2& scaling, const glm::vec4& color, uint32_t id)
	{
		DrawRect({ position.x, position.y, 0.0f }, { 0.0f, 0.0f, rotation }, { scaling.x, scaling.y, 1.0f }, color, id);
	}

	void Renderer2D::DrawRect(const glm::vec3& position, const glm::vec3& rotation, const glm::vec3& scaling, const glm::vec4& color, uint32_t id)
	{
		const glm::mat4 transform =
			glm::translate(glm::mat4(1), position) *
			glm::toMat4(glm::quat(rotation)) /*glm::eulerAngleXYZ(rotation.x, rotation.y, rotation.z)*/ *
			glm::scale(glm::mat4(1), scaling);

		DrawRect(transform, color, id);
	}

	void Renderer2D::DrawRect(const glm::mat4& transform, const glm::vec4& color, uint32_t id)
	{
		SK_CORE_VERIFY(m_Active);

		glm::vec3 p0 = transform * m_QuadVertexPositions[0];
		glm::vec3 p1 = transform * m_QuadVertexPositions[1];
		glm::vec3 p2 = transform * m_QuadVertexPositions[2];
		glm::vec3 p3 = transform * m_QuadVertexPositions[3];

		DrawLine(p0, p1, color, id);
		DrawLine(p1, p2, color, id);
		DrawLine(p2, p3, color, id);
		DrawLine(p3, p0, color, id);
	}

	void Renderer2D::DrawString(const std::string& string, Ref<Font> font, const glm::mat4& transform, float kerning, float lineSpacing, const glm::vec4& color, uint32_t id)
	{
		SK_CORE_VERIFY(m_Active);

		const auto& fontGeometry = font->GetMSDFData()->FontGeometry;
		const auto& metrics = fontGeometry.getMetrics();
		Ref<Texture2D> fontAtlas = font->GetFontAtlas();

		float x = 0.0f;
		float y = 0.0f;
		float fsScale = 1.0f / (float)(metrics.ascenderY - metrics.descenderY);
		
		std::vector<uint32_t> unicodeString;
		msdf_atlas::utf8Decode(unicodeString, string.c_str());

		AssureTextVertexDataSize((uint32_t)unicodeString.size());
		m_TextMaterial->Set("g_FontAtlas", fontAtlas);

		for (size_t index = 0; index < unicodeString.size(); index++)
		{
			const char32_t character = unicodeString[index];
			const char32_t nextCharacter = (index + 1) >= unicodeString.size() ? ' ' : unicodeString[index + 1];

			if (character == '\n')
			{
				x = 0.0f;
				y -= (float)metrics.lineHeight + lineSpacing;
				continue;
			}

			auto glyph = fontGeometry.getGlyph(character);
			if (!glyph)
				glyph = fontGeometry.getGlyph('?');
			if (!glyph)
				continue;

			double al, ab, ar, at;
			glyph->getQuadAtlasBounds(al, ab, ar, at);
			glm::vec2 textCoordMin = glm::vec2(al, ab);
			glm::vec2 textCoordMax = glm::vec2(ar, at);

			double pl, pb, pr, pt;
			glyph->getQuadPlaneBounds(pl, pb, pr, pt);
			glm::vec2 quadMin = glm::vec2(pl, pb);
			glm::vec2 quadMax = glm::vec2(pr, pt);

			quadMin *= fsScale;
			quadMax *= fsScale;
			quadMin += glm::vec2(x, y);
			quadMax += glm::vec2(x, y);

			float texelWidth = 1.0f / fontAtlas->GetWidth();
			float texelHeight = 1.0f / fontAtlas->GetHeight();
			textCoordMin *= glm::vec2(texelWidth, texelHeight);
			textCoordMax *= glm::vec2(texelWidth, texelHeight);

			double advance = glyph->getAdvance();
			fontGeometry.getAdvance(advance, character, nextCharacter);

			x += fsScale * (float)advance + kerning;

			// Render
			const std::array<glm::vec2, 4> quadPositions = { glm::vec2(quadMin.x, quadMax.y), quadMax, glm::vec2(quadMax.x,quadMin.y), quadMin };
			const std::array<glm::vec2, 4> textCoords = { glm::vec2(textCoordMin.x, textCoordMax.y), textCoordMax, glm::vec2(textCoordMax.x,textCoordMin.y), textCoordMin };

			TextVertex* vertex = m_TextVertexData.At<TextVertex>(m_TextVertexCount);
			for (uint32_t i = 0; i < 4; i++)
			{
				vertex->WorldPosition = transform * glm::vec4(quadPositions[i], 0.0f, 1.0f);
				vertex->Color = color;
				vertex->TexCoord = textCoords[i];
				vertex->ID = id;
				vertex++;
			}

			m_TextVertexCount += 4;
			m_TextIndexCount += 6;

			m_Statistics.GlyphCount++;
			m_Statistics.VertexCount += 4;
			m_Statistics.IndexCount += 6;
		}

	}

	void Renderer2D::GeometryPass()
	{
		SK_PROFILE_FUNCTION();

		m_CommandBuffer->BeginTimer("GeometryPass");

		uint32_t maxIndexCount = std::max({ m_QuadIndexCount, m_CircleIndexCount, m_TextIndexCount });
		if (m_QuadIndexBuffer->GetCount() < maxIndexCount)
			ResizeQuadIndexBuffer(maxIndexCount);

		if (m_QuadVertexBuffer->GetByteSize() < m_QuadVertexData.Size)
			m_QuadVertexBuffer->Resize(m_QuadVertexData.Size);

		if (m_CircleVertexBuffer->GetByteSize() < m_CircleVertexData.Size)
			m_CircleVertexBuffer->Resize(m_CircleVertexData.Size);

		if (m_LineVertexBuffer->GetByteSize() < m_LineVertexData.Size)
			m_LineVertexBuffer->Resize(m_LineVertexData.Size);

		if (m_TextVertexBuffer->GetByteSize() < m_LineVertexData.Size)
			m_TextVertexBuffer->Resize(m_LineVertexData.Size);

		if (ScopedGpuTimer timer(m_CommandBuffer, "QuadPass");
			m_QuadIndexCount)
		{
			Renderer::WriteBuffer(m_CommandBuffer, m_QuadVertexBuffer, m_QuadVertexData.Range(m_QuadVertexCount * sizeof(QuadVertex)));
			Renderer::BeginRenderPass(m_CommandBuffer, m_QuadPass);

			uint32_t batchIndex = 0;
			uint32_t indexOffset = 0;
			uint32_t vertexOffset = 0;
			for (const auto& batch : m_QuadBatches)
			{
				auto material = PrepareMaterial(batchIndex, batch);
				SK_CORE_VERIFY(material);

				nvrhi::DrawArguments drawArgs;
				drawArgs.vertexCount = batch.IndexCount;
				drawArgs.startIndexLocation = indexOffset;
				Renderer::RenderGeometry(m_CommandBuffer, m_QuadPipeline, material, m_QuadVertexBuffer, m_QuadIndexBuffer, drawArgs);

				indexOffset += batch.IndexCount;
				vertexOffset += batch.VertexCount;
				m_Statistics.DrawCalls++;
				batchIndex++;
			}
			Renderer::EndRenderPass(m_CommandBuffer, m_QuadPass);
		}

		if (ScopedGpuTimer timer(m_CommandBuffer, "CirclePass");
			m_CircleIndexCount)
		{
			Renderer::WriteBuffer(m_CommandBuffer, m_CircleVertexBuffer, m_CircleVertexData.Range(m_CircleVertexCount * sizeof(CircleVertex)));

			Renderer::BeginRenderPass(m_CommandBuffer, m_CirclePass);
			Renderer::RenderGeometry(m_CommandBuffer, m_CirclePipeline, nullptr, m_CircleVertexBuffer, m_CircleIndexBuffer, m_CircleIndexCount);
			Renderer::EndRenderPass(m_CommandBuffer, m_CirclePass);

			m_Statistics.DrawCalls++;
		}

		if (ScopedGpuTimer timer(m_CommandBuffer, "LinePass");
			m_LineVertexCount)
		{
			Renderer::WriteBuffer(m_CommandBuffer, m_LineVertexBuffer, m_LineVertexData.Range(m_LineVertexCount * sizeof(LineVertex)));

			Renderer::BeginRenderPass(m_CommandBuffer, m_LinePass);
			Renderer::RenderGeometry(m_CommandBuffer, m_LinePipeline, nullptr, m_LineVertexBuffer, nullptr, m_LineVertexCount);
			Renderer::EndRenderPass(m_CommandBuffer, m_LinePass);

			m_Statistics.DrawCalls++;
		}

		if (ScopedGpuTimer timer(m_CommandBuffer, "TextPass");
			m_TextIndexCount)
		{
			m_TextMaterial->Update();

			Renderer::WriteBuffer(m_CommandBuffer, m_TextVertexBuffer, m_TextVertexData.Range(m_TextVertexCount * sizeof(TextVertex)));

			Renderer::BeginRenderPass(m_CommandBuffer, m_TextPass);
			Renderer::RenderGeometry(m_CommandBuffer, m_TextPipeline, m_TextMaterial, m_TextVertexBuffer, m_TextIndexBuffer, m_TextIndexCount);
			Renderer::EndRenderPass(m_CommandBuffer, m_TextPass);

			m_Statistics.DrawCalls++;
		}

		m_CommandBuffer->EndTimer();
	}

	void Renderer2D::AssureQuadVertexDataSize()
	{
		if (m_QuadBatch->VertexOffset + m_QuadBatch->VertexCount >= m_QuadVertexData.Size / sizeof(QuadVertex))
		{
			m_QuadVertexData.Resize(m_QuadVertexData.Size * 2);
			Allocator::SetMemoryDescription(m_QuadVertexData.Data, "QuadVertexData");
		}
	}

	void Renderer2D::AssureCircleVertexDataSize()
	{
		if (m_CircleVertexCount >= m_CircleVertexData.Size / sizeof(CircleVertex))
			m_CircleVertexData.Resize(m_CircleVertexData.Size * 2);
	}

	void Renderer2D::AssureLineVertexDataSize()
	{
		if (m_LineVertexCount >= m_LineVertexData.Size / sizeof(LineVertex))
			m_LineVertexData.Resize(m_LineVertexData.Size * 2);
	}

	void Renderer2D::AssureTextVertexDataSize(uint32_t glyphCount)
	{
		if ((m_TextVertexCount + glyphCount * 4) >= m_TextVertexData.Size / sizeof(TextVertex))
			m_TextVertexData.Resize(std::max<uint64_t>(m_TextVertexData.Size * 2, m_TextVertexCount + glyphCount * sizeof TextVertex * 4));
	}

	uint32_t Renderer2D::AddTexture(Ref<Texture2D> texture)
	{
		SK_CORE_VERIFY(texture);

		uint32_t index = 0;
		for (const auto& tex : m_QuadBatch->Textures)
		{
			if (tex == texture)
				return index;

			index++;
		}

		if (index >= MaxTextureSlots)
		{
			m_QuadBatch = &m_QuadBatches.emplace_back(m_QuadBatch->VertexOffset + m_QuadBatch->VertexCount);
		}

		SK_CORE_ASSERT(m_QuadBatch->Textures.size() == index);
		SK_CORE_ASSERT(m_QuadBatch->Textures.size() < 16);
		m_QuadBatch->Textures.push_back(texture);
		m_Statistics.TextureCount++;
		return index;
	}

	Ref<Material> Renderer2D::PrepareMaterial(uint32_t batchIndex, const QuadBatch& batch)
	{
		if (batchIndex >= m_Materials.size())
		{
			m_Materials.push_back(Material::Create(m_QuadPipeline->GetSpecification().Shader->GetLayout(), MaterialResourceInfo::None(), fmt::format("Renderer2D - Quad-{}", batchIndex)));
		}

		auto material = m_Materials[batchIndex];

		for (uint32_t arrayIndex = 0; arrayIndex < MaxTextureSlots; arrayIndex++)
		{
			if (arrayIndex < batch.Textures.size() && batch.Textures[arrayIndex])
				material->Set("u_Textures", batch.Textures[arrayIndex], arrayIndex);
			else
				material->Set("u_Textures", Renderer::GetWhiteTexture(), arrayIndex);
		}

		material->Update();
		return material;
	}

	void Renderer2D::ResizeQuadIndexBuffer(uint32_t indexCount)
	{
		SK_CORE_VERIFY((indexCount % 6) == 0);
		m_QuadIndexBuffer->Resize(indexCount);

		Renderer::Submit([commandBuffer = m_CommandBuffer, indexBuffer = m_QuadIndexBuffer, indexCount]()
		{
			uint32_t* quadIndices = sknew uint32_t[indexCount];
			for (uint32_t i = 0, j = 0; i < indexCount; i += 6, j += 4)
			{
				quadIndices[i + 0] = j + 0;
				quadIndices[i + 1] = j + 1;
				quadIndices[i + 2] = j + 2;

				quadIndices[i + 3] = j + 2;
				quadIndices[i + 4] = j + 3;
				quadIndices[i + 5] = j + 0;
			}
			Renderer::RT_WriteBuffer(commandBuffer, indexBuffer, { quadIndices, (uint64_t)indexCount * sizeof(uint32_t) });
			skdelete[] quadIndices;
		});
	}

}
