#include "PhysicsActor.h"

namespace Isatronia::Physics
{
	PhysicsActorInterface::~PhysicsActorInterface()
	{
		return;
	}

	PhysicsActor2D::PhysicsActor2D()
	{
		mAABB = 0;
		mId = 0;
		mRigid = RigidBody2D();
		setCollisionRecallFunction(DefaultCollisionBehavior);
		return;
	}

	PhysicsActor2D::PhysicsActor2D(PhysicsActor2D& _E) : PhysicsActor2D(std::move(_E))
	{
	}

	PhysicsActor2D::PhysicsActor2D(PhysicsActor2D&& _E) noexcept
	{
		mId = _E.mId;
		_E.mId = 0;
		mAABB = _E.mAABB;
		_E.mAABB = 0;
		mRigid = _E.mRigid;
		mOnCollision = std::move(_E.mOnCollision);
		return;
	}

	PhysicsActor2D::~PhysicsActor2D()
	{
		finalize();
		return;
	}

	const Physics::IFAABB2D PhysicsActor2D::getHitBox() const
	{
		return getAABB()->getBounds();
	}

	RECT PhysicsActor2D::getHitBoxRECT()
	{
		return {
			static_cast<LONG>( getAABB()->mLeftBound ),
			static_cast<LONG>( getAABB()->mUpperBound ),
			static_cast<LONG>( getAABB()->mRightBound ),
			static_cast<LONG>( getAABB()->mLowerBound ),
		};
	}

	void PhysicsActor2D::initialize()
	{
		mAABB = Physics::AABBManager::alloc();
		mId = 0;
		mRigid = RigidBody2D();
		setCollisionRecallFunction(DefaultCollisionBehavior);
		return;
	}
	void PhysicsActor2D::finalize()
	{
		if ( mAABB )
		{
			Physics::AABBManager::release(mAABB);
			getAABB().expire();
		}
		mId = 0;
		mRigid = RigidBody2D();
		return;
	}

	void PhysicsActor2D::onCollision(PhysicsActorInterface* _PAI)
	{
		if ( mOnCollision )
		{
			Isatronia::Framework::ObserverPtr<PhysicsActor2D> param = PhysicsActor2DManager::get(_PAI->getId());
			mOnCollision(this, param.get());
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

		ObserverPtr<IFAABB2D> _AABB = getAABB();

		_AABB->mLeftBound += mRigid._vielocity.x;
		_AABB->mRightBound += mRigid._vielocity.x;
		_AABB->mUpperBound += mRigid._vielocity.y;
		_AABB->mLowerBound += mRigid._vielocity.y;
		_AABB->updateMidPoint();

		if ( mActorType == PhysicsActorType::Kinematic )
			mRigid._vielocity = { 0.0f, 0.0f };

		mRigid._acceleration = { 0.0f, 0.0f };
	}

	bool PhysicsActor2D::operator==(PhysicsActor2D& _PA)
	{
		if ( _PA.mId == mId )
			return true;
		return false;
	}

	void DefaultCollisionBehavior(PhysicsActor2D* self, PhysicsActor2D* _obj)
	{
		//------------------------------------------------------------------------------
		// Static and Trigger not take part in collision detection
		//------------------------------------------------------------------------------
		if ( self->getType() == PhysicsActorType::Static || self->getType() == PhysicsActorType::Trigger )
			return;
		IFAABB2D myHitbox = self->getHitBox();
		const IFAABB2D& targetHitbox = _obj->getHitBox();
		float diff = 0.0f;
		DirectX::XMFLOAT2 dir = { myHitbox.getMidPoint().x - targetHitbox.getMidPoint().x, myHitbox.getMidPoint().y - targetHitbox.getMidPoint().y };

		diff = myHitbox.mLowerBound - myHitbox.mUpperBound;
		myHitbox.mUpperBound = targetHitbox.mUpperBound - diff;
		myHitbox.mLowerBound = targetHitbox.mUpperBound;

		self->setHitBox(myHitbox);
		self->setVielocity({ 0,0 });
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