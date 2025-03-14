#include <algorithm>
#include "QuadTree.h"

namespace Isatronia::Physics::Detectors
{
	QuadTreeNode::~QuadTreeNode()
	{
		AABBManager::release(mBounds.mId);
		for ( auto _P : mNextNodes )
		{
			delete _P;
		}
		for ( auto _A : mRegistedActors )
		{
			PhysicsActor2DManager::release(_A->getId());
		}
		return;
	}

	QuadTreeNode::QuadTreeNode(const QuadTreeDesc& _D)
	{
		mBounds = _D.Bounds;
		mCapacity = _D.Capacity;
		mDepth = _D.MaxDepth;
		mNextNodes = { nullptr, nullptr, nullptr, nullptr };
	}
	QuadTreeNode::QuadTreeNode(const QuadTreeDesc&& _D)
	{
		mBounds = _D.Bounds;
		mCapacity = _D.Capacity;
		mDepth = _D.MaxDepth;
		mNextNodes = { nullptr, nullptr, nullptr, nullptr };
	}

	void QuadTreeNode::insert(const Physics::PhysicsActor2D& _A, UINT16 Depth)
	{
		// 到达最大深度，或尚未装满，直接写入
		if ( Depth > mDepth || mRegistedActors.size() < mCapacity )
		{
			mRegistedActors.emplace_back(PhysicsActor2DManager::get(_A.getId()));
			return;
		}
		// 子节点尚未创建，创建子节点
		for ( auto _N : mNextNodes )
		{
			if ( !_N )
			{
				auto bounds = mBounds.splitIntoQuadrants();
				for ( int i = 0; i < 4; ++i )
				{
					mNextNodes[i] = new QuadTreeNode({ *bounds[i], mCapacity, mDepth });
				}
				break;
			}
		}
		// 检测是否有一个子节点完全包含这个元素
		for ( auto _Node : mNextNodes )
		{
			if ( _Node->isAABBInside(_A.getHitBox()) )
			{
				_Node->insert(_A, Depth + 1);
				return;
			}
		}
		// 否则注册这个元素到本节点
		mRegistedActors.emplace_back(_A.getId());
		return;
	}

	void QuadTreeNode::remove(Framework::ObserverPtr<PhysicsActor2D> _AP)
	{
		auto it = std::find(mRegistedActors.begin(), mRegistedActors.end(), _AP);
		if ( it != mRegistedActors.end() )
		{
			// 找到了，直接删除
			mRegistedActors.erase(it);
		}
		else
		{
			// 递归查找子区间
			for ( auto _N : mNextNodes )
			{
				if ( _N->isAABBInside(_AP->getHitBox()) )
				{
					_N->remove(_AP);
					return;
				}
			}
		}
		return;
	}

	bool QuadTreeNode::isAABBInside(const IFAABB2D& _A) const
	{
		if ( mBounds.isAABBInside(_A) )
		{
			return true;
		}
		return false;
	}

	std::vector<Framework::ObserverPtr<Physics::PhysicsActor2D>> QuadTreeNode::collisionDetect(Framework::ObserverPtr<Physics::PhysicsActor2D> _AP)
	{
		auto res = std::vector<Framework::ObserverPtr<Physics::PhysicsActor2D>>();
		if ( isAABBInside(_AP->getHitBox()) )
		{
			res.insert(res.end(), mRegistedActors.begin(), mRegistedActors.end());
		}
		for ( auto _N : mNextNodes )
		{
			if ( _N && _N->isAABBInside(_AP->getHitBox()) )
			{
				std::vector<Framework::ObserverPtr<Physics::PhysicsActor2D>> vec = _N->collisionDetect(_AP);
				res.insert(res.end(), res.begin(), res.end());
				return res;
			}
		}
		return res;
	}

	QuadTreeDetector::QuadTreeDetector()
	{
		mHeadnode = nullptr;
		mWorldSize = IFAABB2D();
		mMaxDepth = 4;
		mCapacity = 4;
	}

	void QuadTreeDetector::initialize(const QuadTreeDesc desc)
	{
		if ( mHeadnode ) return;
		mHeadnode = new QuadTreeNode(desc);
		mWorldSize = desc.Bounds;
		mMaxDepth = desc.MaxDepth;
		mCapacity = desc.Capacity;
	}
	QuadTreeDetector::~QuadTreeDetector()
	{
		delete mHeadnode;
	}

	QuadTreeDetector::QuadTreeDetector(QuadTreeDesc& desc) : QuadTreeDetector(std::move(desc)) {};

	QuadTreeDetector::QuadTreeDetector(QuadTreeDesc&& desc)
	{
		initialize(desc);
	}

	void QuadTreeDetector::clear()
	{
		delete mHeadnode;
	}

	void QuadTreeDetector::insert(const Physics::PhysicsActor2D& _A) const
	{
		if ( mHeadnode )
		{
			mHeadnode->insert(_A, 0);
		}
		return;
	}
	void QuadTreeDetector::remove(const Framework::ObserverPtr<PhysicsActor2D> _AP) const
	{
		if ( mHeadnode )
		{
			mHeadnode->remove(_AP);
			return;
		}
		else
		{
			return;
		}
	}
	std::vector<Framework::ObserverPtr<Physics::PhysicsActor2D>> QuadTreeDetector::collisionDetect(Framework::ObserverPtr<Physics::PhysicsActor2D> _AP)
	{
		if ( mHeadnode )
		{
			return mHeadnode->collisionDetect(_AP);
		}
		else
		{
			return std::vector<Framework::ObserverPtr<Physics::PhysicsActor2D>>();
		}
	}
}