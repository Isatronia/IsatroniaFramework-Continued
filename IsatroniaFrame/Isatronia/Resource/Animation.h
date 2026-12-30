//--------------------------------------------------------------------------------------
// File: Animation.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include <chrono>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <vector>

#include "Image.h"
#include "Resource.h"
#include "Memory/Factory.h"
#include "Timer.h"

namespace Isatronia::Resource
{
	class Animation: public Resource
	{
	public:
		Animation();
		Animation(const Animation&) = delete;
		Animation(Animation&&);
		using Clip = std::vector<Memory::Handle<Image>>;

		const Clip& getClip() const noexcept;
		void setClip(Clip clip, std::optional<Framework::TimePoint> now = std::nullopt);
		void clearClip(Framework::TimePoint now = Framework::Clock::now());
		float getFrameRate() const;
		void setFrameRate(unsigned __int32 frameRate);
		Framework::Duration getFrameDuration() const;
		void setFrameDuration(Framework::Duration frameDuration);
		void resetPlayback();
		void resetPlayback(Framework::TimePoint now);

		Memory::Handle<Image> getCurrentImage();
		Memory::Handle<Image> getCurrentImage(Framework::TimePoint now);
		Memory::Handle<Image> getImageByIndex(const size_t index);

		virtual void initialize() override;
		virtual void finalize() override;

	private:
		Framework::Timer _mTimer;
		Framework::Duration _mFrameDuration;
		Framework::Duration _mAccumulated;
		Clip _mAnimClip;
		unsigned __int32 _mIndex;
	};

	class AnimationFactory;
	struct AnimationDesc
	{
		using Factory = AnimationFactory;
	};

	class AnimationFactory final : private Memory::IFFactoryBase
	{
	public:
		AnimationFactory(Memory::IFMemory& manager, const AnimationDesc&) noexcept : IFFactoryBase(manager) {}
		Memory::Handle<Animation> load(const std::filesystem::path& path) const;
	};

	namespace Detail
	{
		Memory::Handle<Animation> LoadClip(Memory::IFMemory& manager, const std::filesystem::path& path);
	}
}
