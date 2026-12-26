//--------------------------------------------------------------------------------------
// File: TimingTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <Windows.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../IsatroniaFrame/Isatronia/Framework/Timer.h"
#include "../IsatroniaFrame/Isatronia/Physics/IFPhysics.h"
#include "../IsatroniaFrame/Isatronia/Platform/App.h"
#include "../IsatroniaFrame/Isatronia/Platform/D2DApp.h"
#include "../IsatroniaFrame/Isatronia/Platform/DDApp.h"
#include "../IsatroniaFrame/Isatronia/Platform/FramePacer.h"
#include "../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h"
#include "../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h"
#include "../IsatroniaFrame/Isatronia/Resource/Animation.h"

using Isatronia::Framework::Clock;
using Isatronia::Framework::Duration;
using Isatronia::Framework::ObserverPtr;
using Isatronia::Framework::TimePoint;
using Isatronia::Framework::Timer;
using Isatronia::Physics::AABBManager;
using Isatronia::Physics::IFAABB2D;
using Isatronia::Physics::IFPhysicWorld2D;
using Isatronia::Physics::PhysicsActor2D;
using Isatronia::Physics::PhysicsActor2DManager;
using Isatronia::Physics::PhysicsActorType;
using Isatronia::Rendering::FramePresentStatus;
using Isatronia::Rendering::FrameTimingRecord;
using Isatronia::Resource::Animation;
using Isatronia::Resource::AnimationManager;
using Isatronia::Resource::Image;
using Isatronia::Resource::ImageInfo;
using Isatronia::Resource::ImageManager;
using Isatronia::Resource::RGBAInfo;
using Isatronia::Windows::App;
using Isatronia::Windows::D2DApp;
using Isatronia::Windows::DDApp;
using Isatronia::Windows::FramePacer;

#define TEST_CHECK(condition, message) \
	if ( !(condition) ) \
	{ \
		std::cout << "FAIL: " << message << " (line " << __LINE__ << ")" << std::endl; \
		return false; \
	}

namespace
{
	class CScopeExit
	{
	public:
		explicit CScopeExit(std::function<void()> cleanup)
			: _mCleanup(std::move(cleanup))
		{
		}

		CScopeExit(const CScopeExit&) = delete;
		CScopeExit& operator=(const CScopeExit&) = delete;

		~CScopeExit()
		{
			if ( _mCleanup )
			{
				_mCleanup();
			}
		}

	private:
		std::function<void()> _mCleanup;
	};

	class CTestApp : public App
	{
	public:
		explicit CTestApp(HINSTANCE hInstance)
			: App(hInstance)
		{
		}

	protected:
		void draw(const Timer&) override
		{
		}
	};

	class CTestD2DApp : public D2DApp
	{
	public:
		explicit CTestD2DApp(HINSTANCE hInstance)
			: D2DApp(hInstance)
		{
		}

		void setStopFlagForTest(bool stopped)
		{
			mStopFlag.store(stopped);
		}

	protected:
		void draw(const Timer&) override
		{
		}
	};

	class CTestDDApp : public DDApp
	{
	public:
		explicit CTestDDApp(HINSTANCE hInstance)
			: DDApp(hInstance)
		{
		}

		void initialize() override
		{
			DDApp::initialize();
		}

		void setStopFlagForTest(bool stopped)
		{
			mStopFlag.store(stopped);
		}

	protected:
		void draw(const Timer&) override
		{
		}
	};

	const char* FrameStatusToString(FramePresentStatus _S)
	{
		switch ( _S )
		{
		case FramePresentStatus::NotPresented:
			return "NotPresented";
		case FramePresentStatus::Succeeded:
			return "Succeeded";
		case FramePresentStatus::Failed:
			return "Failed";
		default:
			return "Unknown";
		}
	}

	__int64 ToNanoseconds(TimePoint _TP)
	{
		return std::chrono::duration_cast<std::chrono::nanoseconds>(_TP.time_since_epoch()).count();
	}

