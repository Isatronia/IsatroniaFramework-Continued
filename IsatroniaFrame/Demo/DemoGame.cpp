#include <filesystem>
#include "PhysicsActor.h"
#include "DemoGame.h"

//------------------------------------------------------------------------------
// GameObjectSprite
//------------------------------------------------------------------------------
GameObjectSprite::GameObjectSprite()
{
	mActor = Isatronia::Physics::PhysicsActor2DManager::get(Isatronia::Physics::PhysicsActor2DManager::alloc());
	mSprite = std::move(Isatronia::Sprite::Sprite());
}

GameObjectSprite::GameObjectSprite(GameObjectSprite&& _O)
{
	*this = std::move(_O);
}

void GameObjectSprite::operator=(GameObjectSprite&& _O)
{
	mActor = std::move(_O.mActor);
	mSprite = std::move(_O.mSprite);
}

void GameObjectSprite::loadSprite(const std::filesystem::path path)
{
	mSprite.loadSpriteFromFile(path);
}

Isatronia::Windows::RenderingTarget GameObjectSprite::generateRenderingTarget()
{
	auto res = Isatronia::Windows::RenderingTarget();
	res.img = mSprite.getRenderingTarget();
	res.targetRect = mActor->getHitBoxRECT(mSprite.getRenderingTarget()->getImageRect());
	res.mode = mSprite.getRenderingMode();
	return res;
}

//------------------------------------------------------------------------------
// Stage
//------------------------------------------------------------------------------
Stage::Stage()
{
	mStageWorld = Isatronia::Physics::IFAABB2D();
	for ( auto v : mGosList )
	{
		std::vector<GameObjectSprite>().swap(v);
		v.reserve(32);
	}
	mCameraPosition = { 0,0 };

	mRenderingTargetSubmitter = nullptr;

	// Detectors:
	mWorld = Isatronia::Physics::IFPhysicWorld2D();
}
Stage::Stage(const std::filesystem::path _P)
{
	initialize(_P);
	return;
}

inline Stage::Stage(Stage& _S) : Stage(std::move(_S)) {}

inline Stage::Stage(Stage&& _S)
{
	mStageWorld = _S.mStageWorld;
	for ( int i = 0; i < static_cast<int>( Isatronia::Physics::PhysicsActorType::size ); ++i )
	{
		mGosList[i].swap(_S.mGosList[i]);
	}
}

inline void Stage::initialize(const std::filesystem::path _ConfigPath)
{
	Isatronia::Physics::IFAABB2D WorldDesc = Isatronia::Physics::IFAABB2D(0.0f, 0.0f, 1920.0f, 1080.0f);
	mStageWorld = WorldDesc;
	mRenderingTargetSubmitter = nullptr;
	mCameraPosition = { 0,0 };
	for ( auto v : mGosList )
	{
		std::vector<GameObjectSprite>().swap(v);
	}
	return;
}

void Stage::registerRenderingTargetSubmitFunction(RenderingTargetSubmitter _F)
{
	mRenderingTargetSubmitter = std::move(_F);
}

void Stage::onPhysics()
{
	mWorld.PhysicsTick();
}

void Stage::onRendering()
{
	auto RendeLayer = [&] (Isatronia::Physics::PhysicsActorType _Layer)
	{
		for ( auto& _Gos : mGosList[static_cast<int>( _Layer )] )
		{
			Isatronia::Windows::RenderingTarget(_Gos.mSprite.getRenderingTarget(), _Gos.mActor->getHitBoxRECT(), _Gos.mSprite.getRenderingMode());
		}
	};
	//------------------------------------------------------------------------------
	// Submit Render Target
	//------------------------------------------------------------------------------
	RendeLayer(Isatronia::Physics::PhysicsActorType::Static);
	RendeLayer(Isatronia::Physics::PhysicsActorType::Dynamic);
	RendeLayer(Isatronia::Physics::PhysicsActorType::Kinematic);
}

void Stage::registerGameObjectSprite(GameObjectSprite& _GOS)
{
	mGosList[_GOS.mActor->getTypeIndex()].emplace_back(std::move(_GOS));
	return;
}