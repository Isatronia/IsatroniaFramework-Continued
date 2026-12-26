#pragma once
#include <functional>
#include <filesystem>
#include <iostream>
#include <fstream>
#include "Utils.h"
#include "IFMemory.h"
#include "AABB.h"
#include "RigidBody.h"
#include "Macro.h"

namespace Isatronia::Physics
{
	class PhysicsActorInterface;
	class PhysicsActor2D;

	using CollisionRecallFunction2D = std::function<void(PhysicsActor2D*, PhysicsActor2D*)>;

	//------------------------------------------------------------------------------
	// PhysicsActorType
	//------------------------------------------------------------------------------
	enum class PhysicsActorType
	{
		Static,		// not moving, block
		Dynamic,	// moving, block
		Trigger,	// not moving, not block
		Kinematic,	// control by game logic directly
		size		// trick
	};

	//------------------------------------------------------------------------------
	// PhysicsActorInterface
	//------------------------------------------------------------------------------
	class PhysicsActorInterface
	{
	public:
		virtual ~PhysicsActorInterface() = 0;

		virtual const IFAABB2D getHitBox() const = 0;
		virtual void setHitBox(Physics::IFAABB2D& hitbox) noexcept = 0;

		virtual void initialize() = 0;
		virtual void finalize() = 0;

		virtual void onCollision(PhysicsActorInterface*) = 0;

		inline const size_t getId() const { return mId; };
		inline void setId(size_t id) { mId = id; return; };
		inline void setType(const PhysicsActorType& _T) { mActorType = _T; };
		inline const PhysicsActorType getType() const { return mActorType; };
		inline const __int32 getTypeIndex() { return static_cast<__int32>( mActorType ); }
	protected:
		size_t mId = 0;
		PhysicsActorType mActorType = PhysicsActorType::Static;
	};

	//------------------------------------------------------------------------------
	// PhysicsActor2D
	//------------------------------------------------------------------------------
	class PhysicsActor2D : public PhysicsActorInterface
	{
	public:
		PhysicsActor2D();
		PhysicsActor2D(PhysicsActor2D&);
		PhysicsActor2D(PhysicsActor2D&&) noexcept;
		virtual ~PhysicsActor2D();

		const Physics::IFAABB2D getHitBox() const;
		RECT getHitBoxRECT();

		inline bool isCollision(const Framework::ObserverPtr<PhysicsActor2D>& _PA2D) const { return getAABB()->isIntersect(_PA2D->getHitBox()); };
		bool isInside(const Framework::ObserverPtr<PhysicsActor2D>& _PA2D) const { return getAABB()->isAABBInside(_PA2D->getHitBox()) || _PA2D->getHitBox().isAABBInside(*getAABB()); };

		virtual void initialize();
		virtual void finalize();

		void onCollision(PhysicsActorInterface* _PAI);
		void tick();

		inline Framework::ObserverPtr<Physics::IFAABB2D> getAABB() const { return AABBManager::get(mAABB); };
		inline float getHitBoxSize() { return getAABB()->getAreaSize(); };
		inline RECT getHitBoxRECT() const { return getAABB()->getRenderingRECT(); };
		inline float getRigidMass() const { return mRigid._mass; };

		inline void setHitBox(Physics::IFAABB2D& hitbox) noexcept { getAABB()->setBounds(hitbox); return; };
		inline void setCollisionRecallFunction(CollisionRecallFunction2D _F) { mOnCollision = std::move(_F); };
		inline void setMass(float _M) { mRigid._mass = _M; return; };

		inline void applyForce(float x, float y, Framework::Duration dT) { applyForce(DirectX::XMFLOAT2(x, y), dT); return; };
		inline void applyForce(DirectX::XMFLOAT2 _F, Framework::Duration dT) { mRigid.applyForce(_F, dT); return; };
		inline void setVielocity(DirectX::XMFLOAT2 _V) { mRigid._vielocity = _V; return; };
		inline void addVielocity(DirectX::XMFLOAT2 _V) { mRigid._vielocity.x += _V.x;  mRigid._vielocity.y += _V.y; return; };
		inline DirectX::XMFLOAT2& getVielocity() { return mRigid._vielocity; };

		bool operator==(PhysicsActor2D&);

	protected:
		CollisionRecallFunction2D mOnCollision;
		size_t mAABB;
		//ObserverPtr<Physics::IFAABB2D> mAABB;
		RigidBody2D mRigid;
	};

	//------------------------------------------------------------------------------
	// Using and functions
	//------------------------------------------------------------------------------

	using PhysicsActor2DManager = Isatronia::Framework::IFResourceManager<PhysicsActor2D>;

	class PhysicsActor2DLoader : public Isatronia::Framework::ResourceLoader<PhysicsActor2D>
	{
	public:
		virtual std::pair<size_t, PhysicsActor2D&> load(std::filesystem::path path);
	};

	void DefaultCollisionBehavior(PhysicsActor2D*, PhysicsActor2D*);
}
