#pragma once
#include <functional>
#include "Utils.h"
#include "IFMemory.h"
#include "AABB.h"
#include "RigidBody.h"

namespace Isatronia::Physics
{
	class PhysicsActorInterface;
	class PhysicsActor2D;

	using namespace Framework;

	using CollisionRecallFunction2D = std::function<void(PhysicsActor2D*, Framework::ObserverPtr<PhysicsActor2D>)>;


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

		virtual const IFAABB2D& getHitBox() const = 0;
		virtual void setHitBox(Physics::IFAABB2D& hitbox) noexcept = 0;

		virtual inline void setId(size_t id) { mId = id; return; };
		virtual inline const size_t getId() const { return mId; };
		virtual inline void setType(const PhysicsActorType& _T) { mActorType = _T; };
		virtual inline const PhysicsActorType getType() const { return mActorType; };
		virtual inline const int getTypeIndex() { return static_cast<int>( mActorType ); }

		virtual void initialize() = 0;
		virtual void finalize() = 0;

		virtual void onCollision(PhysicsActorInterface*) = 0;
	protected:
		size_t mId;
		PhysicsActorType mActorType;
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

		const Physics::IFAABB2D& getHitBox() const;
		RECT getHitBoxRECT();
		RECT getHitBoxRECT(const RECT& TextureRect) const;
		void setHitBox(Physics::IFAABB2D& hitbox) noexcept;

		bool isCollision(const Framework::ObserverPtr<PhysicsActor2D>) const;

		void setCollisionRecallFunction(CollisionRecallFunction2D);

		virtual void setId(size_t id);
		virtual void initialize();
		virtual void finalize();

		void onCollision(PhysicsActorInterface* _PAI);
		void tick();
		void setMass(float);
		void applyForce(float, float);
		void applyForce(DirectX::XMFLOAT2);

	protected:
		CollisionRecallFunction2D mOnCollision;
		ObserverPtr<Physics::IFAABB2D> mAABB;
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

	void DefaultCollisionBehavior(PhysicsActor2D*, Framework::ObserverPtr<PhysicsActor2D>);
}