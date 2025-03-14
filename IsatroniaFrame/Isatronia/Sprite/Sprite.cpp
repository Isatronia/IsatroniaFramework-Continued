#include "Sprite.h"
#include "Utils.h"
#include "Macro.h"
#include "Exception.h"
#include "RuntimeException.h"

#include <errors.h>
#include <exception>
#include <fstream>

namespace Isatronia::Sprite
{
	using namespace Isatronia::Exception;

	template<typename T>
	inline void _SWAP_AND_RELEASE(T*& _Source, T*& _Target)
	{
		if ( _Target )
		{
			if ( _Source )
				delete _Source;
			_Source = _Target;
			_Target = nullptr;
		}
		return;
	}

	Sprite::Sprite()
	{
		std::unordered_map<string, Framework::ObserverPtr<Animation>>().swap(mAnimList);
		mState = SpriteState::beforeCreate;
		mAnimationIndex = "idle";
	}

	Sprite::Sprite(const std::string& path)
	{
		mAnimList = std::unordered_map<string, Framework::ObserverPtr<Animation>>();
		mState = SpriteState::beforeCreate;
		mAnimationIndex = std::string();
	}

	Sprite::Sprite(Sprite&& _S) noexcept
	{
		mAnimList.swap(_S.mAnimList);
		mState = _S.mState;
		mAnimationIndex = _S.mAnimationIndex;

		// deal with pointers.
		return;
	}

	Sprite::~Sprite()
	{
		for ( auto [s, anim] : mAnimList )
		{
			anim->finalize();
		}
		return;
	}

	void Sprite::operator=(Sprite&& _S) noexcept
	{
		finalize();
		mAnimList.swap(_S.mAnimList);
		mState = _S.mState;
		mAnimationIndex = _S.mAnimationIndex;
		return;
	}

	Framework::ObserverPtr<Image> Sprite::getRenderingTarget()
	{
		try
		{
			return ( mAnimList[mAnimationIndex]->getCurrentImage() );
		}
		catch ( ... )
		{
			throw new std::runtime_error("Animation Index not included");
		}
		return Framework::ObserverPtr<Image>();
	}

	void Sprite::setRenderingMode(Isatronia::Windows::PixelPlotMode _m)
	{
		mPlotMode = _m;
	}

	Isatronia::Windows::PixelPlotMode Sprite::getRenderingMode()
	{
		return mPlotMode;
	}

	void Sprite::setCurrentAnimClip(std::string _key)
	{
		if ( mAnimList.contains(_key) ) { mAnimationIndex = _key; }
		return;
	}

	void Sprite::finalize()
	{
		for ( auto [k, v] : mAnimList )
		{
			v->finalize();
		}
		mState = SpriteState::beforeCreate;
		mAnimationIndex = 'idle';
	}

	//------------------------------------------------------------------------------
	// Sprite Loader
	//------------------------------------------------------------------------------

	void Sprite::loadSpriteFromFile(const std::filesystem::path path)
	{
		namespace fs = std::filesystem;
		using namespace Framework;
		if ( !fs::exists(path) )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}
		std::ifstream file = std::ifstream(path.string());
		string line = "";
		try
		{
			while ( std::getline(file, line) )
			{
				// 处理每一行内容
				auto [key, v] = Isatronia::Framework::splitKeyValue(line);
				auto keys = Isatronia::Framework::splitString(key, ' ');
				std::string val = make_string(strip(v));
				if ( 1 == keys.size() )
				{
					continue;
				}
				if ( 2 == keys.size() )
				{
					if ( "clip" == keys[0] )
					{
						if ( !Resource::AnimationManager::isReadyToLoad() )
						{
							Resource::AnimationManager::setLoader(std::make_unique<Resource::AnimationLoader>());
						}
						auto [animid, anim] = Resource::AnimationManager::load(val);
						mAnimList[keys[1]] = Resource::AnimationManager::get(animid);
						continue;
					}
					continue;
				}
			}
		}
		catch ( ... )
		{
			__POSTERR("Sprite Init Error");
		}
		mState = SpriteState::created;
		return;
	}
}