	std::string FormatErrorCode(__int32 _ERR)
	{
		std::ostringstream stream;
		stream << "0x" << std::hex << static_cast<unsigned __int32>(_ERR);
		return stream.str();
	}

	unsigned __int64 AbsTickDiff(TimePoint _A, TimePoint _B)
	{
		const __int64 diff = ( _A >= _B ) ? ( _A - _B ).count() : ( _B - _A ).count();
		return static_cast<unsigned __int64>(diff);
	}

	TimePoint ComputeExpectedDeadline(TimePoint epoch, unsigned __int32 targetFps, unsigned __int64 step)
	{
		static_assert(1 == Clock::period::num, "Expected unit numerator steady_clock period.");
		constexpr unsigned __int64 ticksPerSecond = static_cast<unsigned __int64>(Clock::period::den);
		const unsigned __int64 fps = static_cast<unsigned __int64>(targetFps);
		const unsigned __int64 wholeSeconds = step / fps;
		const unsigned __int64 remSteps = step % fps;
		const unsigned __int64 remTicks = ( remSteps * ticksPerSecond + ( fps / 2 ) ) / fps;
		const unsigned __int64 totalTicks = wholeSeconds * ticksPerSecond + remTicks;
		return epoch + Duration(static_cast<Duration::rep>(totalTicks));
	}

	bool NearFloat(float _A, float _B, float _TOL)
	{
		return std::fabs(_A - _B) <= _TOL;
	}

	size_t CreateSyntheticPixelImage(unsigned char red)
	{
		const size_t imageId = ImageManager::alloc();
		ObserverPtr<Image> image = ImageManager::get(imageId);
		ImageInfo info;
		info.setSize(POINT{ 1, 1 });
		info.setColorDepth(32);
		info.setBitCnt(4);
		info.setRGBA(true);
		std::vector<RGBAInfo> pixels;
		pixels.emplace_back(red, static_cast<unsigned char>(0), static_cast<unsigned char>(0), static_cast<unsigned char>(255));
		image->setImage(&info, std::move(pixels));
		image->setLoadState(true);
		return imageId;
	}

	void PrintTimingRecord(const char* backendName, const char* phaseName, const FrameTimingRecord& record)
	{
		std::cout
			<< "BACKEND=" << backendName
			<< " PHASE=" << phaseName
			<< " INDEX=" << record.frameIndex
			<< " STATUS=" << FrameStatusToString(record.status)
			<< " ERROR=" << FormatErrorCode(record.errorCode)
			<< " START_NS=" << ToNanoseconds(record.frameStartTime)
			<< " CALL_START_NS=" << ToNanoseconds(record.presentCallStartTime)
			<< " CALL_END_NS=" << ToNanoseconds(record.presentCallEndTime)
			<< std::endl;
	}

