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
#include "WICImageLoader.h"
#include <chrono>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <charconv>
#include <stdexcept>

#define __DEFAULT_CLIP_FRAMERATE__	30

namespace Isatronia::Resource
{
	Framework::Duration DurationFromFrameRate(unsigned __int32 frameRate)
	{
		if ( 0 == frameRate )
		{
			throw std::invalid_argument("Frame rate must be positive.");
		}
		constexpr unsigned __int64 ticksPerSecond =
			static_cast<unsigned __int64>( Framework::Clock::period::den ) /
			static_cast<unsigned __int64>( Framework::Clock::period::num );
		const unsigned __int64 divisor = static_cast<unsigned __int64>( frameRate );
		unsigned __int64 roundedTicks = ( ticksPerSecond + ( divisor / 2 ) ) / divisor;
		if ( 0 == roundedTicks )
		{
			roundedTicks = 1;
		}
		return Framework::Duration(static_cast<Framework::Duration::rep>( roundedTicks ));
	}

	Animation::Animation()
		: _mTimer(),
		  _mFrameDuration(DurationFromFrameRate(__DEFAULT_CLIP_FRAMERATE__)),
		  _mAccumulated(Framework::Duration::zero()),
		  _mAnimClip(),
		  _mIndex(0)
	{
		return;
	}

	Animation::Animation(Animation&& anim) noexcept
		: _mTimer(anim._mTimer),
		  _mFrameDuration(anim._mFrameDuration),
		  _mAccumulated(anim._mAccumulated),
		  _mAnimClip(std::move(anim._mAnimClip)),
		  _mIndex(anim._mIndex)
	{
		return;
	}

	Animation::~Animation()
	{
		deleteClip();
		return;
	}

	const std::vector<size_t>& Animation::getClip()
	{
		return _mAnimClip;
	}

	void Animation::setClip(std::vector<size_t>&& clip)
	{
		deleteClip();
		_mAnimClip = std::move(clip);
		return;
	}

	float Animation::getFrameRate() const
	{
		return static_cast<float>(
			Framework::Seconds(std::chrono::seconds(1)).count() /
			Framework::Seconds(_mFrameDuration).count()
		);
	}

	void Animation::setFrameRate(unsigned __int32 frameRate)
	{
		_mFrameDuration = DurationFromFrameRate(frameRate);
		return;
	}

	Framework::Duration Animation::getFrameDuration() const
	{
		return _mFrameDuration;
	}

	void Animation::setFrameDuration(Framework::Duration frameDuration)
	{
		if ( frameDuration <= Framework::Duration::zero() )
		{
			throw std::invalid_argument("Frame duration must be positive.");
		}
		_mFrameDuration = frameDuration;
		return;
	}

	void Animation::resetPlayback()
	{
		resetPlayback(Framework::Clock::now());
		return;
	}

	void Animation::resetPlayback(Framework::TimePoint now)
	{
		_mIndex = 0;
		_mAccumulated = Framework::Duration::zero();
		_mTimer.reset(now);
		return;
	}

	Isatronia::Framework::ObserverPtr<Image> Animation::getImageByIndex(const size_t index)
	{
		return ImageManager::get(_mAnimClip[index % _mAnimClip.size()]);
	}

	Isatronia::Framework::ObserverPtr<Image> Animation::getCurrentImage()
	{
		return getCurrentImage(Framework::Clock::now());
	}

	Isatronia::Framework::ObserverPtr<Image> Animation::getCurrentImage(Framework::TimePoint now)
	{
		const Framework::Duration elapsed = _mTimer.deltaTime(now);
		_mTimer.sign(now);
		if ( elapsed > Framework::Duration::zero() )
		{
			_mAccumulated += elapsed;
		}
		if ( !_mAnimClip.empty() && _mFrameDuration > Framework::Duration::zero() && _mAccumulated >= _mFrameDuration )
		{
			const unsigned __int64 steps = static_cast<unsigned __int64>( _mAccumulated / _mFrameDuration );
			_mAccumulated -= _mFrameDuration * static_cast<Framework::Duration::rep>( steps );
			_mIndex = static_cast<unsigned __int32>(
				( static_cast<unsigned __int64>( _mIndex ) + steps ) % static_cast<unsigned __int64>( _mAnimClip.size() )
			);
		}
		return ImageManager::get(_mAnimClip[_mIndex]);
	}

