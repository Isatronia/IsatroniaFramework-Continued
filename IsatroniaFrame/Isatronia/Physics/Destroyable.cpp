#include "Destroyable.h"

namespace Isatronia::Physics
{
	Destroyable::Destroyable()
	{
		mHitPoint = 0;
	}

	__int64 Destroyable::getHitPoint() noexcept
	{
		return mHitPoint;
	}

	void Destroyable::setHitPoint(__int64 _HP) noexcept
	{
		mHitPoint = _HP;
		return;
	}

	__int64 Destroyable::damage(__int64 _DMG)
	{
		mHitPoint -= _DMG;
		return mHitPoint;
	}

	bool Destroyable::isDead() noexcept
	{
		return mHitPoint > 0;
	}
}