	template <typename TApp>
	bool RunBackendTimingSuite(const char* backendName)
	{
		TApp app(GetModuleHandleW(nullptr));

		// Initial state before any frame presentation attempt.
		const FrameTimingRecord initRec = app.lastFrameTiming();
		TEST_CHECK(0 == initRec.frameIndex, "initial frameIndex should be 0");
		TEST_CHECK(FramePresentStatus::NotPresented == initRec.status, "initial status should be NotPresented");
		TEST_CHECK(0 == initRec.errorCode, "initial errorCode should be 0");

		// Failure path before initialize().
		app.beginFrame();
		app.present();
		app.endFrame();
		const FrameTimingRecord failRec = app.lastFrameTiming();
		PrintTimingRecord(backendName, "init_fail", failRec);
		TEST_CHECK(1 == failRec.frameIndex, "pre-init failure frameIndex should be 1");
		TEST_CHECK(FramePresentStatus::Failed == failRec.status, "pre-init failure status should be Failed");
		TEST_CHECK(0 != failRec.errorCode, "pre-init failure errorCode should be non-zero");
		TEST_CHECK(failRec.frameStartTime <= failRec.presentCallStartTime, "pre-init frameStartTime <= presentCallStartTime");
		TEST_CHECK(failRec.presentCallStartTime <= failRec.presentCallEndTime, "pre-init presentCallStartTime <= presentCallEndTime");

		// Initialize live backend window and rendering resources.
		app.initialize();

		// Success path: frame 1.
		app.beginFrame();
		app.present();
		app.endFrame();
		const FrameTimingRecord rec1 = app.lastFrameTiming();
		PrintTimingRecord(backendName, "frame1", rec1);
		TEST_CHECK(FramePresentStatus::Succeeded == rec1.status, "frame1 status should be Succeeded");
		TEST_CHECK(0 == rec1.errorCode, "frame1 errorCode should be 0");
		TEST_CHECK(failRec.frameIndex + 1 == rec1.frameIndex, "frame1 index should increment by 1");
		TEST_CHECK(failRec.presentCallEndTime <= rec1.frameStartTime, "frame1 should start after init_fail end");
		TEST_CHECK(rec1.frameStartTime <= rec1.presentCallStartTime, "frame1 frameStartTime <= presentCallStartTime");
		TEST_CHECK(rec1.presentCallStartTime <= rec1.presentCallEndTime, "frame1 presentCallStartTime <= presentCallEndTime");

		// Success path: frame 2.
		app.beginFrame();
		app.present();
		app.endFrame();
		const FrameTimingRecord rec2 = app.lastFrameTiming();
		PrintTimingRecord(backendName, "frame2", rec2);
		TEST_CHECK(FramePresentStatus::Succeeded == rec2.status, "frame2 status should be Succeeded");
		TEST_CHECK(0 == rec2.errorCode, "frame2 errorCode should be 0");
		TEST_CHECK(rec1.frameIndex + 1 == rec2.frameIndex, "frame2 index should increment by 1");
		TEST_CHECK(rec1.presentCallEndTime <= rec2.frameStartTime, "frame2 should start after frame1 end");
		TEST_CHECK(rec2.frameStartTime <= rec2.presentCallStartTime, "frame2 frameStartTime <= presentCallStartTime");
		TEST_CHECK(rec2.presentCallStartTime <= rec2.presentCallEndTime, "frame2 presentCallStartTime <= presentCallEndTime");

		// Stopped-flag abort regression check (must not double-increment on DDApp locked abort).
		app.setStopFlagForTest(true);
		app.beginFrame();
		app.present();
		app.endFrame();
		const FrameTimingRecord stopRec = app.lastFrameTiming();
		PrintTimingRecord(backendName, "stopped_fail", stopRec);
		TEST_CHECK(rec2.frameIndex + 1 == stopRec.frameIndex, "stopped_fail index should increment by exactly 1");
		TEST_CHECK(FramePresentStatus::Failed == stopRec.status, "stopped_fail status should be Failed");
		TEST_CHECK(0 != stopRec.errorCode, "stopped_fail errorCode should be non-zero");
		TEST_CHECK(rec2.presentCallEndTime <= stopRec.frameStartTime, "stopped_fail should start after frame2 end");
		TEST_CHECK(stopRec.frameStartTime <= stopRec.presentCallStartTime, "stopped_fail frameStartTime <= presentCallStartTime");
		TEST_CHECK(stopRec.presentCallStartTime <= stopRec.presentCallEndTime, "stopped_fail presentCallStartTime <= presentCallEndTime");
		return true;
	}
}

