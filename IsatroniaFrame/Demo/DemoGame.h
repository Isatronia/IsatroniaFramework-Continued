#pragma once
#include "IsatroniaFramework.h"
#include <functional>

using RenderingTargetSubmitter = std::function<void(Isatronia::Windows::RenderingTarget)>;
using Isatronia::Framework::obs_ptr;

enum class GameState
{
	menu,
	run,
	win,
	die,
	end,
	stginit
};

class GameObjectSprite
{
public:
	GameObjectSprite();
	GameObjectSprite(GameObjectSprite&&);
	void operator=(GameObjectSprite&&);

	void loadSprite(const std::filesystem::path path);

	Isatronia::Windows::RenderingTarget generateRenderingTarget();
public:
	obs_ptr<Isatronia::Physics::PhysicsActor2D> mActor;
	Isatronia::Sprite::Sprite mSprite;
};

class Stage
{
public:
	static Stage& getInstance()
	{
		static Stage inst;
		return inst;
	}


	void initialize(const std::filesystem::path _ConfigPath = std::filesystem::path(""));
	void registerRenderingTargetSubmitFunction(RenderingTargetSubmitter);

	void onPhysics();
	void onRendering();

	void registerGameObjectSprite(GameObjectSprite&);
protected:
	Stage();
	Stage(const std::filesystem::path);
	Stage(Stage& _S);
	Stage(Stage&& _S);
private:
	Isatronia::Physics::IFAABB2D mStageWorld;
	std::array<std::vector<GameObjectSprite>, static_cast<int>( Isatronia::Physics::PhysicsActorType::size )> mGosList;
	POINT mCameraPosition;

	RenderingTargetSubmitter mRenderingTargetSubmitter;

	// Detectors:
	Isatronia::Physics::IFPhysicWorld2D mWorld;
};