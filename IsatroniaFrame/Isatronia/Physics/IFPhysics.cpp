#include "IFPhysics.h"

namespace Isatronia::Physics
{
	void IFPhysicWorld2D::setBroadPhaseDetector(PhysicsActorType _Type, std::unique_ptr<Detectors::BroadPhaseDetectorInterface2D> _Dector)
	{
		mBroadPhaseDetector[static_cast<int>( _Type )] = std::move(_Dector);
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
		for ( auto v : mRegistedPhysicsActors )
		{
			for ( auto _pa : v )
			{
				PA2DManager::release(_pa);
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
		for ( auto v : mRegistedPhysicsActors )
		{
			v.reserve(32);
		}
		for ( auto& d : mBroadPhaseDetector )
		{
			d = std::make_unique<Detectors::QuadTreeDetector>();
		}
		mGravity = { 0.0f, 9.8f };
	}
	IFPhysicWorld2D::~IFPhysicWorld2D()
	{
	}

	void IFPhysicWorld2D::initializeDetectors()
	{
		for ( auto& Det : mBroadPhaseDetector )
		{
			if ( !Det )
			{
				Det = std::make_unique<Detectors::QuadTreeDetector>(Detectors::QuadTreeDesc(mWorldSize, 4, 4));
			}
			else
			{
				Det->setBounds(mWorldSize);
			}
			Det->initialize();
		}

		for ( auto& _PA2D : mRegistedPhysicsActors[static_cast<int>( PhysicsActorType::Static )] )
		{
			mBroadPhaseDetector[static_cast<int>( PhysicsActorType::Static )]->insert(*getActorObsp(_PA2D));
		}
	}

	void IFPhysicWorld2D::initialize()
	{
		Isatronia::Physics::AABBManager::Initialize();
		Isatronia::Physics::PhysicsActor2DManager::Initialize();
	}

	//------------------------------------------------------------------------------
	// Core : PhysicsTick()
	//------------------------------------------------------------------------------
	void IFPhysicWorld2D::PhysicsTick()
	{
		auto dT = mTimer.DeltaTime();
		mTimer.Sign();
		//------------------------------------------------------------------------------
		// Collision Detection -- only for Dynamic Actors
		//------------------------------------------------------------------------------

		//------------------------------------------------------------------------------
		// Help functions
		//------------------------------------------------------------------------------
		auto detector = [&] (PhysicsActorType _Step, Framework::ObserverPtr<PhysicsActor2D>& _Actor)
		{
			for ( size_t _Id : mBroadPhaseDetector[static_cast<int>( _Step )]->collisionDetect(_Actor) )
			{
				obs_ptr<PhysicsActor2D> t = PhysicsActor2DManager::get(_Id);
				obs_ptr<PhysicsActor2D>& bigger = _Actor->getHitBoxSize() > t->getHitBoxSize() ? _Actor : t;
				obs_ptr<PhysicsActor2D>& smaller = _Actor->getHitBoxSize() <= t->getHitBoxSize() ? _Actor : t;
				//------------------------------------------------------------------------------
				// Narrow Phase Detector not finished, just loop here.
				//------------------------------------------------------------------------------
				if ( bigger->isCollision(smaller) || bigger->isInside(smaller) )
				{
					_Actor->onCollision(t.get());
				}
			}
			return;
		};

		auto applyDumpling = [] (DirectX::XMFLOAT2 input) {
			using namespace DirectX;
			// Get Absolute for each component
			XMVECTOR value = XMLoadFloat2(&input);
			XMVECTOR absVal = XMVectorAbs(value);
			XMVECTOR logAbs = XMVectorLogE(absVal);

			// Replace log(0) with 0
			XMVECTOR zero = XMVectorZero();
			XMVECTOR zeroMask = XMVectorEqual(value, zero);
			logAbs = XMVectorSelect(logAbs, zero, zeroMask);

			// create a mask for negative
			XMVECTOR negativeMask = XMVectorLess(value, zero);
			XMVECTOR negatedLog = XMVectorMultiply(logAbs, XMVectorReplicate(-1.0f));

			XMStoreFloat2(&input, XMVectorSelect(logAbs, negatedLog, negativeMask));
			return input;
		};

		auto limitToWorld = [&] (obs_ptr<PhysicsActor2D>& _Actor, IFAABB2D& mWorldSize, IFAABB2D& ahb) {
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
			_Actor->setHitBox(ahb);
		};
		//------------------------------------------------------------------------------
		// Core logic
		//------------------------------------------------------------------------------
		for ( size_t _Aid : mRegistedPhysicsActors[static_cast<int>( PhysicsActorType::Kinematic )] )
		{
			//------------------------------------------------------------------------------
			// Static Detect Phase
			//------------------------------------------------------------------------------
			obs_ptr<PhysicsActor2D> _Actor = getActorObsp(_Aid);
			_Actor->applyForce({ mGravity.x * _Actor->getRigidMass(), mGravity.y * _Actor->getRigidMass() }, dT);
			_Actor->tick();
			detector(PhysicsActorType::Kinematic, _Actor);
			detector(PhysicsActorType::Trigger, _Actor);
			detector(PhysicsActorType::Static, _Actor);
			detector(PhysicsActorType::Dynamic, _Actor);
			IFAABB2D ahb = _Actor->getHitBox();
			if ( !mWorldSize.isAABBInside(ahb) )
			{
				limitToWorld(_Actor, mWorldSize, ahb);
			}
			mBroadPhaseDetector[static_cast<int>( PhysicsActorType::Kinematic )]->insert(*_Actor);
		}
		for ( size_t _Aid : mRegistedPhysicsActors[static_cast<int>( PhysicsActorType::Dynamic )] )
		{
			//------------------------------------------------------------------------------
			// Static Detect Phase
			//------------------------------------------------------------------------------
			obs_ptr<PhysicsActor2D> _Actor = getActorObsp(_Aid);
			_Actor->applyForce({mGravity.x * _Actor->getRigidMass(), mGravity.y * _Actor->getRigidMass()}, dT);
			//_Actor->setVielocity(applySqrt(_Actor->getVielocity()));
			//_Actor->setVielocity(applyDumpling(_Actor->getVielocity()));
			_Actor->tick();
			detector(PhysicsActorType::Kinematic, _Actor);
			detector(PhysicsActorType::Trigger, _Actor);
			detector(PhysicsActorType::Static, _Actor);
			detector(PhysicsActorType::Dynamic, _Actor);
			IFAABB2D ahb = _Actor->getHitBox();
			if ( !mWorldSize.isAABBInside(ahb) )
			{
				limitToWorld(_Actor, mWorldSize, ahb);
			}
			mBroadPhaseDetector[static_cast<int>( PhysicsActorType::Dynamic )]->insert(*_Actor);
		}
		mBroadPhaseDetector[static_cast<int>( PhysicsActorType::Kinematic )]->clear();
		mBroadPhaseDetector[static_cast<int>( PhysicsActorType::Dynamic )]->clear();
		return;
	}
}