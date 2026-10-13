#include "DemoGame.h"
#include <Windows.h>

static size_t actorId = 0;
static size_t charaId = 0;
void DemoGameUnitTest()
{
	Stage::getInstance().initialize();
	using PAType = Isatronia::Physics::PhysicsActorType;
	std::vector<GameObjectSprite> GosList;

	PAType _Ty = PAType::Kinematic;

	GameObjectSprite Chara;
	Chara.mSprite.loadSpriteFromFile(L"F:\\Programs\\Visual Studio 2022\\IsatroniaFrame - Code\\rcs\\sprites\\charaSprite.ifsprite");
	auto img = Chara.mSprite.getRenderingTarget();
	RECT r = img->getImageRect();
	auto hb = Isatronia::Physics::IFAABB2D(r);
	Chara.getActor()->setMass(150);
	Chara.getActor()->setHitBox(hb);
	Chara.getActor()->setType(_Ty);

	GameObjectSprite Ground;
	Ground.mSprite.loadSpriteFromFile(L"F:\\Programs\\Visual Studio 2022\\IsatroniaFrame\\rcs\\sprites\\wall.ifSprite");
	hb = Isatronia::Physics::IFAABB2D(RECT(0, 1000, 1920, 1080));
	Ground.getActor()->setType(PAType::Static);
	Ground.getActor()->setHitBox(hb);

	for ( int i = 0; i < 10; ++i )
	{
		GameObjectSprite Stone;
		Stone.mSprite.loadSpriteFromFile(L"F:\\Programs\\Visual Studio 2022\\IsatroniaFrame\\rcs\\sprites\\wall.ifSprite");
		hb = Isatronia::Physics::IFAABB2D(RECT(200 + 70 * i, 400, ( 200 + 70 * i ) + 64, 464));
		Stone.getActor()->setType(PAType::Dynamic);
		Stone.getActor()->setHitBox(hb);
		Stone.getActor()->setMass(400);
		GosList.emplace_back(Stone);
	}

	for ( int i = 0; i < 10; ++i )
	{
		GameObjectSprite Stone;
		Stone.mSprite.loadSpriteFromFile(L"F:\\Programs\\Visual Studio 2022\\IsatroniaFrame\\rcs\\sprites\\wall.ifSprite");
		hb = Isatronia::Physics::IFAABB2D(RECT(256 + 64 * i, 200, 320 + 64 * i, 264));
		Stone.getActor()->setType(PAType::Dynamic);
		Stone.getActor()->setHitBox(hb);
		Stone.getActor()->setMass(400);
		GosList.emplace_back(Stone);
	}
	actorId = Chara.mActor;

	Stage::getInstance().registKeyDownEvent([_Ty] (WPARAM wParam, LPARAM lParam)
	{
		obs_ptr <Isatronia::Physics::PhysicsActor2D> _cop = Isatronia::Physics::PA2DManager::get(actorId);
		obs_ptr <GameObjectSprite> _Ch = Stage::getInstance().getGosByTypeAndIndex(charaId, _Ty);
		DirectX::XMFLOAT2 _v = _cop->getVielocity();
		bool isFirstPress = ( lParam & 0x40000000 ) == 0;
		switch ( wParam )
		{
		case 'D':
			if ( isFirstPress )
			{
				_cop->setVielocity({ max(20.0f, _v.x), _v.y });
				_Ch->mSprite.setCurrentAnimClip("rRun");
			}
			break;
		case 'A':
			if ( isFirstPress )
			{
				_cop->setVielocity({ min(-20.0f, _v.x) , _v.y });
				_Ch->mSprite.setCurrentAnimClip("lRun");
			}
			break;
		case 'W':
			if ( isFirstPress )
			{
				_cop->setVielocity({ _v.x, _v.y - 30.0f });
			}
			break;
		default:
			break;
		}
	});
	Stage::getInstance().registKeyUpEvent([_Ty] (WPARAM wParam, LPARAM lParam)
	{
		obs_ptr <Isatronia::Physics::PhysicsActor2D> _cop = Isatronia::Physics::PA2DManager::get(actorId);
		obs_ptr <GameObjectSprite> _Ch = Stage::getInstance().getGosByTypeAndIndex(charaId, _Ty);
		DirectX::XMFLOAT2 _v = _cop->getVielocity();
		switch ( wParam )
		{
		case 'D':
			_cop->setVielocity({ 0, _v.y });
			_Ch->mSprite.setCurrentAnimClip("idle");
			break;
		case 'A':
			_cop->setVielocity({ 0, _v.y });
			_Ch->mSprite.setCurrentAnimClip("idle");
			break;
		default:
			break;
		}
	});

	//GosList.emplace_back(Chara);
	GosList.emplace_back(Ground);

	Stage::getInstance().setGravity({ 0.0f, 25.0f });

	Stage::getInstance().setWorldSize(RECT(0, 0, 1920, 1080));
	charaId = Stage::getInstance().registerGameObjectSprite(Chara);
	Stage::getInstance().registerGameObjectSprite(GosList);
	Stage::getInstance().initializeDetectors();
}