bool TestTimer()
{
	const TimePoint t0 = TimePoint(std::chrono::seconds(100));
	Timer timer(t0);

	// Initial state.
	TEST_CHECK(false == timer.isStopped(), "timer should start running");
	TEST_CHECK(Duration::zero() == timer.totalTime(t0), "initial totalTime should be zero");
	TEST_CHECK(Duration::zero() == timer.deltaTime(t0), "initial deltaTime should be zero");
	TEST_CHECK(Duration::zero() == timer.pausedTime(t0), "initial pausedTime should be zero");

	// Synthetic query before base time clamps safely to zero.
	TEST_CHECK(Duration::zero() == timer.totalTime(t0 - std::chrono::milliseconds(25)), "totalTime before base clamps to zero");
	TEST_CHECK(Duration::zero() == timer.deltaTime(t0 - std::chrono::milliseconds(25)), "deltaTime before prev clamps to zero");
	TEST_CHECK(Duration::zero() == timer.pausedTime(t0 - std::chrono::milliseconds(25)), "pausedTime while running should be zero");

	// Non-mutating reads across increasing TimePoints.
	TEST_CHECK(std::chrono::milliseconds(100) == timer.totalTime(t0 + std::chrono::milliseconds(100)), "totalTime read at +100ms");
	TEST_CHECK(std::chrono::milliseconds(100) == timer.deltaTime(t0 + std::chrono::milliseconds(100)), "deltaTime read at +100ms");
	TEST_CHECK(std::chrono::milliseconds(250) == timer.totalTime(t0 + std::chrono::milliseconds(250)), "totalTime read at +250ms");
	TEST_CHECK(std::chrono::milliseconds(250) == timer.deltaTime(t0 + std::chrono::milliseconds(250)), "deltaTime read at +250ms should not have mutated origin");

	// sign(t) resets delta origin without altering totalTime.
	timer.sign(t0 + std::chrono::milliseconds(200));
	TEST_CHECK(std::chrono::milliseconds(300) == timer.totalTime(t0 + std::chrono::milliseconds(300)), "totalTime unchanged by sign()");
	TEST_CHECK(std::chrono::milliseconds(100) == timer.deltaTime(t0 + std::chrono::milliseconds(300)), "deltaTime measured from sign()");

	// Idempotent stop(t) and pause subtraction.
	const TimePoint tStop1 = t0 + std::chrono::milliseconds(400);
	timer.stop(tStop1);
	TEST_CHECK(true == timer.isStopped(), "timer should be stopped after stop()");
	timer.stop(tStop1 + std::chrono::milliseconds(150));
	TEST_CHECK(std::chrono::milliseconds(400) == timer.totalTime(tStop1 + std::chrono::milliseconds(500)), "totalTime frozen at first stop timestamp");
	TEST_CHECK(std::chrono::milliseconds(200) == timer.deltaTime(tStop1 + std::chrono::milliseconds(500)), "deltaTime frozen at first stop timestamp");
	TEST_CHECK(std::chrono::milliseconds(500) == timer.pausedTime(tStop1 + std::chrono::milliseconds(500)), "pausedTime reports ongoing pause while stopped");

	// Idempotent start(t).
	const TimePoint tResume1 = tStop1 + std::chrono::milliseconds(600);
	timer.start(tResume1);
	TEST_CHECK(false == timer.isStopped(), "timer should be running after start()");
	timer.start(tResume1 + std::chrono::milliseconds(200));
	TEST_CHECK(std::chrono::milliseconds(600) == timer.pausedTime(tResume1 + std::chrono::milliseconds(300)), "pausedTime unchanged by duplicate start()");
	TEST_CHECK(std::chrono::milliseconds(500) == timer.totalTime(tResume1 + std::chrono::milliseconds(100)), "totalTime excludes first pause");
	TEST_CHECK(std::chrono::milliseconds(300) == timer.deltaTime(tResume1 + std::chrono::milliseconds(100)), "deltaTime excludes first pause");

	// Multiple stop/start cycles.
	const TimePoint tStop2 = tResume1 + std::chrono::milliseconds(200);
	timer.stop(tStop2);
	const TimePoint tResume2 = tStop2 + std::chrono::milliseconds(400);
	TEST_CHECK(std::chrono::milliseconds(1000) == timer.pausedTime(tResume2), "pausedTime accumulates across stop cycles while stopped");
	timer.start(tResume2);
	TEST_CHECK(std::chrono::milliseconds(1000) == timer.pausedTime(tResume2 + std::chrono::milliseconds(50)), "pausedTime retains cumulative total after resume");
	TEST_CHECK(std::chrono::milliseconds(650) == timer.totalTime(tResume2 + std::chrono::milliseconds(50)), "totalTime excludes both pauses");
	TEST_CHECK(std::chrono::milliseconds(450) == timer.deltaTime(tResume2 + std::chrono::milliseconds(50)), "deltaTime excludes both pauses");

	// Critical pause boundary: stop(t1) -> sign(t2) -> deltaTime(t3) == 0 -> start(t3) -> deltaTime(t4) == (t4 - t3).
	Timer boundaryTimer(t0);
	const TimePoint t1 = t0 + std::chrono::milliseconds(300);
	const TimePoint t2 = t0 + std::chrono::milliseconds(500);
	const TimePoint t3 = t0 + std::chrono::milliseconds(900);
	const TimePoint t4 = t0 + std::chrono::milliseconds(950);
	boundaryTimer.stop(t1);
	boundaryTimer.sign(t2);
	TEST_CHECK(Duration::zero() == boundaryTimer.deltaTime(t3), "deltaTime after sign while stopped must be zero");
	boundaryTimer.start(t3);
	TEST_CHECK(( t4 - t3 ) == boundaryTimer.deltaTime(t4), "deltaTime after start must equal (t4 - t3)");
	TEST_CHECK(( ( t1 - t0 ) + ( t4 - t3 ) ) == boundaryTimer.totalTime(t4), "totalTime after boundary resume must equal (t1 - t0) + (t4 - t3)");

	// frameBegin(t) / frameBeginTime().
	const TimePoint tFrame = t0 + std::chrono::milliseconds(1234);
	timer.frameBegin(tFrame);
	TEST_CHECK(tFrame == timer.frameBeginTime(), "frameBeginTime should return last frameBegin timestamp");

	// reset(t) clears stopped state, paused durations, and re-anchors all origins.
	const TimePoint tReset = t0 + std::chrono::seconds(10);
	timer.stop(tReset - std::chrono::milliseconds(50));
	timer.reset(tReset);
	TEST_CHECK(false == timer.isStopped(), "reset should clear stopped state");
	TEST_CHECK(Duration::zero() == timer.pausedTime(tReset + std::chrono::milliseconds(100)), "reset should clear pausedTime");
	TEST_CHECK(Duration::zero() == timer.totalTime(tReset), "reset should re-anchor baseTime");
	TEST_CHECK(Duration::zero() == timer.deltaTime(tReset), "reset should re-anchor prevTime");
	TEST_CHECK(tReset == timer.frameBeginTime(), "reset should re-anchor frameBeginTime");
	TEST_CHECK(std::chrono::milliseconds(75) == timer.totalTime(tReset + std::chrono::milliseconds(75)), "post-reset totalTime advances cleanly");
	TEST_CHECK(std::chrono::milliseconds(75) == timer.deltaTime(tReset + std::chrono::milliseconds(75)), "post-reset deltaTime advances cleanly");

	return true;
}

