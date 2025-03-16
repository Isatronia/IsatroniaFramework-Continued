#pragma once
#include "IFMemory.h"
#include "IFPhysics.h"
#include "Detectors.h"
#include "AABB.h"
#include "PhysicsActor.h"
#include <algorithm>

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

		void createSubNodes();

		void clear();

		std::vector<size_t> collisionDetect(const IFAABB2D&);
	public:
		std::vector<size_t> mRegistedActors;
		Physics::IFAABB2D mBounds;
		std::array<std::unique_ptr<QuadTreeNode>, 4> mNextNodes;

		UINT16 mCapacity;
		UINT16 mDepth;
	};

	class QuadTreeDetector : public BroadPhaseDetectorInterface2D
	{
	public:
		virtual ~QuadTreeDetector();
		explicit QuadTreeDetector();
		explicit QuadTreeDetector(QuadTreeDesc& desc);
		explicit QuadTreeDetector(QuadTreeDesc&& desc);

		virtual void clear();
		virtual void setBounds(IFAABB2D) override;
		virtual void insert(const Physics::PhysicsActor2D&) override;
		virtual void remove(const Framework::ObserverPtr<PhysicsActor2D> AABBId)const override;
		virtual std::vector<size_t> collisionDetect(Framework::ObserverPtr<Physics::PhysicsActor2D>) override;
		virtual std::vector<size_t> collisionDetect(const IFAABB2D&) override;
		virtual void initialize() override;
		
		
		inline virtual void initTree() { if ( !mHeadnode ) { mHeadnode = std::make_unique<QuadTreeNode>(QuadTreeDesc(mBounds, mCapacity, mMaxDepth)); }};

	private:
		std::unique_ptr<QuadTreeNode> mHeadnode;
		DirectX::XMFLOAT2 mMidPoint;
		IFAABB2D mBounds;
		UINT16 mCapacity;
		UINT16 mMaxDepth;
	};
}