	void Animation::initialize()
	{
		Resource::initialize();
		std::vector<size_t>().swap(_mAnimClip);
		_mIndex = 0;
		_mAccumulated = Framework::Duration::zero();
		_mTimer.reset();
		_mFrameDuration = DurationFromFrameRate(__DEFAULT_CLIP_FRAMERATE__);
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
			for ( auto _IMG : _mAnimClip )
			{
				ImageManager::release(_IMG);
			}
		}
		catch ( ... )
		{
			__POSTERR("Image may already released")
		}
		std::vector<size_t>().swap(_mAnimClip);
		_mIndex = 0;
		return;
	}

	std::pair<size_t, Animation&> AnimationLoader::load(std::filesystem::path path)
	{
		if ( !std::filesystem::exists(path) )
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
		std::filesystem::path clipPath = std::filesystem::path(path);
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
					clipPath = std::filesystem::path(val);
					clipPath = clipPath.is_absolute() ? clipPath : std::filesystem::absolute(clipPath);
					continue;
				}
				if ( "framerate" == key )
				{
					__int32 framerate = 0;
					std::string_view stripedVal = Framework::Strip(val);
					auto [ptr, ec] = std::from_chars(stripedVal.data(), stripedVal.data() + stripedVal.size(), framerate);
					if ( std::errc{} == ec && ptr == stripedVal.data() + stripedVal.size() && 0 < framerate )
					{
						animation.setFrameRate(static_cast<unsigned __int32>( framerate ));
					}
					else
					{
						animation.setFrameRate(__DEFAULT_CLIP_FRAMERATE__);
						__POSTERR("Clip framerate conversion failed or non-positive, using default.");
					}
					continue;
				}
				if ( "anim" == key )
				{
					for ( const std::string& _IMG : Framework::SplitString(val, ',') )
					{
						std::string_view trimmed = Framework::Strip(_IMG);
						if ( trimmed.empty() )
						{
							continue;
						}
						std::filesystem::path p{ std::string(trimmed) };
						std::filesystem::path framePath = p.is_absolute() ? p : clipPath / p;
						std::error_code ec;
						if ( !std::filesystem::exists(framePath, ec) || ec )
						{
							throw std::runtime_error("Animation frame file not found: " + framePath.string());
						}
						const std::string ext = Framework::ToLower(framePath.extension().string());
						size_t loadedImageId = 0;
						if ( ".bmp" == ext )
						{
							BitmapLoader loader;
							std::pair<size_t, Image&> loaded = loader.load(framePath);
							loadedImageId = loaded.first;
						}
						else if ( ".jpg" == ext || ".jpeg" == ext || ".png" == ext )
						{
							WICImageLoader loader;
							std::pair<size_t, Image&> loaded = loader.load(framePath);
							loadedImageId = loaded.first;
						}
						else
						{
							throw std::runtime_error("Unsupported animation frame extension: " + ext);
						}
						try
						{
							clip.emplace_back(loadedImageId);
						}
						catch ( ... )
						{
							ImageManager::release(loadedImageId);
							throw;
						}
					}
					continue;
				}
			}
			if ( clip.empty() )
			{
				throw std::runtime_error("Animation clip contains no frames: " + path.string());
			}
		}
		catch ( ... )
		{
			for ( size_t _ID : clip )
			{
				ImageManager::release(_ID);
			}
			AnimationManager::release(animId);
			throw;
		}
		animation.setClip(std::move(clip));

		return { animId, animation };
	}
}
