//--------------------------------------------------------------------------------------
// File: FramePacer.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "../Framework/Timer.h"

namespace Isatronia::Windows
{
	class FramePacer
	{
	public:
		explicit FramePacer(unsigned __int32 targetFps = 60);

		void setTargetFrameRate(unsigned __int32 targetFps);
		void setTargetFrameRate(unsigned __int32 targetFps, Framework::TimePoint now);
		unsigned __int32 targetFrameRate() const;
		Framework::Duration frameInterval() const;

		void reset();
		void reset(Framework::TimePoint now);
		void pause();
		void pause(Framework::TimePoint now);
		void resume();
		void resume(Framework::TimePoint now);
		bool isPaused() const;

		Framework::TimePoint nextDeadline() const;
		Framework::Duration timeUntilNextFrame() const;
		Framework::Duration timeUntilNextFrame(Framework::TimePoint now) const;
		bool tryConsumeFrame();
		bool tryConsumeFrame(Framework::TimePoint now);
		unsigned __int64 overrunCount() const;

	private:
		Framework::TimePoint computeDeadline(unsigned __int64 step) const;

	private:
		unsigned __int32 _mTargetFps;
		Framework::TimePoint _mEpoch;
		Framework::TimePoint _mNextDeadline;
		unsigned __int64 _mNextStep;
		unsigned __int64 _mOverrunCount;
		bool _mPaused;
	};
}
