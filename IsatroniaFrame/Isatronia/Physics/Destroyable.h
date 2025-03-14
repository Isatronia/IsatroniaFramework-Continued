#pragma once


namespace Isatronia::Physics
{
	class Destroyable
	{
	public:
		Destroyable();
		__int64 getHitPoint() noexcept;
		void setHitPoint(__int64 _HP) noexcept;

		__int64 damage(__int64 _DMG);
		bool isDead() noexcept;

	private:
		__int64 mHitPoint;
	};
}