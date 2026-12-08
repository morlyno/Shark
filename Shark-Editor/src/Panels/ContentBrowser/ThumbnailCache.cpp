#include "ThumbnailCache.h"

#include "Shark/Core/Application.h"
#include "Shark/Core/Project.h"

#include "Shark/Asset/AssetManager.h"
#include "Shark/Asset/AssetManager/EditorAssetManager.h"

#include "Shark/Render/DeviceManager.h"
#include "Shark/Render/Renderer.h"
#include "Shark/Render/RenderCommandBuffer.h"
#include "Shark/Render/Image.h"

#include "Shark/File/FileSystem.h"
#include "Shark/File/Serialization/FileStream.h"
#include "Shark/Debug/Profiler.h"

namespace Shark {

	namespace utils {

		static std::filesystem::path GetCacheDirectory()
		{
			return "Cache/Thumbnail";
		}

		static void CreateCacheDirectoryIfNeeded()
		{
			const auto cacheDirectory = GetCacheDirectory();
			if (!FileSystem::Exists(cacheDirectory))
				FileSystem::CreateDirectories(cacheDirectory);
		}

		static std::filesystem::path GetThumbnailCacheFilepath(AssetHandle handle)
		{
			return GetCacheDirectory() / fmt::format("{}.skthumb", handle);
		}

	}

	ThumbnailCache::ThumbnailCache()
	{
		m_CommandBuffer = RenderCommandBuffer::Create("ThumbnailCache - Copy");
	}

	ThumbnailCache::~ThumbnailCache()
	{

	}

	void ThumbnailCache::Clear()
	{
		SK_CORE_WARNING_TAG(Log::Tag::ThumbnailCache, "In memory cache cleared");
		m_Thumbnails.clear();
	}

	void ThumbnailCache::ClearDiscCache()
	{
		SK_CORE_WARNING_TAG(Log::Tag::ThumbnailCache, "Disc cache cleared");
		FileSystem::RemoveAll(utils::GetCacheDirectory());
	}

	void ThumbnailCache::ClearFor(std::span<const AssetHandle> handles)
	{
		uint32_t clearedAssets = 0;

		for (AssetHandle handle : handles)
		{
			clearedAssets += m_Thumbnails.erase(handle);
		}

		SK_CORE_WARNING_TAG(Log::Tag::ThumbnailCache, "In memory cache cleared ({} of {} requested)", clearedAssets, handles.size());
	}

	void ThumbnailCache::ClearDiscFor(std::span<const AssetHandle> handles)
	{
		uint32_t clearedAssets = 0;

		for (AssetHandle handle : handles)
		{
			std::filesystem::path cacheFile = utils::GetThumbnailCacheFilepath(handle);
			if (FileSystem::Exists(cacheFile))
			{
				FileSystem::Remove(cacheFile);
				clearedAssets++;
			}
		}

		SK_CORE_WARNING_TAG(Log::Tag::ThumbnailCache, "Disc cache cleared ({} of {} requested)", clearedAssets, handles.size());
	}

	bool ThumbnailCache::HasThumbnail(AssetHandle assetHandle)
	{
		SK_PROFILE_FUNCTION();
		if (m_Thumbnails.contains(assetHandle))
			return true;

		if (!LoadFromCacheAllowed())
			return false;

		std::filesystem::path cacheFile = utils::GetThumbnailCacheFilepath(assetHandle);
		return FileSystem::Exists(cacheFile);
	}

	bool ThumbnailCache::IsThumbnailCurrent(AssetHandle handle)
	{
		SK_PROFILE_FUNCTION();
		if (!HasThumbnail(handle))
			return false;

		if (!Project::GetEditorAssetManager()->HasExistingFilePath(handle))
			return true;

		uint64_t thumbnailTimestamp = 0;
		if (m_Thumbnails.contains(handle))
			thumbnailTimestamp = m_Thumbnails.at(handle).Timestamp;
		else
			thumbnailTimestamp = ReadTimestampFromCache(handle);

		const auto& metadata = Project::GetEditorAssetManager()->GetMetadata(handle);
		uint64_t lastWriteTime = metadata.LastWriteTime;
		if (lastWriteTime == 0/* && Project::GetActiveEditorAssetManager()->HasExistingFilePath(metadata)*/)
			lastWriteTime = FileSystem::GetLastWriteTime(Project::GetEditorAssetManager()->GetFilesystemPath(metadata));

		const bool current = thumbnailTimestamp == lastWriteTime;
		if (!current)
		{
			SK_CORE_TRACE_TAG(Log::Tag::ThumbnailCache, "Out of dat thumbnail found [{}] {}", metadata.Handle, metadata.FilePath);
			return false;
		}
		return true;
	}

