#pragma once
#include "IFMemory.h"
#include "IFPhysics.h"
#include "Detectors.h"
#include "AABB.h"
#include "PhysicsActor.h"

namespace Isatronia::Physics::Detectors
{
	class QuadTreeDesc
	{
	public:
		IFAABB2D Bounds;
		UINT16 Capacity;
		UINT16 MaxDepth;
	};

	class QuadTreeNode
	{
	public:
		virtual ~QuadTreeNode();
		explicit QuadTreeNode(const QuadTreeDesc&);
		explicit QuadTreeNode(const QuadTreeDesc&&);

		void insert(const Physics::PhysicsActor2D& _A, UINT16 Depth);
		void remove(Framework::ObserverPtr<PhysicsActor2D>);
		bool isAABBInside(const IFAABB2D& _A) const;

		std::vector<Framework::ObserverPtr<Physics::PhysicsActor2D>> collisionDetect(Framework::ObserverPtr<Physics::PhysicsActor2D>);
	public:
		std::vector<Framework::ObserverPtr<PhysicsActor2D>> mRegistedActors;
		Physics::IFAABB2D mBounds;
		std::array<QuadTreeNode*, 4> mNextNodes;

		UINT16 mCapacity;
		UINT16 mDepth;
	};

	class QuadTreeDetector: public BroadPhaseDetectorInterface2D
	{
	public:
		explicit QuadTreeDetector();
		explicit QuadTreeDetector(QuadTreeDesc& desc);
		explicit QuadTreeDetector(QuadTreeDesc&& desc);
		virtual ~QuadTreeDetector();

		virtual void clear();
		virtual void insert(const Physics::PhysicsActor2D&) const override;
		virtual void remove(const Framework::ObserverPtr<PhysicsActor2D> AABBId)const override;
		virtual std::vector<Framework::ObserverPtr<Physics::PhysicsActor2D>> collisionDetect(Framework::ObserverPtr<Physics::PhysicsActor2D>) override;
		void initialize(const QuadTreeDesc desc);

	private:
		QuadTreeNode* mHeadnode;
		DirectX::XMFLOAT2 mMidPoint;
		Physics::IFAABB2D mWorldSize;

		UINT16 mCapacity;
		UINT16 mMaxDepth;
	};
}
