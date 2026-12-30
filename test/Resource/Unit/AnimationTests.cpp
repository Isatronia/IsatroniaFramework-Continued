//--------------------------------------------------------------------------------------
// File: AnimationTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>
#include <vector>

#include "Isatronia/Resource/Animation.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/ImageLifetime.h"
#include "Support/SyntheticImageBuilder.h"

namespace
{
	using Isatronia::Framework::Duration;
	using Isatronia::Framework::TimePoint;
	using Isatronia::Resource::Animation;
	using Isatronia::TestSupport::ScopedResourceManagers;
} // namespace

TEST(Animation, PlaybackAdvanceAndWrap)
{
	ScopedResourceManagers managers;

	Animation::Clip clip;
	for (unsigned char red : std::vector<unsigned char>{ 10, 20, 30 })
	{
		auto image = managers.memory.create<Isatronia::Resource::Image>();
		Isatronia::TestSupport::PopulateSolidImage(*image, 1, 1, red, 0, 0, 255);
		clip.push_back(std::move(image));
	}

	auto anim = managers.memory.create<Animation>();

	anim->setClip(std::move(clip));
	anim->setFrameRate(10);
	EXPECT_EQ(std::chrono::milliseconds(100), anim->getFrameDuration());
	EXPECT_NEAR(anim->getFrameRate(), 10.0f, 1e-4f);

	const TimePoint t0 = TimePoint(std::chrono::seconds(200));
	anim->resetPlayback(t0);
	EXPECT_EQ(10, (*anim->getCurrentImage(t0))[0].r);
	EXPECT_EQ(10, (*anim->getCurrentImage(t0 + std::chrono::milliseconds(99)))[0].r);
	EXPECT_EQ(20, (*anim->getCurrentImage(t0 + std::chrono::milliseconds(100)))[0].r);
	EXPECT_EQ(10, (*anim->getCurrentImage(t0 + std::chrono::milliseconds(350)))[0].r);
	EXPECT_EQ(20, (*anim->getCurrentImage(t0 + std::chrono::milliseconds(400)))[0].r);
}

TEST(Animation, SubMillisecondFrameRate)
{
	ScopedResourceManagers managers;

	auto anim = managers.memory.create<Animation>();

	anim->setFrameRate(2000);
	EXPECT_EQ(std::chrono::microseconds(500), anim->getFrameDuration());
}

TEST(Animation, RejectsNonPositiveRateAndDuration)
{
	ScopedResourceManagers managers;

	auto anim = managers.memory.create<Animation>();

	EXPECT_THROW(anim->setFrameRate(0), std::invalid_argument);
	EXPECT_THROW(anim->setFrameDuration(Duration::zero()), std::invalid_argument);
	EXPECT_THROW(anim->setFrameDuration(Duration(-1)), std::invalid_argument);
}

TEST(Animation, BindOriginRemainderAndRejectedReplacement)
{
	using namespace std::chrono_literals;
	ScopedResourceManagers env;
	Isatronia::TestSupport::ImageLifetime trace;
	const TimePoint start{};
	for (bool clear : { false, true })
		for (bool delayed : { false, true })
		{
			SCOPED_TRACE(clear);
			SCOPED_TRACE(delayed);
			Animation anim;
			anim.setFrameDuration(100ms);
			auto unbound = [&]()
			{
				EXPECT_THROW(anim.getCurrentImage(), std::logic_error);
				EXPECT_THROW(anim.getCurrentImage(start + 170ms), std::logic_error);
				EXPECT_THROW(anim.getImageByIndex(0), std::logic_error);
			};
			unbound();
			Animation::Clip oldFrames, next;
			for (int i = 0; i < 3; ++i)
			{
				oldFrames.push_back(env.memory.create<Isatronia::Resource::Image>());
				next.push_back(env.memory.create<Isatronia::Resource::Image>());
			}
			anim.setClip(oldFrames, start);
			EXPECT_EQ(oldFrames[1].id(), anim.getCurrentImage(start + 150ms).id());
			if (clear)
			{
				anim.clearClip(start + 150ms);
				anim.clearClip(start + 150ms);
				unbound();
			}
			const auto bind = start + 175ms;
			anim.setClip(next, bind);
			for (const auto& frame : oldFrames)
				trace.check(env.memory, frame.id(), 1, 0);
			if (!delayed)
				for (const auto offset : { 0ms, 50ms, 99ms })
					EXPECT_EQ(next[0].id(), anim.getCurrentImage(bind + offset).id());
			EXPECT_EQ(next[1].id(), anim.getCurrentImage(bind + 100ms).id());
		}
	for (bool empty : { false, true })
	{
		Animation anim;
		anim.setFrameRate(10);
		Animation::Clip frames, invalid;
		for (int i = 0; i < 3; ++i)
		{
			frames.push_back(env.memory.create<Isatronia::Resource::Image>());
			invalid.push_back(env.memory.create<Isatronia::Resource::Image>());
		}
		anim.setClip(frames, start);
		EXPECT_EQ(frames[1].id(), anim.getCurrentImage(start + 150ms).id());
		if (empty)
			invalid.clear();
		else
			invalid[1] = {};
		EXPECT_THROW(anim.setClip(invalid, start + 175ms), std::invalid_argument);
		for (const auto& frame : frames)
			trace.check(env.memory, frame.id(), 2, 0);
		EXPECT_EQ(frames[1].id(), anim.getCurrentImage(start + 199ms).id());
		EXPECT_EQ(frames[2].id(), anim.getCurrentImage(start + 200ms).id());
	}
	EXPECT_TRUE(env.empty());
}
