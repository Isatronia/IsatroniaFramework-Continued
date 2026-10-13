#include "SpriteLoader.h"

#include "AseSpriteLoader.h"
#include "IfspriteSpriteLoader.h"
#include "Sprite.h"
#include "../Framework/Utils.h"

#include <stdexcept>

namespace Isatronia::Sprite
{
	namespace
	{
		std::string normalizeExtension(const std::filesystem::path& path)
		{
			return Framework::ToLower(path.extension().string());
		}
	}

	SpriteLoaderFactory::SpriteLoaderFactory() :
		mLoaders(), mExtensionRoutes(), mRouteMutex(), mInitialized(false)
	{
		return;
	}

	SpriteLoaderFactory& SpriteLoaderFactory::getInstance()
	{
		static SpriteLoaderFactory instance;
		return instance;
	}

	void SpriteLoaderFactory::initializeDefault()
	{
		std::unique_lock<std::shared_mutex> lock(mRouteMutex);
		if ( mInitialized )
		{
			return;
		}

		registerLoaderLocked(std::make_unique<IfspriteSpriteLoader>());
		registerLoaderLocked(std::make_unique<AseSpriteLoader>());

		mInitialized = true;
		return;
	}

	void SpriteLoaderFactory::registerLoader(std::unique_ptr<ISpriteLoader> loader)
	{
		std::unique_lock<std::shared_mutex> lock(mRouteMutex);
		registerLoaderLocked(std::move(loader));
		return;
	}

	void SpriteLoaderFactory::registerLoaderLocked(std::unique_ptr<ISpriteLoader> loader)
	{
		if ( nullptr == loader )
		{
			throw std::runtime_error("SpriteLoaderFactory: cannot register a null loader.");
		}

		std::vector<std::string> extensions = loader->getSupportedExtensions();
		for ( size_t index = 0; index < extensions.size(); ++index )
		{
			std::string extension = Framework::ToLower(extensions[index]);
			if ( extension.empty() )
			{
				throw std::runtime_error("SpriteLoaderFactory: loader extension is empty.");
			}
			if ( mExtensionRoutes.contains(extension) )
			{
				throw std::runtime_error("SpriteLoaderFactory: extension already registered: " + extension);
			}
		}

		ISpriteLoader* registeredLoader = loader.get();
		for ( size_t index = 0; index < extensions.size(); ++index )
		{
			std::string extension = Framework::ToLower(extensions[index]);
			mExtensionRoutes[extension] = registeredLoader;
		}
		mLoaders.push_back(std::move(loader));
		return;
	}

	SpriteLoadResult SpriteLoaderFactory::load(const std::filesystem::path& path)
	{
		std::shared_lock<std::shared_mutex> lock(mRouteMutex);
		std::string extension = normalizeExtension(path);
		std::unordered_map<std::string, ISpriteLoader*>::const_iterator iterator = mExtensionRoutes.find(extension);
		if ( mExtensionRoutes.end() == iterator )
		{
			throw std::runtime_error("SpriteLoaderFactory: no loader registered for extension: " + extension);
		}
		return iterator->second->load(path, SpriteLoadOptions());
	}

	Sprite SpriteLoaderFactory::create(const std::filesystem::path& path)
	{
		SpriteLoadResult result = SpriteLoaderFactory::getInstance().load(path);
		Sprite sprite;
		sprite.apply(std::move(result));
		return sprite;
	}

	bool SpriteLoaderFactory::isExtensionRegistered(const std::string& extension) const
	{
		std::shared_lock<std::shared_mutex> lock(mRouteMutex);
		return mExtensionRoutes.contains(Framework::ToLower(extension));
	}
}