bool TestAnimation()
{
	ImageManager::initialize();
	AnimationManager::initialize();
	CScopeExit cleanup([] ()
	{
		AnimationManager::finalize();
		ImageManager::finalize();
	});

	std::vector<size_t> clip;
	clip.push_back(CreateSyntheticPixelImage(10));
	clip.push_back(CreateSyntheticPixelImage(20));
	clip.push_back(CreateSyntheticPixelImage(30));

	const size_t animId = AnimationManager::alloc();
	ObserverPtr<Animation> anim = AnimationManager::get(animId);
	TEST_CHECK(anim.isValid(), "allocated animation should be valid");

	anim->setClip(std::move(clip));
	anim->setFrameRate(10);
	TEST_CHECK(std::chrono::milliseconds(100) == anim->getFrameDuration(), "10 FPS should yield 100ms frame duration");
	TEST_CHECK(NearFloat(anim->getFrameRate(), 10.0f, 1e-4f), "getFrameRate should report ~10.0f");

	const TimePoint t0 = TimePoint(std::chrono::seconds(200));
	anim->resetPlayback(t0);
	TEST_CHECK(10 == (*anim->getCurrentImage(t0))[0].r, "resetPlayback should select frame 0 (red 10)");
	TEST_CHECK(10 == (*anim->getCurrentImage(t0 + std::chrono::milliseconds(99)))[0].r, "+99ms should remain on frame 0 (red 10)");
	TEST_CHECK(20 == (*anim->getCurrentImage(t0 + std::chrono::milliseconds(100)))[0].r, "+1ms (100ms total) should advance to frame 1 (red 20)");
	TEST_CHECK(10 == (*anim->getCurrentImage(t0 + std::chrono::milliseconds(350)))[0].r, "+250ms should wrap to frame 0 (red 10) with 50ms remainder");
	TEST_CHECK(20 == (*anim->getCurrentImage(t0 + std::chrono::milliseconds(400)))[0].r, "+50ms should advance to frame 1 (red 20), proving remainder preserved");

	// Sub-millisecond duration precision (no 1ms floor).
	anim->setFrameRate(2000);
	TEST_CHECK(std::chrono::microseconds(500) == anim->getFrameDuration(), "2000 FPS should yield 500us (500000ns) frame duration");

	// Validation of non-positive rate and duration.
	bool threw = false;
	try
	{
		anim->setFrameRate(0);
	}
	catch ( const std::invalid_argument& )
	{
		threw = true;
	}
	TEST_CHECK(threw, "setFrameRate(0) should throw std::invalid_argument");

	threw = false;
	try
	{
		anim->setFrameDuration(Duration::zero());
	}
	catch ( const std::invalid_argument& )
	{
		threw = true;
	}
	TEST_CHECK(threw, "setFrameDuration(0) should throw std::invalid_argument");

	threw = false;
	try
	{
		anim->setFrameDuration(Duration(-1));
	}
	catch ( const std::invalid_argument& )
	{
		threw = true;
	}
	TEST_CHECK(threw, "setFrameDuration(-1) should throw std::invalid_argument");

	return true;
}

