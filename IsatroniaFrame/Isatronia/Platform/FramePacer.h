//--------------------------------------------------------------------------------------
// File: FramePacer.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "../Framework/Timer.h"

#include <limits>

namespace Isatronia::Windows
{
	class FramePacer
	{
	public:
		explicit FramePacer(unsigned __int32 _FPS = 60);

		static constexpr unsigned __int32 maxTargetFrameRate()
		{
			return static_cast<unsigned __int32>(
				((std::numeric_limits<unsigned __int32>::max)() < kTicksPerSecond)
					? (std::numeric_limits<unsigned __int32>::max)()
					: kTicksPerSecond);
		}

		void setTargetFrameRate(unsigned __int32 _FPS);
		void setTargetFrameRate(unsigned __int32 _FPS, Framework::TimePoint _NOW);
		unsigned __int32 targetFrameRate() const;
		Framework::Duration frameInterval() const;

		void reset();
		void reset(Framework::TimePoint _NOW);
		void pause();
		void pause(Framework::TimePoint _NOW);
		void resume();
		void resume(Framework::TimePoint _NOW);
		bool isPaused() const;

		Framework::TimePoint nextDeadline() const;
		Framework::Duration timeUntilNextFrame() const;
		Framework::Duration timeUntilNextFrame(Framework::TimePoint _NOW) const;
		bool tryConsumeFrame();
		bool tryConsumeFrame(Framework::TimePoint _NOW);
		unsigned __int64 overrunCount() const;

	private:
		Framework::TimePoint computeDeadline(unsigned __int64 _STEP) const;

	private:
		static_assert(1 == Framework::Clock::period::num, "Expected unit numerator steady_clock period.");
		static constexpr unsigned __int64 kTicksPerSecond = static_cast<unsigned __int64>(Framework::Clock::period::den);

		unsigned __int32 _mTargetFps;
		Framework::TimePoint _mEpoch;
		Framework::TimePoint _mNextDeadline;
		unsigned __int64 _mNextStep;
		unsigned __int64 _mOverrunCount;
		bool _mPaused;
	};
}
