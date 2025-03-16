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
	using Resource::AnimationManager;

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
		std::unordered_map<string, size_t>().swap(mAnimList);
		mState = SpriteState::beforeCreate;
		mAnimationIndex = "idle";
		mPlotMode = Isatronia::Windows::PixelPlotMode::Fixed;
	}

	Sprite::Sprite(const std::string& path)
	{
		mAnimList = std::unordered_map<string, size_t>();
		mState = SpriteState::beforeCreate;
		mAnimationIndex = std::string();
		mPlotMode = Isatronia::Windows::PixelPlotMode::Fixed;
	}

	Sprite::Sprite(Sprite&& _S) noexcept
	{
		mAnimList.swap(_S.mAnimList);
		mState = _S.mState;
		mAnimationIndex = _S.mAnimationIndex;
		mPlotMode = _S.mPlotMode;
		// deal with pointers.
		return;
	}

	Sprite::~Sprite()
	{
		for ( auto [s, anim] : mAnimList )
		{
			AnimationManager::release(anim);
		}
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

	Framework::ObserverPtr<Image> Sprite::getRenderingTarget()
	{
		try
		{
			return ( getAnimObsPtr(mAnimationIndex)->getCurrentImage() );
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
			AnimationManager::release(v);
		}
		mState = Isatronia::Sprite::SpriteState::beforeCreate;
		mAnimationIndex = "idle";
	}

	//------------------------------------------------------------------------------
	// Sprite Loader
	//------------------------------------------------------------------------------

	void Sprite::loadSpriteFromFile(const std::filesystem::path path)
	{
		namespace fs = std::filesystem;
		using namespace Framework;
		using Isatronia::Windows::PixelPlotMode;
		if ( !fs::exists(path) )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}
		std::ifstream file = std::ifstream(path);
		if ( !file )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");

		}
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
					if ( "mode" == key )
					{
						if ( "fixed" == val )
						{
							mPlotMode = PixelPlotMode::Fixed;
							continue;
						}
						if ( "strech" == val )
						{
							mPlotMode = PixelPlotMode::Stretch;
							continue;
						}
						if ( "repeat" == val )
						{
							mPlotMode = PixelPlotMode::Repeat;
						}
					}
					continue;
				}// Key size 1 end
				if ( 2 == keys.size() )
				{
					if ( "clip" == keys[0] )
					{
						if ( !Resource::AnimationManager::isReadyToLoad() )
						{
							Resource::AnimationManager::setLoader(std::make_unique<Resource::AnimationLoader>());
						}
						auto [animid, anim] = Resource::AnimationManager::load(val);
						mAnimList[keys[1]] = animid;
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