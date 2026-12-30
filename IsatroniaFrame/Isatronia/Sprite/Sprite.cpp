#include "Sprite.h"
#include "SpriteLoader.h"

namespace Isatronia::Sprite
{
	// Construct the empty map before taking any ownership from other.
	Sprite::Sprite(Sprite&& other)
	{
		*this = std::move(other);
	}

	Sprite& Sprite::operator=(Sprite&& other) noexcept
	{
		if (this != &other)
		{
			mAnimList.swap(other.mAnimList);
			mAnimationIndex.swap(other.mAnimationIndex);
			mPlotMode = other.mPlotMode;
			other.mAnimList.clear();
		}
		return *this;
	}

	void Sprite::apply(SpriteLoadResult result)
	{
		if (result.animations.empty())
			throw std::invalid_argument("Missing animations.");
		for (const auto& entry : result.animations)
			if (!entry.second)
				throw std::invalid_argument("Null animation.");
		if (result.defaultClip.empty())
			result.defaultClip = result.animations.begin()->first;
		else if (!result.animations.contains(result.defaultClip))
			throw std::invalid_argument("Missing default animation.");

		mAnimList.swap(result.animations);
		mAnimationIndex.swap(result.defaultClip);
		mPlotMode = result.scaleMode;
	}

	Memory::Handle<Animation> Sprite::getAnimation(const string& name) const
	{
		auto it = mAnimList.find(name);
		return it == mAnimList.end() ? Memory::Handle<Animation>{} : it->second;
	}

	Memory::Handle<Animation> Sprite::setCurrentAnimClip(string name)
	{
		auto animation = getAnimation(name);
		if (animation)
			mAnimationIndex.swap(name);
		return animation;
	}

	Memory::Handle<Image> Sprite::getRenderingTarget() const
	{
		auto it = mAnimList.find(mAnimationIndex);
		if (it == mAnimList.end())
			throw std::logic_error("Unconfigured sprite.");
		return it->second->getCurrentImage();
	}
}
