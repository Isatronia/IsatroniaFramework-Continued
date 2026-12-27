#pragma once
#include <DirectXMath.h>
#include "Utils.h"
#include "IFMemory.h"
#include "PhysicsActor.h"
#include "Detectors.h"
#include "QuadTree.h"
#include "Timer.h"
#include "AABB.h"

namespace Isatronia::Physics
{
	//using PhysicsActorManager = Isatronia::Framework::IFResourceManager<Isatronia::Physics::PhysicsActor>;
	using PA2DManager = PhysicsActor2DManager;

	//------------------------------------------------------------------------------
	// IFPhysicWorld2D
	//------------------------------------------------------------------------------
	class IFPhysicWorld2D
	{
	public:
		IFPhysicWorld2D();
		~IFPhysicWorld2D();

		void initializeDetectors();
		void initialize();

		void PhysicsTick();
		void PhysicsTick(Framework::TimePoint now);

		void setBroadPhaseDetector(PhysicsActorType, std::unique_ptr<Detectors::IBroadPhaseDetector2D>);
		void registActor(Framework::ObserverPtr<PhysicsActor2D>);

		void setGravity(DirectX::XMFLOAT2);

		void clear();
		void operator=(IFPhysicWorld2D&&) noexcept;

		inline void setWorldSize(const IFAABB2D _A) { mWorldSize.setBounds(_A); };
		inline void setWorldSize(const RECT _R) { mWorldSize.setBounds(_R); }
		inline const IFAABB2D& getWorldSize() { return mWorldSize; };
		inline void signTimer() { mTimer.sign(); return; };
		inline void signTimer(Framework::TimePoint now) { mTimer.sign(now); return; };
		inline void resetTimer() { mTimer.reset(); return; };
		inline void resetTimer(Framework::TimePoint now) { mTimer.reset(now); return; };
	private:
		inline Framework::ObserverPtr<PhysicsActor2D> getActorObsp(size_t id) { return PA2DManager::get(id); };

	private:
		Isatronia::Framework::Timer mTimer;
		IFAABB2D mWorldSize;
		DirectX::XMFLOAT2 mGravity;
		std::array<std::unique_ptr<Detectors::IBroadPhaseDetector2D>, static_cast<__int32>( PhysicsActorType::size )> mBroadPhaseDetector;
		std::array<std::vector<size_t>, static_cast<__int32>( PhysicsActorType::size )> mRegistedPhysicsActors;
	};
}