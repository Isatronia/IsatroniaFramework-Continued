//--------------------------------------------------------------------------------------
// File: Animation.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Animation.h"

#include "Utils.h"
#include "ImageDecode.h"
#include <chrono>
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

	Animation::Animation(Animation&& anim)
		: _mTimer(anim._mTimer),
		  _mFrameDuration(anim._mFrameDuration),
		  _mAccumulated(anim._mAccumulated),
		  _mAnimClip(std::move(anim._mAnimClip)),
		  _mIndex(anim._mIndex)
	{
		return;
	}

	const Animation::Clip& Animation::getClip() const noexcept
	{
		return _mAnimClip;
	}

	void Animation::setClip(Clip clip, std::optional<Framework::TimePoint> now)
	{
		if (clip.empty())
			throw std::invalid_argument("Empty animation clip.");
		for (const auto& frame : clip)
			if (!frame)
				throw std::invalid_argument("Missing animation frame.");
		_mAnimClip.swap(clip);
		resetPlayback(now ? *now : Framework::Clock::now());
	}

	void Animation::clearClip(Framework::TimePoint now)
	{
		Clip old;
		old.swap(_mAnimClip);
		resetPlayback(now);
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

	Memory::Handle<Image> Animation::getImageByIndex(const size_t index)
	{
		if (_mAnimClip.empty())
			throw std::logic_error("Unbound animation.");
		return _mAnimClip[index % _mAnimClip.size()];
	}

	Memory::Handle<Image> Animation::getCurrentImage()
	{
		return getCurrentImage(Framework::Clock::now());
	}

	Memory::Handle<Image> Animation::getCurrentImage(Framework::TimePoint now)
	{
		if (_mAnimClip.empty())
			throw std::logic_error("Unbound animation.");
		const Framework::Duration elapsed = _mTimer.deltaTime(now);
		_mTimer.sign(now);
		if ( elapsed > Framework::Duration::zero() )
		{
			_mAccumulated += elapsed;
		}
		if (_mAccumulated >= _mFrameDuration)
		{
			const unsigned __int64 steps = static_cast<unsigned __int64>( _mAccumulated / _mFrameDuration );
			_mAccumulated -= _mFrameDuration * static_cast<Framework::Duration::rep>( steps );
			_mIndex = static_cast<unsigned __int32>(
				( static_cast<unsigned __int64>( _mIndex ) + steps ) % static_cast<unsigned __int64>( _mAnimClip.size() )
			);
		}
		return _mAnimClip[_mIndex];
	}

	void Animation::initialize()
	{
		Resource::initialize();
		clearClip();
		_mFrameDuration = DurationFromFrameRate(__DEFAULT_CLIP_FRAMERATE__);
		return;
	}

	void Animation::finalize()
	{
		Resource::finalize();
		clearClip();
	}

	Memory::Handle<Animation> AnimationFactory::load(const std::filesystem::path& path) const
	{
		return Detail::LoadClip(memory(), path);
	}

	Memory::Handle<Animation> Detail::LoadClip(Memory::IFMemory& manager, const std::filesystem::path& path)
	{
		if (Framework::ToLower(path.extension().string()) != ".ifclip")
			throw std::runtime_error("Expected .ifclip");
		if ( !std::filesystem::exists(path) )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}
		std::ifstream file(path);
		if ( !file )
		{
			throw std::runtime_error("File not found (path: " + path.string() + " )");
		}

		Animation animation;
		Animation::Clip clip;
		std::string line;
		std::filesystem::path clipPath;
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
					if (ext == ".bmp")
						clip.push_back(LoadBitmap(manager, framePath));
					else if (ext == ".jpg" || ext == ".jpeg" || ext == ".png")
						clip.push_back(LoadWic(manager, framePath));
					else
						throw std::runtime_error("Unsupported animation frame extension: " + ext);
				}
			}
		}
		if (file.bad())
			throw std::runtime_error("Error reading clip: " + path.string());
		if (clip.empty())
			throw std::runtime_error("Animation clip contains no frames: " + path.string());
		animation.setClip(std::move(clip));
		return manager.create<Animation>(std::move(animation));
	}
}
