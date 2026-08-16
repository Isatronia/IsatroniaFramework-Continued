#include "Sprite.h"
#include "SpriteLoader.h"

#include <stdexcept>

namespace Isatronia::Sprite
{
	using Resource::AnimationManager;

	Sprite::Sprite()
	{
		std::unordered_map<string, size_t>().swap(mAnimList);
		mState = SpriteState::beforeCreate;
		mAnimationIndex = "idle";
		mPlotMode = Isatronia::Rendering::ScaleMode::Fixed;
	}

	Sprite::Sprite(Sprite&& _S) noexcept
	{
		mAnimList.swap(_S.mAnimList);
		mState = _S.mState;
		mAnimationIndex = _S.mAnimationIndex;
		mPlotMode = _S.mPlotMode;
		return;
	}

	Sprite::~Sprite()
	{
		releaseAnimations();
		return;
	}

	void Sprite::operator=(Sprite&& _S) noexcept
	{
		finalize();
		mAnimList.swap(_S.mAnimList);
		mState = _S.mState;
		mAnimationIndex = _S.mAnimationIndex;
		mPlotMode = _S.mPlotMode;
		return;
	}

	void Sprite::apply(SpriteLoadResult&& result)
	{
		if ( result.animations.empty() )
		{
			throw std::runtime_error("SpriteLoadResult contains no animations.");
		}
		if ( !result.defaultClip.empty() && !result.animations.contains(result.defaultClip) )
		{
			throw std::runtime_error("SpriteLoadResult default clip is not present in animations.");
		}

		releaseAnimations();
		mAnimList.swap(result.animations);
		mAnimationIndex = result.defaultClip.empty() ? mAnimList.begin()->first : result.defaultClip;
		mPlotMode = result.scaleMode;
		mState = SpriteState::created;
		return;
	}

	void Sprite::loadSpriteFromFile(const std::filesystem::path path)
	{
		SpriteLoadResult result = SpriteLoaderFactory::getInstance().load(path);
		apply(std::move(result));
		return;
	}

	Framework::ObserverPtr<Image> Sprite::getRenderingTarget()
	{
		try
		{
			return ( getAnimObsPtr(mAnimationIndex)->getCurrentImage() );
		}
		catch ( ... )
		{
			throw std::runtime_error("Animation Index not included");
		}
	}

	void Sprite::setRenderingMode(Isatronia::Rendering::ScaleMode _m)
	{
		mPlotMode = _m;
	}

	Isatronia::Rendering::ScaleMode Sprite::getRenderingMode()
	{
		return mPlotMode;
	}

	void Sprite::setCurrentAnimClip(std::string _key)
	{
		if ( mAnimList.contains(_key) )
		{
			mAnimationIndex = _key;
		}
		return;
	}

	void Sprite::finalize()
	{
		releaseAnimations();
		mState = SpriteState::beforeCreate;
		mAnimationIndex = "idle";
		return;
	}

	void Sprite::releaseAnimations()
	{
		for ( auto [name, animId] : mAnimList )
		{
			AnimationManager::release(animId);
		}
		std::unordered_map<string, size_t>().swap(mAnimList);
		return;
	}
}