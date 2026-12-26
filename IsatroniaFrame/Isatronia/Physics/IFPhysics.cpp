#include "IFPhysics.h"

namespace Isatronia::Physics
{
	void IFPhysicWorld2D::setBroadPhaseDetector(PhysicsActorType _Type, std::unique_ptr<Detectors::IBroadPhaseDetector2D> _Dector)
	{
		mBroadPhaseDetector[static_cast<__int32>( _Type )] = std::move(_Dector);
		return;
	}

	void IFPhysicWorld2D::registActor(Framework::ObserverPtr<PhysicsActor2D> _PA2D)
	{
		mRegistedPhysicsActors[_PA2D->getTypeIndex()].emplace_back(_PA2D->getId());
	}

	void IFPhysicWorld2D::setGravity(DirectX::XMFLOAT2 _F)
	{
		mGravity = std::move(_F);
	}

	void IFPhysicWorld2D::clear()
	{
		for ( auto& _d : mBroadPhaseDetector )
		{
			_d = nullptr;
		}
		for ( auto _V : mRegistedPhysicsActors )
		{
			for ( auto _PA : _V )
			{
				PA2DManager::release(_PA);
			}
		}
	}

	void IFPhysicWorld2D::operator=(IFPhysicWorld2D&& _W) noexcept
	{
		// TODO: insert return statement here
		clear();
		_W.mBroadPhaseDetector.swap(mBroadPhaseDetector);
		_W.mRegistedPhysicsActors.swap(mRegistedPhysicsActors);
	}

	IFPhysicWorld2D::IFPhysicWorld2D()
	{
		for ( auto _V : mRegistedPhysicsActors )
		{
			_V.reserve(32);
		}
		for ( auto& _D : mBroadPhaseDetector )
		{
			_D = std::make_unique<Detectors::QuadTreeDetector>();
		}
		mGravity = { 0.0f, 9.8f };
	}
	IFPhysicWorld2D::~IFPhysicWorld2D()
	{
	}

	void IFPhysicWorld2D::initializeDetectors()
	{
		for ( auto& _DET : mBroadPhaseDetector )
		{
			if ( !_DET )
			{
				_DET = std::make_unique<Detectors::QuadTreeDetector>(Detectors::QuadTreeDesc(mWorldSize, 4, 4));
			}
			else
			{
				_DET->setBounds(mWorldSize);
			}
			_DET->initialize();
		}

		for ( auto& _PA2D : mRegistedPhysicsActors[static_cast<__int32>( PhysicsActorType::Static )] )
		{
			mBroadPhaseDetector[static_cast<__int32>( PhysicsActorType::Static )]->insert(*getActorObsp(_PA2D));
		}
	}

	void IFPhysicWorld2D::initialize()
	{
		Isatronia::Physics::AABBManager::initialize();
		Isatronia::Physics::PhysicsActor2DManager::initialize();
	}

	//------------------------------------------------------------------------------
	// Core : PhysicsTick()
	//------------------------------------------------------------------------------
	void IFPhysicWorld2D::PhysicsTick()
	{
		PhysicsTick(Framework::Clock::now());
		return;
	}

