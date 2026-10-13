#pragma once

#include <filesystem>
#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "../Rendering/RenderTypes.h"
#include "../Resource/RGBInfo.h"

namespace Isatronia::Sprite
{
	struct SpriteLoadOptions
	{
	public:
		bool hasTransparentKey = false;
		Resource::RGBAInfo transparentKey = Resource::RGBAInfo(0, 0, 0, 0);
	};

	struct SpriteLoadResult
	{
	public:
		std::unordered_map<std::string, size_t> animations;
		std::string defaultClip;
		Rendering::ScaleMode scaleMode = Rendering::ScaleMode::Fixed;
	};

	class ISpriteLoader
	{
	public:
		virtual ~ISpriteLoader() = default;
		virtual SpriteLoadResult load(const std::filesystem::path& path, const SpriteLoadOptions& options = SpriteLoadOptions()) = 0;
		virtual std::vector<std::string> getSupportedExtensions() const = 0;
	};

	class Sprite;

	class SpriteLoaderFactory
	{
	public:
		static SpriteLoaderFactory& getInstance();

		void initializeDefault();
		void registerLoader(std::unique_ptr<ISpriteLoader> loader);
		SpriteLoadResult load(const std::filesystem::path& path);
		static Sprite create(const std::filesystem::path& path);
		bool isExtensionRegistered(const std::string& extension) const;

	private:
		SpriteLoaderFactory();
		SpriteLoaderFactory(const SpriteLoaderFactory&) = delete;
		void operator=(const SpriteLoaderFactory&) = delete;

		void registerLoaderLocked(std::unique_ptr<ISpriteLoader> loader);

		std::vector<std::unique_ptr<ISpriteLoader>> mLoaders;
		std::unordered_map<std::string, ISpriteLoader*> mExtensionRoutes;
		mutable std::shared_mutex mRouteMutex;
		bool mInitialized;
	};
}