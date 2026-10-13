#pragma once
#include <vector>
#include "PhysicsActor.h"


namespace Isatronia::Physics::Detectors
{
	class IBroadPhaseDetector2D
	{
	public:
		virtual ~IBroadPhaseDetector2D() = 0;
		
		virtual void clear() = 0;
		virtual void setBounds(IFAABB2D) = 0;
		virtual void initialize() = 0;
		virtual void insert(const Physics::PhysicsActor2D&) = 0;
		virtual void remove(const Framework::ObserverPtr<PhysicsActor2D>)const = 0;
		virtual std::vector<size_t> collisionDetect(Framework::ObserverPtr<PhysicsActor2D>) = 0;
		virtual std::vector<size_t> collisionDetect(const IFAABB2D&) = 0;
	};

	class INarrowPhaseDetector2D
	{
	public:
		virtual ~INarrowPhaseDetector2D() = 0;

		virtual void collisionDetect(const Framework::ObserverPtr<PhysicsActor2D>, std::vector<Framework::ObserverPtr<PhysicsActor2D>>) = 0;
	};
}
