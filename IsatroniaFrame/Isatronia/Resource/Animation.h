//--------------------------------------------------------------------------------------
// File: Animation.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include <chrono>
#include <stdexcept>
#include <vector>

#include "LegacyImageLoader.h"
#include "Resource.h"
#include "IFMemory.h"
#include "Timer.h"

namespace Isatronia::Resource
{
	class Animation: public Resource
	{
	public:
		Animation();
		Animation(Animation&) = delete;
		Animation(Animation&&) noexcept;
		~Animation();

		const std::vector<size_t>& getClip();
		void setClip(std::vector<size_t>&& clip);
		float getFrameRate() const;
		void setFrameRate(unsigned __int32 frameRate);
		Framework::Duration getFrameDuration() const;
		void setFrameDuration(Framework::Duration frameDuration);
		void resetPlayback();
		void resetPlayback(Framework::TimePoint now);

		Isatronia::Framework::ObserverPtr<Image> getCurrentImage();
		Isatronia::Framework::ObserverPtr<Image> getCurrentImage(Framework::TimePoint now);
		Isatronia::Framework::ObserverPtr<Image> getImageByIndex(const size_t index);

		virtual void initialize() override;
		virtual void finalize() override;

	protected:
		void deleteClip();

	private:
		Framework::Timer _mTimer;
		Framework::Duration _mFrameDuration;
		Framework::Duration _mAccumulated;
		// 存放Image的id
		std::vector<size_t> _mAnimClip;
		unsigned __int32 _mIndex;
	};

	

	class AnimationLoader: public Isatronia::Framework::ResourceLoader<Animation>
	{
	public:
		virtual std::pair<size_t, Animation&> load(std::filesystem::path path) override;
	};

	//----------------------------------------------------------------------------------------
	// Define for statics and templates
	//----------------------------------------------------------------------------------------

	using AnimationManager = Isatronia::Framework::IFResourceManager<Animation>;
}