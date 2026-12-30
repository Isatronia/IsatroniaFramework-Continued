#pragma once

#include "Memory/ReleaseTrace.h"
#include "MemoryAccess.h"
#include "Isatronia/Resource/Image.h"
#include <gtest/gtest.h>
#include <array>
#include <iostream>
#include <functional>

namespace Isatronia::TestSupport
{
	class ImageLifetime final : public Memory::Detail::ReleaseTrace
	{
	public:
		ImageLifetime() : _mPrevious(std::exchange(Memory::Detail::g_releaseTrace, this)) {}

		~ImageLifetime() { Memory::Detail::g_releaseTrace = _mPrevious; }

		ImageLifetime(const ImageLifetime&) = delete;
		ImageLifetime& operator=(const ImageLifetime&) = delete;

		void destroyed(Memory::IFMemory& _M, Memory::ObjectID _ID, const std::type_info& _TYPE) noexcept override
		{
			if (typeid(Resource::Image) != _TYPE)
				return;
			if (_mSize < _mEvents.size())
				_mEvents[_mSize++] = { &_M, _ID };
			else
				ADD_FAILURE() << "Image event buffer exhausted";
			if (mOnRelease)
				mOnRelease();
		}

		void check(Memory::IFMemory& memory, Memory::ObjectID id, std::uint32_t owners, size_t destroyedCount) const
		{
			const auto row = Memory::Detail::Access::read(memory, Memory::Detail::Index(id));
			size_t count = 0;
			for (size_t i = 0; i < _mSize; ++i)
				if (_mEvents[i].manager == &memory && _mEvents[i].id == id)
					++count;
			std::cout << "instance=" << &memory << " id=" << id << " owners=" << row.slot.owners
				<< " destroyed=" << count << '\n';
			EXPECT_EQ(owners, row.slot.owners);
			EXPECT_EQ(destroyedCount, count);
			if (owners)
				EXPECT_EQ(id, Memory::Detail::Encode(row.index, row.slot.generation));
			else
				EXPECT_EQ(Memory::Detail::Phase::Free, row.slot.phase);
		}

	public:
		std::function<void()> mOnRelease;

	private:
		struct Event
		{
			const Memory::IFMemory* manager;
			Memory::ObjectID id;
		};

		Memory::Detail::ReleaseTrace* _mPrevious;
		std::array<Event, 64> _mEvents{};
		size_t _mSize = 0;
	};
}
