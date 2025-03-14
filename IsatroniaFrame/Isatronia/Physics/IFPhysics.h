#pragma once
#include <DirectXMath.h>

#include "Utils.h"
#include "IFMemory.h"
#include "PhysicsActor.h"
#include "Detectors.h"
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

		void initializeStaticDetector();

		void PhysicsTick();

		void setBroadPhaseDetector(std::unique_ptr<Detectors::BroadPhaseDetectorInterface2D>, PhysicsActorType);
		void registActor(Framework::ObserverPtr<PhysicsActor2D>);

		void setGravity(DirectX::XMFLOAT2);

		void clear();
		void operator=(IFPhysicWorld2D&&) noexcept;
	private:

	private:
		DirectX::XMFLOAT2 mGravity;
		std::array<std::unique_ptr<Detectors::BroadPhaseDetectorInterface2D>, static_cast<int>( PhysicsActorType::size )> mBroadPhaseDetector;
		std::array<std::vector<Framework::ObserverPtr<PhysicsActor2D>>, static_cast<int>( PhysicsActorType::size )> mRegistedPhysicsActors;
	};
}