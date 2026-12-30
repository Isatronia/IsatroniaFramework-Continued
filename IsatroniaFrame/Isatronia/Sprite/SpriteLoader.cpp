#include "SpriteLoader.h"

namespace Isatronia::Sprite::Detail
{
	Memory::Handle<Sprite> PublishSprite(Memory::IFMemory& manager, SpriteLoadResult result)
	{
		Sprite sprite;
		sprite.apply(std::move(result));
		return manager.create<Sprite>(std::move(sprite));
	}
}