bool TestPhysics()
{
	IFPhysicWorld2D world;
	world.initialize();
	CScopeExit cleanup([&world] ()
	{
		world.clear();
		PhysicsActor2DManager::finalize();
		AABBManager::finalize();
	});

	world.setWorldSize(IFAABB2D(0.0f, 0.0f, 1000.0f, 1000.0f));
	world.setGravity({ 0.0f, 9.8f });

	const size_t actorId = PhysicsActor2DManager::alloc();
	ObserverPtr<PhysicsActor2D> actor = PhysicsActor2DManager::get(actorId);
	TEST_CHECK(actor.isValid(), "allocated PhysicsActor2D should be valid");

	actor->setType(PhysicsActorType::Dynamic);
	actor->setMass(2.0f);
	IFAABB2D initialHitbox(10.0f, 10.0f, 20.0f, 20.0f);
	actor->setHitBox(initialHitbox);
	world.registActor(actor);
	world.initializeDetectors();

	const TimePoint t0 = TimePoint(std::chrono::seconds(300));
	world.resetTimer(t0);
	world.signTimer(t0);

	// Tick 1: +500ms -> velocity (0, 4.9), hitbox Y shifted by +4.9.
	world.PhysicsTick(t0 + std::chrono::milliseconds(500));
	TEST_CHECK(NearFloat(actor->getVielocity().x, 0.0f, 1e-4f), "tick1 vx should be 0.0f");
	TEST_CHECK(NearFloat(actor->getVielocity().y, 4.9f, 1e-4f), "tick1 vy should be 4.9f");
	TEST_CHECK(NearFloat(actor->getHitBox().mUpperBound, 14.9f, 1e-4f), "tick1 upperBound should shift by 4.9f");
	TEST_CHECK(NearFloat(actor->getHitBox().mLowerBound, 24.9f, 1e-4f), "tick1 lowerBound should shift by 4.9f");

	// Tick 2: +1000ms (dt = 500ms) -> velocity (0, 9.8).
	world.PhysicsTick(t0 + std::chrono::milliseconds(1000));
	TEST_CHECK(NearFloat(actor->getVielocity().x, 0.0f, 1e-4f), "tick2 vx should be 0.0f");
	TEST_CHECK(NearFloat(actor->getVielocity().y, 9.8f, 1e-4f), "tick2 vy should be 9.8f");

	// Tick 3: +1000ms + 16,666,667ns -> sub-millisecond precision preserved.
	const float prevVy = actor->getVielocity().y;
	world.PhysicsTick(t0 + std::chrono::milliseconds(1000) + std::chrono::nanoseconds(16666667));
	const float deltaVy = actor->getVielocity().y - prevVy;
	const float expectedDeltaVy = 9.8f * 0.016666667f;
	TEST_CHECK(NearFloat(deltaVy, expectedDeltaVy, 1e-4f), "tick3 deltaVy should preserve sub-millisecond precision");

	return true;
}

