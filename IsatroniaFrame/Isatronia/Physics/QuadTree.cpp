#include "QuadTree.h"

namespace Isatronia::Physics::Detectors
{
	QuadTreeNode::~QuadTreeNode()
	{
		AABBManager::release(mBounds.mId);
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
			mRegistedActors.emplace_back(_A.getId());
			return;
		}
		// 子节点尚未创建，创建子节点
		for ( auto& _N : mNextNodes )
		{
			if ( !_N )
			{
				createSubNodes();
				break;
			}
		}
		// 检测是否有一个子节点完全包含这个元素
		for ( auto& _Node : mNextNodes )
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
		auto it = std::find(mRegistedActors.begin(), mRegistedActors.end(), _AP->getId());
		if ( mRegistedActors.end() != it )
		{
			// 找到了，直接删除
			mRegistedActors.erase(it);
		}
		else
		{
			// 递归查找子区间
			for ( auto& _N : mNextNodes )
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

	void QuadTreeNode::createSubNodes()
	{
		auto bounds = mBounds.splitIntoQuadrants();
		for ( __int32 i = 0; i < 4; ++i )
		{
			mNextNodes[i] = std::make_unique<QuadTreeNode>(QuadTreeDesc(*bounds[i], mCapacity, mDepth));
		}
	}

	void QuadTreeNode::clear()
	{
		for ( auto& _P : mNextNodes )
		{
			createSubNodes();
		}
		std::vector<size_t>().swap(mRegistedActors);
	}

	std::vector<size_t> QuadTreeNode::collisionDetect(const IFAABB2D& _AB)
	{
		std::vector<size_t> res = std::vector<size_t>();
		if ( isAABBInside(_AB) )
		{
			res.insert(res.end(), mRegistedActors.begin(), mRegistedActors.end());
		}
		for ( auto& _N : mNextNodes )
		{
			if ( _N && _N->isAABBInside(_AB) )
			{
				std::vector<size_t> vec = _N->collisionDetect(_AB);
				res.insert(res.end(), res.begin(), res.end());
				return res;
			}
		}
		return res;
	}

	QuadTreeDetector::QuadTreeDetector()
	{
		mHeadnode = nullptr;
		mMaxDepth = 4;
		mCapacity = 4;
	}

	void QuadTreeDetector::initialize()
	{
		if ( mHeadnode ) return;
		QuadTreeDesc desc = QuadTreeDesc(mBounds, max(static_cast<UINT16>( 4 ), mCapacity), max(static_cast<UINT16>( 4 ), mMaxDepth));
		mHeadnode = std::make_unique< QuadTreeNode>(desc);
	}

	QuadTreeDetector::~QuadTreeDetector()
	{
	}

	QuadTreeDetector::QuadTreeDetector(QuadTreeDesc& desc) : QuadTreeDetector(std::move(desc)) {};

	QuadTreeDetector::QuadTreeDetector(QuadTreeDesc&& desc)
	{
		mCapacity = desc.Capacity;
		mMaxDepth = desc.MaxDepth;
		initialize();
	}

	void QuadTreeDetector::clear()
	{
		mHeadnode->clear();
	}

	void Physics::Detectors::QuadTreeDetector::setBounds(IFAABB2D _A)
	{
		mBounds.setBounds(_A);
	}

	void QuadTreeDetector::insert(const Physics::PhysicsActor2D& _A)
	{
		if ( nullptr == mHeadnode.get() )
		{
			initialize();
		}
		mHeadnode->insert(_A, 0);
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

	std::vector<size_t> QuadTreeDetector::collisionDetect(Framework::ObserverPtr<Physics::PhysicsActor2D> _AP)
	{
		return collisionDetect(_AP->getHitBox());
	}
	
	std::vector<size_t> Physics::Detectors::QuadTreeDetector::collisionDetect(const IFAABB2D& _AB)
	{
		if ( mHeadnode )
		{
			return mHeadnode->collisionDetect(_AB);
		}
		else
		{
			return std::vector<size_t>();
		}
	}
}
