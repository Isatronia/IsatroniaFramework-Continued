#include <filesystem>

#include "DemoGame.h"

//------------------------------------------------------------------------------
// GameObjectSprite
//------------------------------------------------------------------------------
GameObjectSprite::GameObjectSprite()
{
	mActor = Isatronia::Physics::PhysicsActor2DManager::alloc();
	mSprite = std::move(Isatronia::Sprite::Sprite());
}

GameObjectSprite::~GameObjectSprite()
{
	if ( mActor )
	{
		Isatronia::Physics::PhysicsActor2DManager::release(mActor);
	}
}

GameObjectSprite::GameObjectSprite(GameObjectSprite& _GOS): GameObjectSprite(std::move(_GOS))
{
}

GameObjectSprite::GameObjectSprite(GameObjectSprite&& _O) noexcept
{
	mActor = std::move(_O.mActor);
	mSprite = std::move(_O.mSprite);
	_O.mActor = 0;
}

void GameObjectSprite::operator=(GameObjectSprite&& _O)
{
	if ( mActor ) Isatronia::Physics::PhysicsActor2DManager::release(mActor);
	mActor = std::move(_O.mActor);
	mSprite = std::move(_O.mSprite);
	_O.mActor = 0;
}

void GameObjectSprite::loadSprite(const std::filesystem::path path)
{
	mSprite.loadSpriteFromFile(path);
}

Isatronia::Rendering::RenderCommand2D GameObjectSprite::generateRenderingTarget(POINT CameraPos)
{
	auto res = Isatronia::Rendering::RenderCommand2D();
	res.image = mSprite.getRenderingTarget();
	res.destination = getActor()->getHitBoxRECT();
	res.scaleMode = mSprite.getRenderingMode();

	res.destination.top -= CameraPos.y;
	res.destination.bottom -= CameraPos.y;
	res.destination.left -= CameraPos.x;
	res.destination.right -= CameraPos.x;
	return res;
}

//------------------------------------------------------------------------------
// Stage
//------------------------------------------------------------------------------
Stage::Stage()
{
	
	for ( auto v : mGosList )
	{
		std::vector<GameObjectSprite>().swap(v);
		v.reserve(32);
	}
	mCameraPosition = { 0,0 };

	mRenderingContext = nullptr;

	// Detectors:
	mWorld = Isatronia::Physics::IFPhysicWorld2D();
	mWorld.initialize();
}
Stage::Stage(const std::filesystem::path _P)
{
	initialize();
	return;
}

Stage::Stage(Stage& _S) : Stage(std::move(_S)) {}

Stage::Stage(Stage&& _S)
{
	for ( int i = 0; i < static_cast<int>( Isatronia::Physics::PhysicsActorType::size ); ++i )
	{
		mGosList[i].swap(_S.mGosList[i]);
	}
}

void Stage::initialize()
{
	Isatronia::Physics::IFAABB2D WorldDesc = Isatronia::Physics::IFAABB2D(0.0f, 0.0f, 1920.0f, 1080.0f);
	mRenderingContext = nullptr;
	mCameraPosition = { 0,0 };
	mWorld.initialize();
	for ( auto v : mGosList )
	{
		std::vector<GameObjectSprite>().swap(v);
	}
	mWorld.setWorldSize(WorldDesc);
	return;
}

void Stage::finalize()
{
	std::array<std::vector<GameObjectSprite>, static_cast<int>( Isatronia::Physics::PhysicsActorType::size )>().swap(mGosList);
	mWorld.clear();
	mKDE = nullptr;
	mRenderingContext = nullptr;
}

void Stage::initializeDetectors()
{
	mWorld.initializeDetectors();
}

void Stage::setRenderingContext(Isatronia::Rendering::IRenderingContext* ctx)
{
	mRenderingContext = ctx;
}

void Stage::onPhysics()
{
	mWorld.PhysicsTick();
}

void Stage::onRendering()
{
	//------------------------------------------------------------------------------
	// Helping Function
	//------------------------------------------------------------------------------
	auto RendeLayer = [&] (Isatronia::Physics::PhysicsActorType _Layer)
	{
		for ( auto& _Gos : mGosList[static_cast<int>( _Layer )] )
		{
			if (mRenderingContext) mRenderingContext->submit(_Gos.generateRenderingTarget(mCameraPosition));
		}
	};
	//------------------------------------------------------------------------------
	// Submit Render Target
	//------------------------------------------------------------------------------
	RendeLayer(Isatronia::Physics::PhysicsActorType::Static);
	RendeLayer(Isatronia::Physics::PhysicsActorType::Dynamic);
	RendeLayer(Isatronia::Physics::PhysicsActorType::Kinematic);
}

size_t Stage::registerGameObjectSprite(GameObjectSprite& _GOS)
{
	int typeInd = _GOS.getActor()->getTypeIndex();
	mWorld.registActor(_GOS.getActor());
	mGosList[typeInd].emplace_back(std::move(_GOS));
	return mGosList[typeInd].size();
}

std::vector<size_t> Stage::registerGameObjectSprite(std::vector<GameObjectSprite>& _v)
{
	std::vector<size_t> res;
	res.reserve(_v.size());
	for ( GameObjectSprite& _GOS : _v )
	{
		res.emplace_back(registerGameObjectSprite(_GOS));
	}
	return res;
}

Isatronia::Framework::ObserverPtr<GameObjectSprite> Stage::getGosByTypeAndIndex(size_t _I, Isatronia::Physics::PhysicsActorType _Ty) const
{
	if ( _I && mGosList[static_cast<int>( _Ty )].size() >= _I )
	{
		Isatronia::Framework::ObserverPtr<GameObjectSprite> p (const_cast<GameObjectSprite*>( mGosList[static_cast<int>( _Ty )].data() + (_I - 1) ));
		return p;
	}
	return Isatronia::Framework::ObserverPtr<GameObjectSprite>();
}