	void IFPhysicWorld2D::PhysicsTick(Framework::TimePoint now)
	{
		const Framework::Duration dT = mTimer.deltaTime(now);
		mTimer.sign(now);
		//------------------------------------------------------------------------------
		// Collision Detection -- only for Dynamic Actors
		//------------------------------------------------------------------------------

		//------------------------------------------------------------------------------
		// Help functions
		//------------------------------------------------------------------------------
		auto detector = [&] (PhysicsActorType _Step, Framework::ObserverPtr<PhysicsActor2D>& _ACTOR)
		{
			for ( size_t _Id : mBroadPhaseDetector[static_cast<__int32>( _Step )]->collisionDetect(_ACTOR) )
			{
				Framework::ObserverPtr<PhysicsActor2D> t = PhysicsActor2DManager::get(_Id);
				Framework::ObserverPtr<PhysicsActor2D>& bigger = _ACTOR->getHitBoxSize() > t->getHitBoxSize() ? _ACTOR : t;
				Framework::ObserverPtr<PhysicsActor2D>& smaller = _ACTOR->getHitBoxSize() <= t->getHitBoxSize() ? _ACTOR : t;
				//------------------------------------------------------------------------------
				// Narrow Phase Detector not finished, just loop here.
				//------------------------------------------------------------------------------
				if ( bigger->isCollision(smaller) || bigger->isInside(smaller) )
				{
					_ACTOR->onCollision(t.get());
				}
			}
			return;
		};

		auto applyDumpling = [] (DirectX::XMFLOAT2 input) {
			// Get Absolute for each component
			DirectX::XMVECTOR value = DirectX::XMLoadFloat2(&input);
			DirectX::XMVECTOR absVal = DirectX::XMVectorAbs(value);
			DirectX::XMVECTOR logAbs = DirectX::XMVectorLogE(absVal);

			// Replace log(0) with 0
			DirectX::XMVECTOR zero = DirectX::XMVectorZero();
			DirectX::XMVECTOR zeroMask = DirectX::XMVectorEqual(value, zero);
			logAbs = DirectX::XMVectorSelect(logAbs, zero, zeroMask);

			// create a mask for negative
			DirectX::XMVECTOR negativeMask = DirectX::XMVectorLess(value, zero);
			DirectX::XMVECTOR negatedLog = DirectX::XMVectorMultiply(logAbs, DirectX::XMVectorReplicate(-1.0f));

			DirectX::XMStoreFloat2(&input, DirectX::XMVectorSelect(logAbs, negatedLog, negativeMask));
			return input;
		};

		auto limitToWorld = [&] (Framework::ObserverPtr<PhysicsActor2D>& _ACTOR, IFAABB2D& mWorldSize, IFAABB2D& ahb) {
			float xdif = mWorldSize.getMidPoint().x - ahb.getMidPoint().x;
			float ydif = mWorldSize.getMidPoint().y - ahb.getMidPoint().y;
			// set Hitbox X axis.
			if ( 0 >= xdif )
			{
				if ( ahb.mLeftBound < mWorldSize.mLeftBound ) { ahb.mRightBound = mWorldSize.mLeftBound + ( ahb.mRightBound - ahb.mLeftBound ); ahb.mLeftBound = mWorldSize.mLeftBound; }
			}
			else
			{
				if ( ahb.mRightBound > mWorldSize.mRightBound ) { ahb.mLeftBound = mWorldSize.mRightBound - ( ahb.mRightBound - ahb.mLeftBound ); ahb.mRightBound = mWorldSize.mRightBound; }
			}
			if ( 0 >= ydif )
			{
				if ( ahb.mLowerBound > mWorldSize.mLowerBound ) { ahb.mUpperBound = mWorldSize.mLowerBound - ( ahb.mLowerBound - ahb.mUpperBound ); ahb.mLowerBound = mWorldSize.mLowerBound; }
			}
			else
			{
				if ( ahb.mUpperBound < mWorldSize.mUpperBound ) { ahb.mLowerBound = mWorldSize.mUpperBound + ( ahb.mLowerBound - ahb.mUpperBound ); ahb.mUpperBound = mWorldSize.mUpperBound; }
			}
			_ACTOR->setHitBox(ahb);
		};
		//------------------------------------------------------------------------------
		// Core logic
		//------------------------------------------------------------------------------
		for ( size_t _Aid : mRegistedPhysicsActors[static_cast<__int32>( PhysicsActorType::Kinematic )] )
		{
			//------------------------------------------------------------------------------
			// Static Detect Phase
			//------------------------------------------------------------------------------
			Framework::ObserverPtr<PhysicsActor2D> _ACTOR = getActorObsp(_Aid);
			_ACTOR->applyForce({ mGravity.x * _ACTOR->getRigidMass(), mGravity.y * _ACTOR->getRigidMass() }, dT);
			_ACTOR->tick();
			detector(PhysicsActorType::Kinematic, _ACTOR);
			detector(PhysicsActorType::Trigger, _ACTOR);
			detector(PhysicsActorType::Static, _ACTOR);
			detector(PhysicsActorType::Dynamic, _ACTOR);
			IFAABB2D ahb = _ACTOR->getHitBox();
			if ( !mWorldSize.isAABBInside(ahb) )
			{
				limitToWorld(_ACTOR, mWorldSize, ahb);
			}
			mBroadPhaseDetector[static_cast<__int32>( PhysicsActorType::Kinematic )]->insert(*_ACTOR);
		}
		for ( size_t _Aid : mRegistedPhysicsActors[static_cast<__int32>( PhysicsActorType::Dynamic )] )
		{
			//------------------------------------------------------------------------------
			// Static Detect Phase
			//------------------------------------------------------------------------------
			Framework::ObserverPtr<PhysicsActor2D> _ACTOR = getActorObsp(_Aid);
			_ACTOR->applyForce({mGravity.x * _ACTOR->getRigidMass(), mGravity.y * _ACTOR->getRigidMass()}, dT);
			//_ACTOR->setVielocity(applySqrt(_ACTOR->getVielocity()));
			//_ACTOR->setVielocity(applyDumpling(_ACTOR->getVielocity()));
			_ACTOR->tick();
			detector(PhysicsActorType::Kinematic, _ACTOR);
			detector(PhysicsActorType::Trigger, _ACTOR);
			detector(PhysicsActorType::Static, _ACTOR);
			detector(PhysicsActorType::Dynamic, _ACTOR);
			IFAABB2D ahb = _ACTOR->getHitBox();
			if ( !mWorldSize.isAABBInside(ahb) )
			{
				limitToWorld(_ACTOR, mWorldSize, ahb);
			}
			mBroadPhaseDetector[static_cast<__int32>( PhysicsActorType::Dynamic )]->insert(*_ACTOR);
		}
		mBroadPhaseDetector[static_cast<__int32>( PhysicsActorType::Kinematic )]->clear();
		mBroadPhaseDetector[static_cast<__int32>( PhysicsActorType::Dynamic )]->clear();
		return;
	}
}
