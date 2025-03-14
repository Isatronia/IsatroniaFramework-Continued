#include "PhysicsActor.h"
#include "Macro.h"
#include <filesystem>
#include <iostream>
#include <fstream>

namespace Isatronia::Physics
{
	PhysicsActor2D::PhysicsActor2D()
	{
		initialize();
		return;
	}

	PhysicsActor2D::PhysicsActor2D(PhysicsActor2D& _E)
	{
		mId = _E.mId;
		mAABB = _E.mAABB;
		mRigid = _E.mRigid;
		mOnCollision = _E.mOnCollision;
		return;
	}

	PhysicsActor2D::PhysicsActor2D(PhysicsActor2D&& _E) noexcept
	{
		mId = _E.mId;
		mAABB = _E.mAABB;
		mRigid = _E.mRigid;
		mOnCollision = std::move(_E.mOnCollision);
		return;
	}

	PhysicsActor2D::~PhysicsActor2D()
	{
		finalize();
		return;
	}

	const Physics::IFAABB2D& PhysicsActor2D::getHitBox() const
	{
		return *mAABB;
	}

	RECT PhysicsActor2D::getHitBoxRECT()
	{
		return {
			static_cast<LONG>( mAABB->mLeftBound ),
			static_cast<LONG>( mAABB->mUpperBound ),
			static_cast<LONG>( mAABB->mRightBound ),
			static_cast<LONG>( mAABB->mLowerBound ),
		};
	}

	RECT PhysicsActor2D::getHitBoxRECT(const RECT& TextureRect) const
	{
		return mAABB->getRenderingRECT(TextureRect);
	}

	inline void PhysicsActor2D::setHitBox(Physics::IFAABB2D& hitbox) noexcept
	{
		mAABB->setBounds(hitbox);
		return;
	}
	bool PhysicsActor2D::isCollision(const Framework::ObserverPtr<PhysicsActor2D> _PA2D) const
	{
		return mAABB->isIntersect(_PA2D->getHitBox());
	}
	inline void PhysicsActor2D::setCollisionRecallFunction(CollisionRecallFunction2D _F)
	{
		mOnCollision = std::move(_F);
	}
	inline void PhysicsActor2D::setId(size_t id)
	{
		mId = id;
	}
	void PhysicsActor2D::initialize()
	{
		size_t id = Physics::AABBManager::alloc();
		mAABB = Physics::AABBManager::get(id);
		mAABB->mId = id;
		mId = 0;
		mRigid = RigidBody2D();
		setCollisionRecallFunction(DefaultCollisionBehavior);
		return;
	}
	void PhysicsActor2D::finalize()
	{
		if ( mId ) PhysicsActor2DManager::release(mId);
		Physics::AABBManager::release(mAABB->mId);
		mAABB.expire();
		mId = 0;
		mRigid = RigidBody2D();
		return;
	}
	
	inline void PhysicsActor2D::onCollision(PhysicsActorInterface* _PAI)
	{
		if ( mOnCollision )
		{
			auto param = PhysicsActor2DManager::get(_PAI->getId());
			mOnCollision(this, param);
			return;
		}
		return;
	}

	//------------------------------------------------------------------------------
	// Update Physics State
	// Semi-implicit Euler
	//------------------------------------------------------------------------------
	void PhysicsActor2D::tick()
	{
		DirectX::XMVECTOR v = DirectX::XMLoadFloat2(&mRigid._vielocity);
		DirectX::XMVECTOR a = DirectX::XMLoadFloat2(&mRigid._acceleration);
		DirectX::XMStoreFloat2(&mRigid._vielocity, DirectX::XMVectorAdd(v, a));

		mAABB->mLeftBound += mRigid._vielocity.x;
		mAABB->mRightBound += mRigid._vielocity.x;
		mAABB->mUpperBound += mRigid._vielocity.y;
		mAABB->mLowerBound += mRigid._vielocity.y;

		mRigid._vielocity = { 0.0f, 0.0f };
		mRigid._acceleration = { 0.0f, 0.0f };
	}

	void PhysicsActor2D::setMass(float _M)
	{
		mRigid._mass = _M;
	}

	inline void PhysicsActor2D::applyForce(float x, float y)
	{
		applyForce(DirectX::XMFLOAT2(x, y));
	}

	inline void PhysicsActor2D::applyForce(DirectX::XMFLOAT2 _F)
	{
		mRigid.applyForce(_F);
	}

	void DefaultCollisionBehavior(PhysicsActor2D* self, Framework::ObserverPtr<PhysicsActor2D> _obj)
	{
		//------------------------------------------------------------------------------
		// Static and Trigger not take part in collision detection
		//------------------------------------------------------------------------------
		if ( self->getType() == PhysicsActorType::Static || self->getType() == PhysicsActorType::Trigger )
			return;
		IFAABB2D myHitbox = self->getHitBox();
		const IFAABB2D& targetHitbox = _obj->getHitBox();
		float diff = 0.0f;
		if ( myHitbox.mLeftBound < targetHitbox.mRightBound || myHitbox.mRightBound > targetHitbox.mLeftBound )
		{	
			// Horizontal collision first
			if ( myHitbox.mLeftBound < targetHitbox.mRightBound )
			{
				diff = targetHitbox.mRightBound - myHitbox.mLeftBound;
				myHitbox.mLeftBound += diff;
				myHitbox.mRightBound += diff;
			}
			if ( myHitbox.mRightBound > targetHitbox.mLeftBound )
			{
				diff = myHitbox.mRightBound - targetHitbox.mLeftBound;
				myHitbox.mLeftBound -= diff;
				myHitbox.mRightBound -= diff;
			}
		}
		else
		{	
			// Vertical collision then
			if ( myHitbox.mUpperBound > targetHitbox.mLowerBound )
			{
				diff = myHitbox.mUpperBound - targetHitbox.mLowerBound;
				myHitbox.mUpperBound -= diff;
				myHitbox.mLowerBound -= diff;
			}
			if ( myHitbox.mLowerBound < targetHitbox.mUpperBound )
			{
				diff = targetHitbox.mUpperBound - myHitbox.mLowerBound;
				myHitbox.mUpperBound += diff;
				myHitbox.mLowerBound += diff;
			}
		}
		self->setHitBox(myHitbox);
		return;
	}
	std::pair<size_t, PhysicsActor2D&> PhysicsActor2DLoader::load(std::filesystem::path path)
	{
		namespace fs = std::filesystem;
		if ( !fs::exists(path) )
		{
			throw std::runtime_error("Physic Actor 2D Defination not exists");
		}
		std::ifstream file = std::ifstream(path.string());
		//------------------------------------------------------------------------------
		// Load from file.
		//------------------------------------------------------------------------------
		size_t PAid = PhysicsActor2DManager::alloc();
		auto _PA = PhysicsActor2DManager::get(PAid);

		std::string line;
		try
		{
			while ( std::getline(file, line) )
			{
				auto [key, val] = Isatronia::Framework::splitKeyValue(line);
				key = Framework::strip(key);

			}
		}
		catch ( ... )
		{
			PhysicsActor2DManager::release(PAid);
			__POSTERR("2D Physic actor create failed");
		}

		return std::pair<size_t, PhysicsActor2D&>(PAid, *_PA);
	}
}