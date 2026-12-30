//--------------------------------------------------------------------------------------
// File: ScopedResourceManagers.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "Isatronia/Resource/LegacyImageLoader.h"
#include "Isatronia/Memory/Factory.h"
#include "MemoryAccess.h"

namespace Isatronia::TestSupport
{
	struct ScopedResourceManagers
	{
		Memory::IFMemory memory;
		Memory::IFRootFactory root{ memory };

		template<class T>
		size_t live()
		{
			using namespace Memory::Detail;
			const auto capacity = Access::read(memory).capacity;
			size_t count = 0;
			for (std::uint32_t i = 0; i < capacity; ++i)
			{
				const auto row = Access::read(memory, i);
				if (row.slot.phase == Phase::Alive && row.type == typeid(T))
					++count;
			}
			return count;
		}

		bool empty()
		{
			using namespace Memory::Detail;
			const auto capacity = Access::read(memory).capacity;
			for (std::uint32_t i = 0; i < capacity; ++i)
			{
				const auto row = Access::read(memory, i);
				if (row.slot.phase != Phase::Free || row.slot.owners || row.pending)
					return false;
			}
			return true;
		}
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
}
