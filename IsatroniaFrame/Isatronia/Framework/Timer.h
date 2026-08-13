//--------------------------------------------------------------------------------------
// File: Timer.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include<Windows.h>
namespace Isatronia::Framework
{
	class Timer
	{
	public:
		// ine seconds
		Timer();
		__int64	totalTime();
		__int64 deltaTime();

		void reset();	//call before msg loop
		void start();	//call when unpaused
		void stop();	// call When paused
		void sign();	// set a Sign and use to calculate delta time.
		void frameBegin();	// call when a frame is begin calculate.
	private:
		__int64 _secondPerCount = 0;
		__int64 mdeltaTime = 0;

		__int64 _baseTime;			// the Time when the Timer been setted up
		__int64 _pausedTime = 0;	// the Time while the Timer is paused
		__int64 _stopTime = 0;		// the last time when Stop() is called.
		__int64 _prevTime = 0;		// the last time when Sign() is called.
		__int64 _timeOfThisFrime = 0; // the time when a frame is begin render.

		bool _stopped = false;
	};
}
