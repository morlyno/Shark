#pragma once

#include "Shark/Core/Base.h"
#include "Shark/Core/Buffer.h"
#include "Shark/Core/stl.h"

#include "Shark/Render/ShaderInputManager.h"

#include <choc/containers/choc_SmallVector.h>

namespace Shark {
	class RenderCommandBuffer;
	class BindingLayout;
	
	class Image2D;
	class Texture2D;
	class TextureCube;
	class ViewableResource;
	class Sampler;

	class ConstantBuffer;
}

namespace Shark {

	struct MaterialResourceInfo
	{
		struct BufferInfo
		{
			std::string Name;
			uint64_t    StructSize = 0;
		};

		choc::SmallVector<BufferInfo, 1> Buffers;

		static MaterialResourceInfo None();
		static MaterialResourceInfo PBR();
	};

	class Material : public RefCount
	{
	public:
		static Ref<Material> Create(RefArg<BindingLayout> layout, const MaterialResourceInfo& resourceInfo, std::string name = {}) { return Ref<Material>::Create(layout, resourceInfo, std::move(name)); }

	public:
		void Bake();
		void MT_Bake();
		void Update();
		bool Validate() const;

		RefArg<BindingLayout> GetLayout() const { return m_Layout; }
		const std::string& GetName() const { return m_Name; }
		void SetName(std::string name) { m_Name = std::move(name); }
		ShaderInputManager& GetInputManager() { return m_InputManager; }
		const ShaderInputManager& GetInputManager() const { return m_InputManager; }

		void Set(std::string_view name, RefArg<Image2D> image, uint32_t arrayIndex = 0);
		void Set(std::string_view name, RefArg<Texture2D> texture, uint32_t arrayIndex = 0);
		void Set(std::string_view name, RefArg<TextureCube> textureCube, uint32_t arrayIndex = 0);
		void Set(std::string_view name, RefArg<Sampler> sampler, uint32_t arrayIndex = 0);

		void SetInput(std::string_view name, RefArg<ViewableResource> viewable,    const InputViewArgs& viewArgs, uint32_t arrayIndex = 0);
		void SetInput(std::string_view name, RefArg<TextureCube>      textureCube, const InputViewArgs& viewArgs, uint32_t arrayIndex = 0);

		void Write(RefArg<RenderCommandBuffer> commandBuffer, std::string_view name, BufferHandle data);

		auto GetInputBuffer(std::string_view name) -> RefArg<ConstantBuffer>;

	public:
		Material(RefArg<BindingLayout> layout, const MaterialResourceInfo& resourceInfo, std::string name);
		~Material();

	private:
		std::string m_Name;

		Ref<BindingLayout> m_Layout;
		ShaderInputManager m_InputManager;
		stl::unordered_map<std::string, Ref<ConstantBuffer>> m_ConstantBuffers;
	};

}
