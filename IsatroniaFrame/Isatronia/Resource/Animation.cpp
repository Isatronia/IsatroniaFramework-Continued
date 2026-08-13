//--------------------------------------------------------------------------------------
// File: Animation.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Animation.h"

#include "Utils.h"
#include "Macro.h"
#include "BitMap.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <charconv>

#define __DEFAULT_CLIP_FRAMEGAP__	33

namespace Isatronia::Resource
{
	using std::vector;
	namespace fs = std::filesystem;

	Animation::Animation()
	{
		mAnimClip = vector<size_t>();
		mIndex = static_cast<unsigned __int32>( 0 );
		mTimer = Framework::Timer();
		mFrameGap = __DEFAULT_CLIP_FRAMEGAP__;
		return;
	}

	Animation::Animation(Animation&& anim) noexcept
	{
		this->mAnimClip = std::move(anim.mAnimClip);
		this->mIndex = anim.mIndex;
		mTimer = anim.mTimer;
		mFrameGap = anim.mFrameGap;
		return;
	}

	Animation::~Animation()
	{
		deleteClip();
		return;
	}

	const vector<size_t>& Animation::getClip()
	{
		return mAnimClip;
	}

	void Animation::setClip(vector<size_t>&& clip)
	{
		deleteClip();
		mAnimClip = clip;
		return;
	}

	float Animation::getFrameRate()
	{
		return static_cast<float>( 1000 ) / mFrameGap;
	}

	void Animation::setFrameRate(unsigned __int32 frameRate)
	{
		mFrameGap = static_cast<unsigned __int32>( 1000.0 / frameRate );
		return;
	}

	Isatronia::Framework::ObserverPtr<Image> Animation::getImageByIndex(const size_t index)
	{
		return ImageManager::get(mAnimClip[index % mAnimClip.size()]);
	}

	Isatronia::Framework::ObserverPtr<Image> Animation::getCurrentImage()
	{
		if ( mTimer.deltaTime() > mFrameGap )
		{
			mIndex = ( mIndex + ( mTimer.deltaTime() / mFrameGap ) ) % static_cast<__int32>( mAnimClip.size() );
			mTimer.sign();
		}
		return ImageManager::get(mAnimClip[( mIndex )]);
	}
	void Animation::initialize()
	{
		Resource::initialize();
		std::vector<size_t>().swap(mAnimClip);
		mIndex = 0;
		mTimer.reset();
		mFrameGap = static_cast<__int32>( 1000 / 30 );
		return;
	}

	void Animation::finalize()
	{
		Resource::finalize();
		deleteClip();
	}

	void Animation::deleteClip()
	{
		try
		{
			for ( auto _IMG : mAnimClip )
			{
				ImageManager::release(_IMG);
			}
		}
		catch ( ... )
		{
			__POSTERR("Image may already released")
		}
		vector<size_t>().swap(mAnimClip);
		mIndex = 0;
		return;
	}
	std::pair<size_t, Animation&> AnimationLoader::load(std::filesystem::path path)
	{
		namespace fs = std::filesystem;

		if ( !fs::exists(path) )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}
		std::ifstream file = std::ifstream(path.wstring());
		if ( !file )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}

		size_t animId = AnimationManager::alloc();
		Animation& animation = *AnimationManager::get(animId);

		std::vector<size_t> clip;
		std::string line;
		fs::path clipPath = fs::path(path);
		fs::path _P = "";
		try
		{
			while ( std::getline(file, line) )
			{
				// 处理每一行内容
				auto [key, val] = Isatronia::Framework::SplitKeyValue(line);
				key = Framework::Strip(key);
				val = Framework::Strip(val);
				if ( "path" == key )
				{
					clipPath = fs::path(val);
					clipPath = clipPath.is_absolute() ? clipPath : fs::absolute(clipPath);
					continue;
				}
				if ( "framerate" == key )
				{
					__int32 framerate = 0;
					std::string_view Stripedval = Framework::Strip(val);
					auto [ptr, ec] = std::from_chars(Stripedval.data(), Stripedval.data() + Stripedval.size(), framerate);
					if ( ec == std::errc{} )
					{ // successful conversion
						animation.setFrameRate(framerate);
					}
					else
					{
						animation.setFrameRate(__DEFAULT_CLIP_FRAMEGAP__);
						__POSTERR("Clip framerate convertion failed, using default.");
					}
					continue;
				}
				if ( "anim" == key )
				{
					for ( auto _IMG : Framework::SplitString(val, ',') )
					{
						fs::path p(std::string(Framework::Strip(_IMG)));
						_P = p.is_absolute() ? p : clipPath / p;
						std::error_code ec;
						if ( !fs::exists(_P, ec) && ec )
						{
							std::string sz = ec.message();
							continue;
						}
						if ( ".bmp" == p.extension().string() )
						{
							ImageManager::setLoader(std::make_unique<BitmapLoader>());
							auto [id, img] = ImageManager::load(( clipPath / p ).string());
							clip.emplace_back(id);
							continue;
						}
					}
					continue;
				}
			}
		}
		catch ( ... )
		{
			for ( auto _ID : clip )
			{
				ImageManager::release(_ID);
			}
			AnimationManager::release(animId);
		}
		animation.setClip(std::move(clip));

		return { animId, animation };
	}
}
