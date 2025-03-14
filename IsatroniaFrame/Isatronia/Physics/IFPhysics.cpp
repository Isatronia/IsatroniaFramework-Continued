#include "IFPhysics.h"

namespace Isatronia::Physics
{
	void IFPhysicWorld2D::setBroadPhaseDetector(std::unique_ptr<Detectors::BroadPhaseDetectorInterface2D> _Dector, PhysicsActorType _Type)
	{
		mBroadPhaseDetector[static_cast<int>( _Type )] = std::move(_Dector);
		return;
	}

	void IFPhysicWorld2D::registActor(Framework::ObserverPtr<PhysicsActor2D> _PA2D)
	{
		mRegistedPhysicsActors[_PA2D->getTypeIndex()].emplace_back(_PA2D);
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
				_pa->finalize();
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
		PA2DManager::Initialize();
		for ( auto v : mRegistedPhysicsActors )
		{
			v.reserve(32);
		}
		for ( auto& d : mBroadPhaseDetector )
		{
			d = nullptr;
		}
		mGravity = { 0.0, 9.8 };
	}
	IFPhysicWorld2D::~IFPhysicWorld2D()
	{
	}

	void IFPhysicWorld2D::initializeStaticDetector()
	{
		for ( auto Obj : mRegistedPhysicsActors[static_cast<int>( PhysicsActorType::Static )] )
		{
			mBroadPhaseDetector[static_cast<int>( PhysicsActorType::Static )]->insert(*Obj);
		}
	}


	//------------------------------------------------------------------------------
	// Core : PhysicsTick()
	//------------------------------------------------------------------------------
	void IFPhysicWorld2D::PhysicsTick()
	{
	//------------------------------------------------------------------------------
	// Collision Detection -- only for Dynamic Actors
	//------------------------------------------------------------------------------

	//------------------------------------------------------------------------------
	// Help function
	//------------------------------------------------------------------------------
		auto detector = [&] (PhysicsActorType _Step, Framework::ObserverPtr<PhysicsActor2D> _Actor)
		{
			for ( auto t : mBroadPhaseDetector[static_cast<int>( _Step )]->collisionDetect(_Actor) )
			{
				//------------------------------------------------------------------------------
				// Narrow Phase Detector not finished, just loop here.
				//------------------------------------------------------------------------------
				if ( _Actor->isCollision(t) )
				{
					_Actor->onCollision(t.get());
				}
			}
		};
		for ( auto _Actor : mRegistedPhysicsActors[static_cast<int>( PhysicsActorType::Dynamic )] )
		{
			//------------------------------------------------------------------------------
			// Static Detect Phase
			//------------------------------------------------------------------------------
			_Actor->applyForce(mGravity);
			_Actor->tick();
			detector(PhysicsActorType::Kinematic, _Actor);
			detector(PhysicsActorType::Trigger, _Actor);
			detector(PhysicsActorType::Static, _Actor);
			detector(PhysicsActorType::Dynamic, _Actor);
			mBroadPhaseDetector[static_cast<int>( PhysicsActorType::Dynamic )]->insert(*_Actor);
		}
		mBroadPhaseDetector[static_cast<int>( PhysicsActorType::Dynamic )]->clear();
	}
}