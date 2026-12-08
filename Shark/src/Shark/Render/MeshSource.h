#pragma once

#include "Shark/Asset/Asset.h"
#include "Shark/Math/AABB.h"

namespace Shark {
	class VertexBuffer;
	class IndexBuffer;

	class Skeleton;
	class Animation;
}

namespace Shark {

	struct Vertex
	{
		glm::vec3 Position;
		glm::vec3 Normal;
		glm::vec3 Tangent;
		glm::vec3 Bitangent;
		glm::vec2 Texcoord;
	};

	struct Index
	{
		uint32_t Vertex1;
		uint32_t Vertex2;
		uint32_t Vertex3;
	};

	struct Submesh
	{
		uint32_t BaseVertex = 0;
		uint32_t BaseIndex = 0;
		uint32_t VertexCount = 0;
		uint32_t IndexCount = 0;
		uint32_t MaterialIndex = 0;
		AABB BoundingBox;
		std::string MeshName;
		bool IsRigged = false;
	};

	struct MeshNode
	{
		uint32_t Parent = (uint32_t)-1;
		std::vector<uint32_t> Children;
		std::vector<uint32_t> Submeshes;

		std::string Name;
		glm::mat4 Transform;
		glm::mat4 LocalTransform;

		bool IsRoot() const { return Parent == (uint32_t)-1; }
	};

	struct BoneInfo
	{
		glm::mat4 InverseBindPose;
		size_t BoneIndex;
	};

	struct BoneInfluence
	{
		uint32_t BoneInfoIndices[4] = { 0, 0, 0, 0 };
		float Weight[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	};

	class MeshSource : public Asset
	{
	public:
		MeshSource();
		virtual ~MeshSource();

		auto GetName() const                  -> const std::string& { return m_Name; }

		bool HasSubmesh(uint32_t index) const                                { return index < m_Submeshes.size(); }
		auto GetSubmesh(uint32_t index) const -> const Submesh&              { return m_Submeshes[index]; }
		auto GetSubmeshes() const             -> const std::vector<Submesh>& { return m_Submeshes; }

		auto GetMaterials() const             -> const std::vector<AssetHandle>& { return m_Materials; }

		auto GetIndices() const               -> const std::vector<Index>&         { return m_Indices; }
		auto GetVertices() const              -> const std::vector<Vertex>&        { return m_Vertices; }
		auto GetBoneInfluences() const        -> const std::vector<BoneInfluence>& { return m_BoneInfluences; }

		auto GetIndexBuffer() const           -> RefArg<IndexBuffer>  { return m_IndexBuffer; }
		auto GetVertexBuffer() const          -> RefArg<VertexBuffer> { return m_VertexBuffer; }
		auto GetBoneInfluenceBuffer() const   -> RefArg<VertexBuffer> { return m_BoneInfluenceBuffer; }

		auto GetRootNode() const              -> const MeshNode&              { return m_Nodes[0]; }
		auto GetNodes() const                 -> const std::vector<MeshNode>& { return m_Nodes; }

		auto GetBoundingBox() const           -> const AABB& { return m_BoundingBox; }

		bool HasSkeleton() const                                 { return m_Skeleton != nullptr; }
		auto GetSkeleton() const              -> const Skeleton& { return *m_Skeleton; }
		auto GetBoneInfos() const             -> const auto&     { return m_BoneInfos; }

		auto GetAnimation(size_t index) const                    -> const Animation&      { return *m_Animations[index]; }
		auto FindAnimation(std::string_view animationName) const -> std::optional<size_t>;
		auto GetAnimationName(size_t index) const                -> const std::string&    { return m_AnimationNames[index]; }
		auto GetAnimationNames() const                           -> const auto&           { return m_AnimationNames; }
		auto GetAnimationCount() const                           -> size_t                { return m_Animations.size(); }

	public:
		virtual AssetType GetAssetType() const override { return GetStaticType(); }
		static AssetType GetStaticType() { return AssetType::MeshSource; }

		static Ref<MeshSource> Create() { return Ref<MeshSource>::Create(); }

	private:
		std::string m_Name;
		std::vector<Vertex> m_Vertices;
		std::vector<Index> m_Indices;

		Ref<VertexBuffer> m_VertexBuffer;
		Ref<VertexBuffer> m_BoneInfluenceBuffer;
		Ref<IndexBuffer> m_IndexBuffer;
		std::vector<AssetHandle> m_Materials;

		std::vector<Submesh> m_Submeshes;
		std::vector<MeshNode> m_Nodes;

		Scope<Skeleton> m_Skeleton;
		std::vector<BoneInfo> m_BoneInfos;
		std::vector<BoneInfluence> m_BoneInfluences;
		std::vector<std::string> m_AnimationNames;
		std::vector<Scope<Animation>> m_Animations;

		AABB m_BoundingBox;

		friend class MeshSourceSerializer;
		friend class AssimpMeshImporter;
	};

}
