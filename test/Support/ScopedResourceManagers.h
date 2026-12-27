//--------------------------------------------------------------------------------------
// File: ScopedResourceManagers.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>

#include "Isatronia/Framework/IFMemory.h"
#include "Isatronia/Resource/Animation.h"
#include "Isatronia/Resource/Image.h"

namespace Isatronia::TestSupport
{
	inline void ResetResourceManagers()
	{
		Isatronia::Resource::ImageManager::initialize();
		Isatronia::Resource::AnimationManager::initialize();
		Isatronia::Resource::AnimationManager::finalize();
		Isatronia::Resource::ImageManager::finalize();
		Isatronia::Resource::ImageManager::setLoader(nullptr);
		Isatronia::Resource::AnimationManager::setLoader(
			std::make_unique<Isatronia::Resource::AnimationLoader>());
		return;
	}

	class ScopedResourceManagers
	{
	public:
		explicit ScopedResourceManagers(bool resetLoaders = true)
			: _mResetLoaders(resetLoaders)
		{
			Isatronia::Resource::ImageManager::initialize();
			Isatronia::Resource::AnimationManager::initialize();
			if (_mResetLoaders)
			{
				Isatronia::Resource::ImageManager::setLoader(nullptr);
				Isatronia::Resource::AnimationManager::setLoader(
					std::make_unique<Isatronia::Resource::AnimationLoader>());
			}
			return;
		}

		ScopedResourceManagers(const ScopedResourceManagers&) = delete;
		ScopedResourceManagers& operator=(const ScopedResourceManagers&) = delete;

		~ScopedResourceManagers()
		{
			Isatronia::Resource::AnimationManager::finalize();
			Isatronia::Resource::ImageManager::finalize();
			if (_mResetLoaders)
			{
				Isatronia::Resource::ImageManager::setLoader(nullptr);
				Isatronia::Resource::AnimationManager::setLoader(
					std::make_unique<Isatronia::Resource::AnimationLoader>());
			}
			return;
		}

	private:
		bool _mResetLoaders;
	};

	class ScopedImageManager
	{
	public:
		ScopedImageManager()
		{
			Isatronia::Resource::ImageManager::initialize();
			return;
		}

		ScopedImageManager(const ScopedImageManager&) = delete;
		ScopedImageManager& operator=(const ScopedImageManager&) = delete;

		~ScopedImageManager()
		{
			Isatronia::Resource::ImageManager::finalize();
			return;
		}
	};

	inline bool HasLeakedResourceSlots(size_t maxCheckId)
	{
		for (size_t id = 1; id <= maxCheckId; ++id)
		{
			Isatronia::Framework::ObserverPtr<Isatronia::Resource::Image> imagePtr =
				Isatronia::Resource::ImageManager::get(id);
			if (nullptr != imagePtr.get())
			{
				return true;
			}
			Isatronia::Framework::ObserverPtr<Isatronia::Resource::Animation> animPtr =
				Isatronia::Resource::AnimationManager::get(id);
			if (nullptr != animPtr.get())
			{
				return true;
			}
		}
		return false;
	}
} // namespace Isatronia::TestSupport
