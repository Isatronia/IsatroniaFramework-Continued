#include "DemoGame.h"

void UnitTest()
{
	using PAType = Isatronia::Physics::PhysicsActorType;

	GameObjectSprite Chara;
	Chara.mSprite.loadSpriteFromFile("F:\\Programs\\Visual Studio 2022\\IsatroniaFrame\\rcs\\charaSprite.ifsprite");
	RECT r = Chara.mSprite.getRenderingTarget()->getImageRect();
	auto hb = Isatronia::Physics::IFAABB2D(r);
	Chara.mActor->setMass(150);
	Chara.mActor->setHitBox(hb);
	Chara.mActor->setType(PAType::Dynamic);


	GameObjectSprite Ground;
	//Ground.mSprite.loadSpriteFromFile("F:\\Programs\\Visual Studio 2022\\IsatroniaFrame\\rcs\\wall.ifSprite");
	hb = Isatronia::Physics::IFAABB2D(RECT(0, 1000, 1920, 1080));
	Ground.mActor->setType(PAType::Static);
	Ground.mActor->setHitBox(hb);
}