bool TestFramePacer()
{
	const TimePoint t0 = TimePoint(std::chrono::seconds(400));
	const unsigned __int32 targetRates[3] = { 60, 144, 240 };

	for ( size_t rateIndex = 0; rateIndex < 3; ++rateIndex )
	{
		const unsigned __int32 fps = targetRates[rateIndex];
		FramePacer pacer(fps);
		pacer.reset(t0);
		TEST_CHECK(fps == pacer.targetFrameRate(), "targetFrameRate should match constructor argument");

		TimePoint lastConsumedDeadline = t0;
		for ( unsigned __int64 step = 1; step <= static_cast<unsigned __int64>(fps); ++step )
		{
			const TimePoint expected = ComputeExpectedDeadline(t0, fps, step);
			const TimePoint actual = pacer.nextDeadline();
			TEST_CHECK(1 >= AbsTickDiff(actual, expected), "frame deadline should stay within 1 clock tick of exact target");
			TEST_CHECK(false == pacer.tryConsumeFrame(actual - Duration(1)), "should not consume frame 1 tick before deadline");
			TEST_CHECK(true == pacer.tryConsumeFrame(actual), "should consume frame at deadline");
			TEST_CHECK(false == pacer.tryConsumeFrame(actual), "should not double-consume frame at same timestamp");
			lastConsumedDeadline = actual;
		}

		const unsigned __int64 oneSecondTickError = AbsTickDiff(lastConsumedDeadline, t0 + std::chrono::seconds(1));
		std::cout << "PACER_1S fps=" << fps << " tick_error=" << oneSecondTickError << std::endl;
		TEST_CHECK(1 >= oneSecondTickError, "fps-th frame deadline should land within 1 clock tick of t0 + 1s");
		TEST_CHECK(0 == pacer.overrunCount(), "exact pacing should record zero overruns");
	}

	// Single-frame overrun boundary: re-anchor without catch-up burst.
	{
		FramePacer pacer(60);
		pacer.reset(t0);
		const TimePoint frame1Deadline = pacer.nextDeadline();
		TEST_CHECK(true == pacer.tryConsumeFrame(frame1Deadline), "overrun test frame 1 should consume normally");

		const TimePoint overrunTime = t0 + std::chrono::milliseconds(250);
		TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "overrun frame should consume once");
		TEST_CHECK(1 == pacer.overrunCount(), "overrunCount should increment to 1");
		TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "overrun must not trigger immediate catch-up burst");

		const TimePoint expectedReanchored = ComputeExpectedDeadline(overrunTime, 60, 1);
		TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedReanchored), "overrun nextDeadline should re-anchor to overrunTime + 1/60s");

		TimePoint lastDeadline = overrunTime;
		for ( unsigned __int64 step = 1; step <= 60; ++step )
		{
			const TimePoint deadline = pacer.nextDeadline();
			TEST_CHECK(true == pacer.tryConsumeFrame(deadline), "post-overrun pacing should consume cleanly");
			lastDeadline = deadline;
		}
		TEST_CHECK(1 >= AbsTickDiff(lastDeadline, overrunTime + std::chrono::seconds(1)), "60th post-overrun frame should land within 1 tick of overrunTime + 1s");
	}

	// Pause/resume boundary: idempotent calls and no replay of paused frames.
	{
		FramePacer pacer(60);
		pacer.reset(t0);
		const TimePoint tPause = t0 + std::chrono::milliseconds(100);
		pacer.pause(tPause);
		TEST_CHECK(true == pacer.isPaused(), "pacer should be paused after pause()");
		pacer.pause(tPause + std::chrono::seconds(1));
		TEST_CHECK(true == pacer.isPaused(), "duplicate pause() should keep pacer paused");

		const TimePoint tResume = tPause + std::chrono::seconds(5);
		TEST_CHECK(false == pacer.tryConsumeFrame(tResume), "paused pacer must never consume frames");

		pacer.resume(tResume);
		TEST_CHECK(false == pacer.isPaused(), "pacer should be running after resume()");
		TEST_CHECK(false == pacer.tryConsumeFrame(tResume), "resume must not replay paused frames");

		const TimePoint expectedAfterResume = ComputeExpectedDeadline(tResume, 60, 1);
		TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedAfterResume), "resume nextDeadline should be tResume + 1/60s");

		pacer.resume(tResume + std::chrono::milliseconds(200));
		TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedAfterResume), "duplicate resume() must not shift deadline");
	}

	// Invalid frame rate throws std::invalid_argument.
	bool threw = false;
	try
	{
		FramePacer invalidPacer(0);
		(void)invalidPacer;
	}
	catch ( const std::invalid_argument& )
	{
		threw = true;
	}
	TEST_CHECK(threw, "FramePacer(0) should throw std::invalid_argument");

	threw = false;
	try
	{
		FramePacer validPacer(60);
		validPacer.setTargetFrameRate(0);
	}
	catch ( const std::invalid_argument& )
	{
		threw = true;
	}
	TEST_CHECK(threw, "setTargetFrameRate(0) should throw std::invalid_argument");

	// App frame-rate wrapper API check (no window creation needed).
	{
		CTestApp app(GetModuleHandleW(nullptr));
		TEST_CHECK(60 == app.getFrameRate(), "App default frame rate should be 60");
		TEST_CHECK(60 == app.getFramePacer().targetFrameRate(), "App default FramePacer target should be 60");

		app.setFrameRate(144);
		TEST_CHECK(144 == app.getFrameRate(), "App frame rate should update to 144");
		TEST_CHECK(144 == app.getFramePacer().targetFrameRate(), "App FramePacer target should update to 144");

		app.setFrameRate(240);
		TEST_CHECK(240 == app.getFrameRate(), "App frame rate should update to 240");
		TEST_CHECK(240 == app.getFramePacer().targetFrameRate(), "App FramePacer target should update to 240");

		threw = false;
		try
		{
			app.setFrameRate(0);
		}
		catch ( const std::invalid_argument& )
		{
			threw = true;
		}
		TEST_CHECK(threw, "App::setFrameRate(0) should throw std::invalid_argument");
	}

	return true;
}

bool TestBackendFrameTiming()
{
	if ( !RunBackendTimingSuite<CTestD2DApp>("D2D") )
	{
		return false;
	}
	if ( !RunBackendTimingSuite<CTestDDApp>("DDraw") )
	{
		return false;
	}
	return true;
}

int main()
{
	try
	{
		bool passed = true;
		passed = TestTimer() && passed;
		passed = TestAnimation() && passed;
		passed = TestPhysics() && passed;
		passed = TestFramePacer() && passed;
		passed = TestBackendFrameTiming() && passed;
		std::cout << ( passed ? "All timing tests passed." : "Timing tests failed." ) << std::endl;
		return passed ? 0 : 1;
	}
	catch ( const std::exception& exception )
	{
		std::cout << "FATAL: " << exception.what() << std::endl;
		return 2;
	}
	catch ( ... )
	{
		std::cout << "FATAL: unknown exception" << std::endl;
		return 2;
	}
}