	Ref<Image2D> ThumbnailCache::GetThumbnail(AssetHandle handle)
	{
		SK_PROFILE_FUNCTION();
		if (!HasThumbnail(handle))
			return nullptr;

		if (!m_Thumbnails.contains(handle))
			if (!LoadThumbnailFromDisc(handle))
				return nullptr;

		return m_Thumbnails.at(handle).Thumbnail;
	}

	void ThumbnailCache::SetThumbnail(AssetHandle assetHandle, Ref<Image2D> thumbnail)
	{
		SK_PROFILE_FUNCTION();

		uint64_t lastWriteTime = Project::GetEditorAssetManager()->GetMetadata(assetHandle).LastWriteTime;
		m_Thumbnails[assetHandle] = { thumbnail, lastWriteTime };
		SK_CORE_TRACE_TAG(Log::Tag::ThumbnailCache, "Thumbnail set (Handle={}, Timestamp={})", assetHandle, lastWriteTime);

		if (!m_ReadableImage || m_ReadableImage->GetWidth() != thumbnail->GetWidth() || m_ReadableImage->GetHeight() != thumbnail->GetHeight())
			m_ReadableImage = StagingImage2D::Create(thumbnail, nvrhi::CpuAccessMode::Read);

		m_CommandBuffer->Begin();
		Renderer::CopyImage(m_CommandBuffer, thumbnail, m_ReadableImage);
		m_CommandBuffer->End();
		m_CommandBuffer->Execute();

		Ref instance = this;
		Renderer::Submit([instance, assetHandle, thumbnail = m_ReadableImage, lastWriteTime]()
		{
			instance->WriteThumbnailToDisc(assetHandle, thumbnail, lastWriteTime);
		});
	}

	void ThumbnailCache::WriteThumbnailToDisc(AssetHandle handle, Ref<StagingImage2D> thumbnail, uint64_t lastWriteTime)
	{
		SK_PROFILE_FUNCTION();
		SK_CORE_INFO_TAG(Log::Tag::ThumbnailCache, "Writing Thumbnail to disc (Handle={}, Timestamp={})", handle, lastWriteTime);

		utils::CreateCacheDirectoryIfNeeded();
		std::filesystem::path cacheFile = utils::GetThumbnailCacheFilepath(handle);

		ThumbnailFileHeader header;
		header.Timestamp = lastWriteTime;
		header.Width = thumbnail->GetWidth();
		header.Height = thumbnail->GetHeight();

		Buffer memory;
		thumbnail->RT_OpenReadableBuffer(memory);

		FileStreamWriter stream(cacheFile);
		stream.WriteRaw(header);
		stream.WriteBuffer(memory);
		stream.Flush();

		thumbnail->RT_CloseReadableBuffer();
	}

	bool ThumbnailCache::LoadThumbnailFromDisc(AssetHandle handle)
	{
		SK_PROFILE_FUNCTION();
		std::filesystem::path cacheFile = utils::GetThumbnailCacheFilepath(handle);
		if (!FileSystem::Exists(cacheFile))
			return false;

		FileStreamReader stream(cacheFile);

		ThumbnailFileHeader header;
		stream.ReadRaw(header);

		UniqueBuffer imageData;
		stream.ReadBuffer(imageData);

		ImageSpecification specification;
		specification.Format = ImageFormat::RGBA;
		specification.Width = header.Width;
		specification.Height = header.Height;
		specification.DebugName = fmt::format("Thumbnail '{}'", handle);
		Ref<Image2D> image = Image2D::Create(specification);

		Renderer::GetDeviceManager()->ExecuteCommand(nvrhi::CommandQueue::Graphics, [image, &imageData](nvrhi::ICommandList* commandList)
		{
			commandList->writeTexture(image->GetHandle(), 0, 0, imageData.As<const void>(), image->GetWidth() * ImageUtils::GetFormatBPP(image->GetSpecification().Format));
		});

		m_Thumbnails[handle] = { image, header.Timestamp };

		m_LoadCount++;
		SK_CORE_INFO_TAG(Log::Tag::ThumbnailCache, "[FI={}] Loaded Thumbnail from disc (Handle={}, Timestamp={}", Application::Get().GetFrameCount(), handle, header.Timestamp);
		return true;
	}

	uint64_t ThumbnailCache::ReadTimestampFromCache(AssetHandle handle)
	{
		SK_PROFILE_FUNCTION();
		std::filesystem::path cacheFile = utils::GetThumbnailCacheFilepath(handle);
		if (!FileSystem::Exists(cacheFile))
			return 0;

		FileStreamReader stream(cacheFile);

		ThumbnailFileHeader header;
		stream.ReadRaw(header);

		return header.Timestamp;
	}

	bool ThumbnailCache::LoadFromCacheAllowed()
	{
		const uint64_t appFrameIndex = Application::Get().GetFrameCount();
		if (appFrameIndex != m_CurrentFrame)
		{
			m_LoadCount = 0;
			m_CurrentFrame = appFrameIndex;
		}

		return m_LoadCount < m_MaxLoadsPerFrame;
	}

}
