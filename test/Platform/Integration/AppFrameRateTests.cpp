//--------------------------------------------------------------------------------------
// File: AppFrameRateTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

#include "Isatronia/Platform/FramePacer.h"
#include "Support/TestApps.h"

namespace
{
	using Isatronia::Framework::Clock;
	using Isatronia::TestSupport::TestApp;
	using Isatronia::Windows::FramePacer;
} // namespace

TEST(AppFrameRate, WrapperUpdatesAndRejectsInvalidRates)
{
	TestApp app(GetModuleHandleW(nullptr));
	EXPECT_EQ(60U, app.getFrameRate());
	EXPECT_EQ(60U, app.getFramePacer().targetFrameRate());

	app.setFrameRate(144);
	EXPECT_EQ(144U, app.getFrameRate());
	EXPECT_EQ(144U, app.getFramePacer().targetFrameRate());

	app.setFrameRate(240);
	EXPECT_EQ(240U, app.getFrameRate());
	EXPECT_EQ(240U, app.getFramePacer().targetFrameRate());

	EXPECT_THROW(app.setFrameRate(0), std::invalid_argument);
	EXPECT_EQ(240U, app.getFrameRate());

	const unsigned __int32 maxFps = FramePacer::maxTargetFrameRate();
	const unsigned __int32 uint32Max = (std::numeric_limits<unsigned __int32>::max)();
	if (maxFps < uint32Max)
	{
		const unsigned __int32 invalidRates[2] = { maxFps + 1U, uint32Max };
		for (size_t idx = 0; idx < 2; ++idx)
		{
			app.setFrameRate(144);
			EXPECT_THROW(app.setFrameRate(invalidRates[idx]), std::invalid_argument);
			EXPECT_EQ(144U, app.getFrameRate());
		}
	}
}
