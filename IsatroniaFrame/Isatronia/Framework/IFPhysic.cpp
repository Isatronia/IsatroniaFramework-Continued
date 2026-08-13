#include "IFPhysic.h"

namespace Isatronia::Framework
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

	
	Entity::Entity()
	{
		mIndex = 0;
		mHitbox = IFRect();
		return;
	}

	Entity::Entity(Entity& _E)
	{
		mIndex = _E.mIndex;
		mHitbox = _E.mHitbox;
		return;
	}

	Entity::Entity(Entity&& _E) noexcept
	{
		mIndex = _E.mIndex;
		mHitbox = _E.mHitbox;
		return;
	}

	Entity::~Entity()
	{
		EntityManager::release(mIndex);
		return;
	}

	const IFRect& Entity::getHitBox()
	{
		return mHitbox;
	}

	void Entity::setHitBox(IFRect& hitbox) noexcept
	{
		mHitbox = hitbox;
		return;
	}
	void Entity::initialize()
	{
	}
}