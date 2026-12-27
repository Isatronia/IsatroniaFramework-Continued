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
#include "Support/SyntheticImageBuilder.h"

namespace
{
	using Isatronia::Framework::Duration;
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Framework::TimePoint;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::AnimationManager;
	using Isatronia::TestSupport::CreateManagedRedImage;
	using Isatronia::TestSupport::ScopedResourceManagers;
} // namespace

TEST(Animation, PlaybackAdvanceAndWrap)
{
	ScopedResourceManagers managers;

	std::vector<size_t> clip;
	clip.push_back(CreateManagedRedImage(10));
	clip.push_back(CreateManagedRedImage(20));
	clip.push_back(CreateManagedRedImage(30));

	const size_t animId = AnimationManager::alloc();
	ObserverPtr<Animation> anim = AnimationManager::get(animId);
	ASSERT_TRUE(anim.isValid());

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

	const size_t animId = AnimationManager::alloc();
	ObserverPtr<Animation> anim = AnimationManager::get(animId);
	ASSERT_TRUE(anim.isValid());

	anim->setFrameRate(2000);
	EXPECT_EQ(std::chrono::microseconds(500), anim->getFrameDuration());
}

TEST(Animation, RejectsNonPositiveRateAndDuration)
{
	ScopedResourceManagers managers;

	const size_t animId = AnimationManager::alloc();
	ObserverPtr<Animation> anim = AnimationManager::get(animId);
	ASSERT_TRUE(anim.isValid());

	EXPECT_THROW(anim->setFrameRate(0), std::invalid_argument);
	EXPECT_THROW(anim->setFrameDuration(Duration::zero()), std::invalid_argument);
	EXPECT_THROW(anim->setFrameDuration(Duration(-1)), std::invalid_argument);
}
