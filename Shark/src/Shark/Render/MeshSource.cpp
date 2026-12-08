#include "skpch.h"
#include "MeshSource.h"

#include "Shark/Render/Buffers.h"

#include "Shark/Animation/Animation.h"
#include "Shark/Animation/Skeleton.h"

namespace Shark {

	MeshSource::MeshSource()
	{

	}

	MeshSource::~MeshSource()
	{

	}

	std::optional<size_t> MeshSource::FindAnimation(std::string_view animationName) const
	{
		for (size_t i = 0; i < m_AnimationNames.size(); i++)
			if (m_AnimationNames[i] == animationName)
				return i;
		return std::nullopt;
	}

}
