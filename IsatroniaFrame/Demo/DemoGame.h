#pragma once
#include "IsatroniaFramework.h"
#include "PhysicsActor.h"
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
	~GameObjectSprite();
	GameObjectSprite(GameObjectSprite&);
	GameObjectSprite(GameObjectSprite&&) noexcept;
	void operator=(GameObjectSprite&&);

	void loadSprite(const std::filesystem::path path);

	inline obs_ptr<Isatronia::Physics::PhysicsActor2D> getActor() { return Isatronia::Physics::PhysicsActor2DManager::get(mActor); };
	inline Isatronia::Sprite::Sprite& getSprite() { return mSprite; };
	Isatronia::Windows::RenderingTarget generateRenderingTarget(POINT CameraPos = { 0,0 });
public:
	size_t mActor;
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

	void initialize();
	void finalize();
	void initializeDetectors();
	void registerRenderingTargetSubmitFunction(RenderingTargetSubmitter);

	void onPhysics();
	void onRendering();
	

	size_t registerGameObjectSprite(GameObjectSprite&);
	std::vector<size_t> registerGameObjectSprite(std::vector<GameObjectSprite>&);
	Isatronia::Framework::ObserverPtr<GameObjectSprite> getGosByTypeAndIndex(size_t _I, Isatronia::Physics::PhysicsActorType _Ty) const;

	inline void startPhysics() { mWorld.signTimer(); };
	inline void setWorldSize(RECT _R) { mWorld.setWorldSize(_R); };
	inline void setWorldSize(Isatronia::Physics::IFAABB2D _A) { mWorld.setWorldSize(_A); };
	inline void registKeyDownEvent(Isatronia::Windows::KeyDownEventRecall _KE) { mKDE = std::move(_KE); };
	inline void registKeyUpEvent(Isatronia::Windows::KeyDownEventRecall _KE) { mKUE = std::move(_KE); };
	inline void onKeyDown(WPARAM wParam) { if ( mKDE ) mKDE(wParam); };
	inline void onKeyUp(WPARAM wParam) { if ( mKUE ) mKUE(wParam); };
	inline void setGravity(DirectX::XMFLOAT2 _G) { mWorld.setGravity(_G); };

protected:
	Stage();
	Stage(const std::filesystem::path);
	Stage(Stage& _S);
	Stage(Stage&& _S);
private:
	std::array<std::vector<GameObjectSprite>, static_cast<int>( Isatronia::Physics::PhysicsActorType::size )> mGosList;
	POINT mCameraPosition;
	Isatronia::Windows::KeyDownEventRecall mKDE;
	Isatronia::Windows::KeyDownEventRecall mKUE;
	RenderingTargetSubmitter mRenderingTargetSubmitter;

	// Detectors:
	Isatronia::Physics::IFPhysicWorld2D mWorld;
};