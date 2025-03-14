//--------------------------------------------------------------------------------------
// File: Animation.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include <vector>

#include "Image.h"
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

	public:
		const std::vector<size_t>& getClip();
		void setClip(std::vector<size_t>&& clip);
		float getFrameRate();
		void setFrameRate(unsigned __int32 frameRate);


		Isatronia::Framework::ObserverPtr<Image> getCurrentImage();
		Isatronia::Framework::ObserverPtr<Image> getImageByIndex(const size_t index);

		
		virtual void initialize()override;
		virtual void finalize()override;

	protected:
		void deleteClip();

	private:
		Framework::Timer mTimer;
		unsigned __int32 mFrameGap;
		// ´æ·ÅImageµÄid
		std::vector<size_t> mAnimClip;
		unsigned __int32 mIndex;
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