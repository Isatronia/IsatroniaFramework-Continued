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
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../IsatroniaFrame/Isatronia/Framework/Timer.h"
#include "../IsatroniaFrame/Isatronia/Physics/IFPhysics.h"
#include "../IsatroniaFrame/Isatronia/Platform/App.h"
#include "../IsatroniaFrame/Isatronia/Platform/D3D12App.h"
#include "../IsatroniaFrame/Isatronia/Platform/DDApp.h"
#include "../IsatroniaFrame/Isatronia/Platform/FramePacer.h"
#include "../IsatroniaFrame/Isatronia/Rendering/IRenderingContext.h"
#include "../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h"
#include "../IsatroniaFrame/Isatronia/Resource/Animation.h"
#include "../IsatroniaFrame/Isatronia/Sprite/AseSpriteLoader.h"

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
using Isatronia::Rendering::ReadbackImage;
using Isatronia::Rendering::RenderCommand2D;
using Isatronia::Rendering::ScaleMode;
using Isatronia::Resource::Animation;
using Isatronia::Resource::AnimationManager;
using Isatronia::Resource::Image;
using Isatronia::Resource::ImageInfo;
using Isatronia::Resource::ImageManager;
using Isatronia::Resource::RGBAInfo;
using Isatronia::Sprite::AseSpriteLoader;
using Isatronia::Sprite::SpriteLoadResult;
using Isatronia::Windows::App;
using Isatronia::Windows::D3D12App;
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

	class CTestD3D12App : public D3D12App
	{
	public:
		explicit CTestD3D12App(HINSTANCE hInstance)
			: D3D12App(hInstance)
		{
			mClientWidth = 160;
			mClientHeight = 120;
		}

		void reinitializeForTest()
		{
			if (nullptr != mhMainWnd && IsWindow(mhMainWnd))
			{
				mDestroying = true;
				DestroyWindow(mhMainWnd);
				mhMainWnd = nullptr;
				mDestroying = false;
			}
			else
			{
				mhMainWnd = nullptr;
			}
			initialize();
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

		size_t pendingCommandCountForTest() const
		{
			return mRenderingTargets.size();
		}

		size_t pendingDebugTextCountForTest() const
		{
			return mDebugTexts.size();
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

	unsigned __int64 FindFirstStepAfter(TimePoint epoch, unsigned __int32 targetFps, TimePoint now)
	{
		if (now < epoch)
		{
			return 1;
		}
		static_assert(1 == Clock::period::num, "Expected unit numerator steady_clock period.");
		constexpr unsigned __int64 ticksPerSecond = static_cast<unsigned __int64>(Clock::period::den);
		const unsigned __int64 fps = static_cast<unsigned __int64>(targetFps);
		const unsigned __int64 elapsedTicks = static_cast<unsigned __int64>((now - epoch).count());
		const unsigned __int64 wholeSeconds = elapsedTicks / ticksPerSecond;
		const unsigned __int64 remTicks = elapsedTicks % ticksPerSecond;
		unsigned __int64 step = wholeSeconds * fps + (remTicks * fps) / ticksPerSecond;
		if (0 == step)
		{
			step = 1;
		}
		while (ComputeExpectedDeadline(epoch, targetFps, step) <= now)
		{
			++step;
		}
		while (1 < step && ComputeExpectedDeadline(epoch, targetFps, step - 1) > now)
		{
			--step;
		}
		return step;
	}

	bool NearFloat(float _A, float _B, float _TOL)
	{
		return std::fabs(_A - _B) <= _TOL;
	}

	size_t CreateSyntheticRgbaImage(
		unsigned char red,
		unsigned char green,
		unsigned char blue,
		unsigned char alpha,
		__int32 width = 1,
		__int32 height = 1)
	{
		const size_t imageId = ImageManager::alloc();
		ObserverPtr<Image> image = ImageManager::get(imageId);
		ImageInfo info;
		info.setSize(POINT{ width, height });
		info.setColorDepth(32);
		info.setBitCnt(4);
		info.setRGBA(true);
		const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
		std::vector<RGBAInfo> pixels;
		pixels.reserve(pixelCount);
		for (size_t pixelIndex = 0; pixelIndex < pixelCount; ++pixelIndex)
		{
			pixels.emplace_back(red, green, blue, alpha);
		}
		image->setImage(&info, std::move(pixels));
		image->setLoadState(true);
		return imageId;
	}

	size_t CreateSyntheticPixelImage(unsigned char red, __int32 width = 1, __int32 height = 1)
	{
		return CreateSyntheticRgbaImage(red, 0, 0, 255, width, height);
	}

	bool ReadbackPixelEquals(
		const ReadbackImage& img,
		unsigned __int32 x,
		unsigned __int32 y,
		unsigned __int8 r,
		unsigned __int8 g,
		unsigned __int8 b,
		unsigned __int8 a)
	{
		if (x >= img.width || y >= img.height)
		{
			return false;
		}
		const size_t offset = (static_cast<size_t>(y) * static_cast<size_t>(img.width) + static_cast<size_t>(x)) * 4u;
		if (offset + 3u >= img.rgbaPixels.size())
		{
			return false;
		}
		return r == img.rgbaPixels[offset + 0]
			&& g == img.rgbaPixels[offset + 1]
			&& b == img.rgbaPixels[offset + 2]
			&& a == img.rgbaPixels[offset + 3];
	}

	bool ReadbackRectAllBlack(
		const ReadbackImage& img,
		unsigned __int32 x0,
		unsigned __int32 y0,
		unsigned __int32 x1,
		unsigned __int32 y1)
	{
		if (x0 >= x1 || y0 >= y1 || x1 > img.width || y1 > img.height)
		{
			return false;
		}
		for (unsigned __int32 y = y0; y < y1; ++y)
		{
			for (unsigned __int32 x = x0; x < x1; ++x)
			{
				if (!ReadbackPixelEquals(img, x, y, 0, 0, 0, 255))
				{
					return false;
				}
			}
		}
		return true;
	}

	template <typename TValue>
	void AppendLittleEndian(std::vector<unsigned char>& buffer, TValue value)
	{
		const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&value);
		buffer.insert(buffer.end(), bytes, bytes + sizeof(TValue));
	}

	void WriteLittleEndian(std::vector<unsigned char>& buffer, size_t offset, unsigned __int32 value)
	{
		buffer[offset + 0] = static_cast<unsigned char>(value & 0xFFU);
		buffer[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFFU);
		buffer[offset + 2] = static_cast<unsigned char>((value >> 16) & 0xFFU);
		buffer[offset + 3] = static_cast<unsigned char>((value >> 24) & 0xFFU);
	}

	void WriteLittleEndian16(std::vector<unsigned char>& buffer, size_t offset, unsigned __int16 value)
	{
		buffer[offset + 0] = static_cast<unsigned char>(value & 0xFFU);
		buffer[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFFU);
	}

	bool WriteMinimalAseFile(const std::filesystem::path& filePath, unsigned __int16 durationMs)
	{
		// Minimal valid 32-bit 1x1 RGBA Aseprite file: 128-byte header + 16-byte frame + layer chunk + raw cel chunk.
		std::vector<unsigned char> data(128, 0);
		WriteLittleEndian16(data, 4, 0xA5E0U);  // file magic
		WriteLittleEndian16(data, 6, 1U);       // frame count
		WriteLittleEndian16(data, 8, 1U);       // width
		WriteLittleEndian16(data, 10, 1U);      // height
		WriteLittleEndian16(data, 12, 32U);     // color depth (32-bit RGBA)

		const size_t frameStart = data.size();
		data.resize(frameStart + 16, 0);
		WriteLittleEndian16(data, frameStart + 4, 0xF1FAU);  // frame magic
		WriteLittleEndian16(data, frameStart + 6, 2U);       // chunk count (layer + raw cel)
		WriteLittleEndian16(data, frameStart + 8, durationMs);

		// Layer chunk (0x2004): 6-byte header + 18-byte payload = 24 bytes.
		const size_t layerStart = data.size();
		AppendLittleEndian<unsigned __int32>(data, 24U);
		AppendLittleEndian<unsigned __int16>(data, 0x2004U);
		AppendLittleEndian<unsigned __int16>(data, 0x0001U);  // visible
		AppendLittleEndian<unsigned __int16>(data, 0U);       // normal layer type
		AppendLittleEndian<unsigned __int16>(data, 0U);       // child level
		AppendLittleEndian<unsigned __int16>(data, 0U);       // default width
		AppendLittleEndian<unsigned __int16>(data, 0U);       // default height
		AppendLittleEndian<unsigned __int16>(data, 0U);       // normal blend mode
		AppendLittleEndian<unsigned char>(data, 255U);        // opacity
		data.push_back(0U);
		data.push_back(0U);
		data.push_back(0U);
		AppendLittleEndian<unsigned __int16>(data, 0U);       // empty layer name
		if (24 != data.size() - layerStart)
		{
			return false;
		}

		// Raw cel chunk (0x2005, celType=0): 6-byte header + 16-byte cel fields + 4-byte w/h + 4-byte RGBA = 30 bytes.
		// Matches AseLoader::parseCelChunk: u16 layer, i16 x, i16 y, u8 opacity, u8 type, u8 z, +7 reserved, u16 w, u16 h.
		const size_t celStart = data.size();
		AppendLittleEndian<unsigned __int32>(data, 30U);
		AppendLittleEndian<unsigned __int16>(data, 0x2005U);
		AppendLittleEndian<unsigned __int16>(data, 0U);     // layer index
		AppendLittleEndian<__int16>(data, 0);               // x
		AppendLittleEndian<__int16>(data, 0);               // y
		AppendLittleEndian<unsigned char>(data, 255U);      // opacity
		AppendLittleEndian<unsigned char>(data, 0U);        // celType = raw uncompressed
		AppendLittleEndian<unsigned char>(data, 0U);        // z-index
		data.insert(data.end(), 7, 0U);                     // reserved bytes skipped by AseLoader
		AppendLittleEndian<unsigned __int16>(data, 1U);     // cel width
		AppendLittleEndian<unsigned __int16>(data, 1U);     // cel height
		data.push_back(255U);                               // R
		data.push_back(128U);                               // G
		data.push_back(64U);                                // B
		data.push_back(255U);                               // A
		if (30 != data.size() - celStart)
		{
			return false;
		}

		const unsigned __int32 frameSize = static_cast<unsigned __int32>(data.size() - frameStart);
		const unsigned __int32 fileSize = static_cast<unsigned __int32>(data.size());
		WriteLittleEndian(data, frameStart, frameSize);
		WriteLittleEndian(data, 0, fileSize);

		std::ofstream output(filePath, std::ios::binary);
		if (!output)
		{
			return false;
		}
		output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
		return output.good();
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
		ImageManager::initialize();
		CScopeExit imageCleanup([] ()
		{
			ImageManager::finalize();
		});

		TApp app(GetModuleHandleW(nullptr));

		// Initial state before any frame presentation attempt.
		const FrameTimingRecord initRec = app.lastFrameTiming();
		TEST_CHECK(0 == initRec.frameIndex, "initial frameIndex should be 0");
		TEST_CHECK(FramePresentStatus::NotPresented == initRec.status, "initial status should be NotPresented");
		TEST_CHECK(0 == initRec.errorCode, "initial errorCode should be 0");

		// Pre-init failure discard path: queued commands and debug text must be cleared.
		const size_t preInitId = CreateSyntheticPixelImage(11, 4, 4);
		ObserverPtr<Image> preInitImage = ImageManager::get(preInitId);
		TEST_CHECK(preInitImage.isValid(), "pre-init synthetic image should be valid");

		app.beginFrame();
		app.submit(RenderCommand2D{ preInitImage, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
		app.drawDebugText(0, 0, L"pre-init stale");
		app.present();
		app.endFrame();
		const FrameTimingRecord failRec = app.lastFrameTiming();
		PrintTimingRecord(backendName, "init_fail", failRec);
		TEST_CHECK(1 == failRec.frameIndex, "pre-init failure frameIndex should be 1");
		TEST_CHECK(FramePresentStatus::Failed == failRec.status, "pre-init failure status should be Failed");
		TEST_CHECK(0 != failRec.errorCode, "pre-init failure errorCode should be non-zero");
		TEST_CHECK(0 == app.pendingCommandCountForTest(), "pre-init failure must discard pending commands");
		TEST_CHECK(0 == app.pendingDebugTextCountForTest(), "pre-init failure must discard pending debug texts");
		TEST_CHECK(failRec.frameStartTime <= failRec.presentCallStartTime, "pre-init frameStartTime <= presentCallStartTime");
		TEST_CHECK(failRec.presentCallStartTime <= failRec.presentCallEndTime, "pre-init presentCallStartTime <= presentCallEndTime");
		ImageManager::release(preInitId);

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

		// P1-01 lifecycle test: failed present discards Image A and stale debug text before Image A is released.
		const size_t idA = CreateSyntheticPixelImage(100, 4, 4);
		const size_t idB = CreateSyntheticPixelImage(200, 4, 4);
		TEST_CHECK(idA != idB, "synthetic Image A and Image B must have distinct IDs");
		ObserverPtr<Image> imageA = ImageManager::get(idA);
		ObserverPtr<Image> imageB = ImageManager::get(idB);
		TEST_CHECK(imageA.isValid() && imageB.isValid(), "Image A and Image B should be valid");

		app.setStopFlagForTest(true);
		app.beginFrame();
		app.submit(RenderCommand2D{ imageA, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
		app.drawDebugText(0, 0, L"stale-a");
		app.present();
		app.endFrame();
		const FrameTimingRecord discardRec = app.lastFrameTiming();
		PrintTimingRecord(backendName, "discard_a_fail", discardRec);
		TEST_CHECK(FramePresentStatus::Failed == discardRec.status, "discard_a_fail status should be Failed");
		TEST_CHECK(0 == app.pendingCommandCountForTest(), "discard_a_fail must discard Image A command");
		TEST_CHECK(0 == app.pendingDebugTextCountForTest(), "discard_a_fail must discard stale debug text");

		ImageManager::release(idA);

		app.setStopFlagForTest(false);
		app.beginFrame();
		app.submit(RenderCommand2D{ imageB, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
		app.present();
		app.endFrame();
		const FrameTimingRecord recoverRec = app.lastFrameTiming();
		PrintTimingRecord(backendName, "recover_b", recoverRec);
		TEST_CHECK(FramePresentStatus::Succeeded == recoverRec.status, "recover_b status should be Succeeded");
		TEST_CHECK(0 == app.pendingCommandCountForTest(), "recover_b must consume Image B command");
		TEST_CHECK(0 == app.pendingDebugTextCountForTest(), "recover_b must have zero pending debug texts");

		// Null ObserverPtr<Image> guard (mIsValid == true with ptr == nullptr).
		const ObserverPtr<Image> nullObserver = ObserverPtr<Image>(std::shared_ptr<Image>());
		app.beginFrame();
		app.submit(RenderCommand2D{ nullObserver, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
		app.present();
		app.endFrame();
		const FrameTimingRecord nullGuardRec = app.lastFrameTiming();
		PrintTimingRecord(backendName, "null_guard", nullGuardRec);
		TEST_CHECK(FramePresentStatus::Succeeded == nullGuardRec.status, "null_guard status should be Succeeded");
		TEST_CHECK(0 == app.pendingCommandCountForTest(), "null_guard must drain null command");
		TEST_CHECK(0 == app.pendingDebugTextCountForTest(), "null_guard must leave zero debug texts");
		return true;
	}

	bool RunD3D12TimingSuite()
	{
		ImageManager::initialize();
		CScopeExit imageCleanup([] ()
		{
			ImageManager::finalize();
		});

		CTestD3D12App app(GetModuleHandleW(nullptr));
		CScopeExit stopCleanup([&app] ()
		{
			app.stopRendering();
		});

		// Initial state before any frame presentation attempt.
		const FrameTimingRecord initRec = app.lastFrameTiming();
		TEST_CHECK(0 == initRec.frameIndex, "D3D12 initial frameIndex should be 0");
		TEST_CHECK(FramePresentStatus::NotPresented == initRec.status, "D3D12 initial status should be NotPresented");
		TEST_CHECK(0 == initRec.errorCode, "D3D12 initial errorCode should be 0");

		// Phase 1: pre-init failure must discard queued command and debug text.
		const size_t preInitId = CreateSyntheticRgbaImage(0, 255, 0, 255, 16, 16);
		ObserverPtr<Image> preInitImage = ImageManager::get(preInitId);
		TEST_CHECK(preInitImage.isValid(), "D3D12 pre-init synthetic image should be valid");

		app.beginFrame();
		app.submit(RenderCommand2D{ preInitImage, RECT{ 10, 10, 26, 26 }, ScaleMode::Fixed });
		app.drawDebugText(0, 0, L"pre-init stale");
		app.present();
		app.endFrame();
		const FrameTimingRecord failRec = app.lastFrameTiming();
		PrintTimingRecord("D3D12", "init_fail", failRec);
		TEST_CHECK(1 == failRec.frameIndex, "D3D12 init_fail frameIndex should be 1");
		TEST_CHECK(FramePresentStatus::Failed == failRec.status, "D3D12 init_fail status should be Failed");
		TEST_CHECK(0 != failRec.errorCode, "D3D12 init_fail errorCode should be non-zero");
		TEST_CHECK(failRec.frameStartTime <= failRec.presentCallStartTime, "D3D12 init_fail frameStartTime <= presentCallStartTime");
		TEST_CHECK(failRec.presentCallStartTime <= failRec.presentCallEndTime, "D3D12 init_fail presentCallStartTime <= presentCallEndTime");
		ImageManager::release(preInitId);

		// Initialize live D3D12 window and rendering resources.
		app.initialize();
		TEST_CHECK(true == app.isInitialized(), "D3D12 app should be initialized");

		// Phase 2: frame1 readback confirms pre-init green command and debug text were discarded.
		app.requestNextFrameReadback();
		app.beginFrame();
		app.present();
		app.endFrame();
		const FrameTimingRecord rec1 = app.lastFrameTiming();
		PrintTimingRecord("D3D12", "frame1", rec1);
		TEST_CHECK(FramePresentStatus::Succeeded == rec1.status, "D3D12 frame1 status should be Succeeded");
		TEST_CHECK(0 == rec1.errorCode, "D3D12 frame1 errorCode should be 0");
		TEST_CHECK(2 == rec1.frameIndex, "D3D12 frame1 frameIndex should be 2");
		TEST_CHECK(failRec.presentCallEndTime <= rec1.frameStartTime, "D3D12 frame1 should start after init_fail end");
		TEST_CHECK(rec1.frameStartTime <= rec1.presentCallStartTime, "D3D12 frame1 frameStartTime <= presentCallStartTime");
		TEST_CHECK(rec1.presentCallStartTime <= rec1.presentCallEndTime, "D3D12 frame1 presentCallStartTime <= presentCallEndTime");

		ReadbackImage rbFrame1;
		TEST_CHECK(true == app.takeLastReadback(rbFrame1), "D3D12 frame1 readback should succeed");
		TEST_CHECK(160 == rbFrame1.width && 120 == rbFrame1.height, "D3D12 frame1 readback dimensions should be 160x120");
		TEST_CHECK(true == ReadbackPixelEquals(rbFrame1, 12, 12, 0, 0, 0, 255), "D3D12 frame1 pixel (12,12) must remain opaque black");
		TEST_CHECK(true == ReadbackRectAllBlack(rbFrame1, 0, 0, 64, 16), "D3D12 frame1 rect [0,64)x[0,16) must remain opaque black");

		// Phase 3: frame2.
		app.beginFrame();
		app.present();
		app.endFrame();
		const FrameTimingRecord rec2 = app.lastFrameTiming();
		PrintTimingRecord("D3D12", "frame2", rec2);
		TEST_CHECK(FramePresentStatus::Succeeded == rec2.status, "D3D12 frame2 status should be Succeeded");
		TEST_CHECK(0 == rec2.errorCode, "D3D12 frame2 errorCode should be 0");
		TEST_CHECK(3 == rec2.frameIndex, "D3D12 frame2 frameIndex should be 3");
		TEST_CHECK(rec1.presentCallEndTime <= rec2.frameStartTime, "D3D12 frame2 should start after frame1 end");
		TEST_CHECK(rec2.frameStartTime <= rec2.presentCallStartTime, "D3D12 frame2 frameStartTime <= presentCallStartTime");
		TEST_CHECK(rec2.presentCallStartTime <= rec2.presentCallEndTime, "D3D12 frame2 presentCallStartTime <= presentCallEndTime");

#ifdef _DEBUG
		TEST_CHECK(
			app.hasInfoQueue() && app.debugLayerErrorCount().has_value() && 0 == *app.debugLayerErrorCount(),
			"D3D12 debug layer must report zero errors before stopRendering()");
#endif

		// Phase 4: stopped_fail via public stopRendering().
		app.stopRendering();
		app.beginFrame();
		app.present();
		app.endFrame();
		const FrameTimingRecord stopRec = app.lastFrameTiming();
		PrintTimingRecord("D3D12", "stopped_fail", stopRec);
		TEST_CHECK(4 == stopRec.frameIndex, "D3D12 stopped_fail frameIndex should be 4");
		TEST_CHECK(FramePresentStatus::Failed == stopRec.status, "D3D12 stopped_fail status should be Failed");
		TEST_CHECK(0 != stopRec.errorCode, "D3D12 stopped_fail errorCode should be non-zero");
		TEST_CHECK(rec2.presentCallEndTime <= stopRec.frameStartTime, "D3D12 stopped_fail should start after frame2 end");
		TEST_CHECK(stopRec.frameStartTime <= stopRec.presentCallStartTime, "D3D12 stopped_fail frameStartTime <= presentCallStartTime");
		TEST_CHECK(stopRec.presentCallStartTime <= stopRec.presentCallEndTime, "D3D12 stopped_fail presentCallStartTime <= presentCallEndTime");

		// Phase 5: discard_a_fail while stopped; release Image A before reinitializing.
		const size_t idA = CreateSyntheticRgbaImage(255, 0, 0, 255, 16, 16);
		const size_t idB = CreateSyntheticRgbaImage(0, 0, 255, 255, 16, 16);
		TEST_CHECK(idA != idB, "D3D12 synthetic Image A and Image B must have distinct IDs");
		ObserverPtr<Image> imageA = ImageManager::get(idA);
		ObserverPtr<Image> imageB = ImageManager::get(idB);
		TEST_CHECK(imageA.isValid() && imageB.isValid(), "D3D12 Image A and Image B should be valid");

		app.beginFrame();
		app.submit(RenderCommand2D{ imageA, RECT{ 10, 10, 26, 26 }, ScaleMode::Fixed });
		app.drawDebugText(0, 0, L"stale-a");
		app.present();
		app.endFrame();
		const FrameTimingRecord discardRec = app.lastFrameTiming();
		PrintTimingRecord("D3D12", "discard_a_fail", discardRec);
		TEST_CHECK(5 == discardRec.frameIndex, "D3D12 discard_a_fail frameIndex should be 5");
		TEST_CHECK(FramePresentStatus::Failed == discardRec.status, "D3D12 discard_a_fail status should be Failed");
		TEST_CHECK(0 != discardRec.errorCode, "D3D12 discard_a_fail errorCode should be non-zero");
		TEST_CHECK(stopRec.presentCallEndTime <= discardRec.frameStartTime, "D3D12 discard_a_fail should start after stopped_fail end");
		TEST_CHECK(discardRec.frameStartTime <= discardRec.presentCallStartTime, "D3D12 discard_a_fail frameStartTime <= presentCallStartTime");
		TEST_CHECK(discardRec.presentCallStartTime <= discardRec.presentCallEndTime, "D3D12 discard_a_fail presentCallStartTime <= presentCallEndTime");
		ImageManager::release(idA);

		// Phase 6: recover_b after reinitializeForTest() verifies A discarded and B rendered.
		app.reinitializeForTest();
		TEST_CHECK(true == app.isInitialized(), "D3D12 app should be initialized after reinitializeForTest()");

		app.requestNextFrameReadback();
		app.beginFrame();
		app.submit(RenderCommand2D{ imageB, RECT{ 40, 40, 56, 56 }, ScaleMode::Fixed });
		app.present();
		app.endFrame();
		const FrameTimingRecord recoverRec = app.lastFrameTiming();
		PrintTimingRecord("D3D12", "recover_b", recoverRec);
		TEST_CHECK(6 == recoverRec.frameIndex, "D3D12 recover_b frameIndex should be 6");
		TEST_CHECK(FramePresentStatus::Succeeded == recoverRec.status, "D3D12 recover_b status should be Succeeded");
		TEST_CHECK(0 == recoverRec.errorCode, "D3D12 recover_b errorCode should be 0");
		TEST_CHECK(discardRec.presentCallEndTime <= recoverRec.frameStartTime, "D3D12 recover_b should start after discard_a_fail end");
		TEST_CHECK(recoverRec.frameStartTime <= recoverRec.presentCallStartTime, "D3D12 recover_b frameStartTime <= presentCallStartTime");
		TEST_CHECK(recoverRec.presentCallStartTime <= recoverRec.presentCallEndTime, "D3D12 recover_b presentCallStartTime <= presentCallEndTime");

		ReadbackImage rbRecover;
		TEST_CHECK(true == app.takeLastReadback(rbRecover), "D3D12 recover_b readback should succeed");
		TEST_CHECK(160 == rbRecover.width && 120 == rbRecover.height, "D3D12 recover_b readback dimensions should be 160x120");
		TEST_CHECK(true == ReadbackPixelEquals(rbRecover, 12, 12, 0, 0, 0, 255), "D3D12 recover_b discarded A pixel (12,12) must be opaque black");
		TEST_CHECK(true == ReadbackRectAllBlack(rbRecover, 0, 0, 64, 16), "D3D12 recover_b rect [0,64)x[0,16) must remain opaque black");
		TEST_CHECK(true == ReadbackPixelEquals(rbRecover, 42, 42, 0, 0, 255, 255), "D3D12 recover_b rendered B pixel (42,42) must be opaque blue");

		// Phase 7: null ObserverPtr<Image> guard.
		const ObserverPtr<Image> nullObserver = ObserverPtr<Image>(std::shared_ptr<Image>());
		app.beginFrame();
		app.submit(RenderCommand2D{ nullObserver, RECT{ 0, 0, 4, 4 }, ScaleMode::Fixed });
		app.present();
		app.endFrame();
		const FrameTimingRecord nullGuardRec = app.lastFrameTiming();
		PrintTimingRecord("D3D12", "null_guard", nullGuardRec);
		TEST_CHECK(7 == nullGuardRec.frameIndex, "D3D12 null_guard frameIndex should be 7");
		TEST_CHECK(FramePresentStatus::Succeeded == nullGuardRec.status, "D3D12 null_guard status should be Succeeded");
		TEST_CHECK(0 == nullGuardRec.errorCode, "D3D12 null_guard errorCode should be 0");
		TEST_CHECK(recoverRec.presentCallEndTime <= nullGuardRec.frameStartTime, "D3D12 null_guard should start after recover_b end");
		TEST_CHECK(nullGuardRec.frameStartTime <= nullGuardRec.presentCallStartTime, "D3D12 null_guard frameStartTime <= presentCallStartTime");
		TEST_CHECK(nullGuardRec.presentCallStartTime <= nullGuardRec.presentCallEndTime, "D3D12 null_guard presentCallStartTime <= presentCallEndTime");

#ifdef _DEBUG
		TEST_CHECK(
			app.hasInfoQueue() && app.debugLayerErrorCount().has_value() && 0 == *app.debugLayerErrorCount(),
			"D3D12 debug layer must report zero errors after recover_b and null_guard");
#endif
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

	// P2-02: Skip Missed Frames regression tests at 60 FPS (all 5 required cases).
	{
		const unsigned __int64 oneMsTicks = static_cast<unsigned __int64>(std::chrono::duration_cast<Duration>(std::chrono::milliseconds(1)).count());

		// Case 1: On-grid overrun at t0 + 250ms -> next deadline on original grid at step 16 (t0 + 266.667ms).
		{
			FramePacer pacer(60);
			pacer.reset(t0);
			TEST_CHECK(true == pacer.tryConsumeFrame(pacer.nextDeadline()), "60fps on-grid frame 1 should consume");

			const TimePoint overrunTime = t0 + std::chrono::milliseconds(250);
			const TimePoint expectedNext = ComputeExpectedDeadline(t0, 60, 16);
			TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "60fps on-grid overrun should consume once");
			TEST_CHECK(1 == pacer.overrunCount(), "60fps on-grid overrunCount should be 1");
			TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "60fps on-grid overrun must not double-consume");
			TEST_CHECK(pacer.nextDeadline() > overrunTime, "60fps on-grid nextDeadline must be strictly after overrunTime");
			TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedNext), "60fps on-grid nextDeadline should match step 16");
		}

		// Case 2: Off-grid overrun at t0 + 255ms -> still step 16 (266.667ms), NOT re-anchored (271.667ms).
		{
			FramePacer pacer(60);
			pacer.reset(t0);
			TEST_CHECK(true == pacer.tryConsumeFrame(pacer.nextDeadline()), "60fps off-grid frame 1 should consume");

			const TimePoint overrunTime = t0 + std::chrono::milliseconds(255);
			const TimePoint expectedNext = ComputeExpectedDeadline(t0, 60, 16);
			const TimePoint reanchoredNext = overrunTime + Duration(16666667);
			TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "60fps off-grid overrun should consume once");
			TEST_CHECK(1 == pacer.overrunCount(), "60fps off-grid overrunCount should be 1");
			TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "60fps off-grid overrun must not double-consume");
			TEST_CHECK(pacer.nextDeadline() > overrunTime, "60fps off-grid nextDeadline must be strictly after overrunTime");
			TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedNext), "60fps off-grid nextDeadline should match step 16");
			TEST_CHECK(oneMsTicks < AbsTickDiff(pacer.nextDeadline(), reanchoredNext), "60fps off-grid must differ from Reanchor by > 1ms");
		}

		// Case 3: Near-next-deadline overrun at t0 + 266ms -> still step 16 (266.667ms).
		{
			FramePacer pacer(60);
			pacer.reset(t0);
			TEST_CHECK(true == pacer.tryConsumeFrame(pacer.nextDeadline()), "60fps near-deadline frame 1 should consume");

			const TimePoint overrunTime = t0 + std::chrono::milliseconds(266);
			const TimePoint expectedNext = ComputeExpectedDeadline(t0, 60, 16);
			TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "60fps near-deadline overrun should consume once");
			TEST_CHECK(1 == pacer.overrunCount(), "60fps near-deadline overrunCount should be 1");
			TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "60fps near-deadline overrun must not double-consume");
			TEST_CHECK(pacer.nextDeadline() > overrunTime, "60fps near-deadline nextDeadline must be strictly after overrunTime");
			TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedNext), "60fps near-deadline nextDeadline should match step 16");
		}

		// Case 4: Long stall at t0 + 10,005ms -> step 601 (t0 + 10,016.667ms).
		{
			FramePacer pacer(60);
			pacer.reset(t0);
			TEST_CHECK(true == pacer.tryConsumeFrame(pacer.nextDeadline()), "60fps long-stall frame 1 should consume");

			const TimePoint overrunTime = t0 + std::chrono::milliseconds(10005);
			const TimePoint expectedNext = ComputeExpectedDeadline(t0, 60, 601);
			const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, 60, 1);
			TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "60fps long-stall overrun should consume once");
			TEST_CHECK(1 == pacer.overrunCount(), "60fps long-stall overrunCount should be 1");
			TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "60fps long-stall overrun must not double-consume");
			TEST_CHECK(pacer.nextDeadline() > overrunTime, "60fps long-stall nextDeadline must be strictly after overrunTime");
			TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedNext), "60fps long-stall nextDeadline should match step 601");
			TEST_CHECK(oneMsTicks < AbsTickDiff(pacer.nextDeadline(), reanchoredNext), "60fps long-stall must differ from Reanchor by > 1ms");
		}

		// Case 5: Multiple consecutive off-grid overruns (255ms, 517ms, 789ms) then on-grid to t0 + 1s.
		{
			FramePacer pacer(60);
			pacer.reset(t0);
			TEST_CHECK(true == pacer.tryConsumeFrame(pacer.nextDeadline()), "60fps multi-overrun frame 1 should consume");

			const TimePoint overrunTimes[3] =
			{
				t0 + std::chrono::milliseconds(255),
				t0 + std::chrono::milliseconds(517),
				t0 + std::chrono::milliseconds(789)
			};
			for (size_t idx = 0; idx < 3; ++idx)
			{
				const TimePoint overrunTime = overrunTimes[idx];
				const unsigned __int64 expectedStep = FindFirstStepAfter(t0, 60, overrunTime);
				const TimePoint expectedNext = ComputeExpectedDeadline(t0, 60, expectedStep);
				const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, 60, 1);
				TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "60fps consecutive overrun should consume once");
				TEST_CHECK((idx + 1) == pacer.overrunCount(), "60fps overrunCount must count overrun events, not skipped frames");
				TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "60fps consecutive overrun must not double-consume");
				TEST_CHECK(pacer.nextDeadline() > overrunTime, "60fps consecutive nextDeadline must be strictly after overrunTime");
				TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedNext), "60fps consecutive nextDeadline must stay on t0 grid");
				TEST_CHECK(pacer.nextDeadline() != reanchoredNext, "60fps consecutive nextDeadline must differ from Reanchor");
			}

			const TimePoint oneSecondTarget = t0 + std::chrono::seconds(1);
			TimePoint lastDeadline = overrunTimes[2];
			while (pacer.nextDeadline() <= oneSecondTarget + Duration(1))
			{
				const TimePoint deadline = pacer.nextDeadline();
				TEST_CHECK(true == pacer.tryConsumeFrame(deadline), "60fps post-overrun on-grid frame should consume");
				lastDeadline = deadline;
			}
			TEST_CHECK(1 >= AbsTickDiff(lastDeadline, oneSecondTarget), "60fps post-overrun 1s endpoint should land within 1 tick of t0 + 1s");
			TEST_CHECK(3 == pacer.overrunCount(), "60fps on-grid continuation must not add overruns");
		}
	}

	// P2-02: Skip Missed Frames regression tests at 144 FPS and 240 FPS.
	const unsigned __int32 highRates[2] = { 144, 240 };
	for (size_t rateIndex = 0; rateIndex < 2; ++rateIndex)
	{
		const unsigned __int32 fps = highRates[rateIndex];

		// Off-grid overrun (t0 + 255ms).
		{
			FramePacer pacer(fps);
			pacer.reset(t0);
			TEST_CHECK(true == pacer.tryConsumeFrame(pacer.nextDeadline()), "high-fps off-grid frame 1 should consume");

			const TimePoint overrunTime = t0 + std::chrono::milliseconds(255);
			const unsigned __int64 expectedStep = FindFirstStepAfter(t0, fps, overrunTime);
			const TimePoint expectedNext = ComputeExpectedDeadline(t0, fps, expectedStep);
			const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, fps, 1);
			TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "high-fps off-grid overrun should consume once");
			TEST_CHECK(1 == pacer.overrunCount(), "high-fps off-grid overrunCount should be 1");
			TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "high-fps off-grid overrun must not double-consume");
			TEST_CHECK(pacer.nextDeadline() > overrunTime, "high-fps off-grid nextDeadline must be strictly after overrunTime");
			TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedNext), "high-fps off-grid nextDeadline must stay on t0 grid");
			TEST_CHECK(pacer.nextDeadline() != reanchoredNext, "high-fps off-grid nextDeadline must differ from Reanchor");
		}

		// Long stall (t0 + 10,005ms).
		{
			FramePacer pacer(fps);
			pacer.reset(t0);
			TEST_CHECK(true == pacer.tryConsumeFrame(pacer.nextDeadline()), "high-fps long-stall frame 1 should consume");

			const TimePoint overrunTime = t0 + std::chrono::milliseconds(10005);
			const unsigned __int64 expectedStep = FindFirstStepAfter(t0, fps, overrunTime);
			const TimePoint expectedNext = ComputeExpectedDeadline(t0, fps, expectedStep);
			const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, fps, 1);
			TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "high-fps long-stall overrun should consume once");
			TEST_CHECK(1 == pacer.overrunCount(), "high-fps long-stall overrunCount should be 1");
			TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "high-fps long-stall overrun must not double-consume");
			TEST_CHECK(pacer.nextDeadline() > overrunTime, "high-fps long-stall nextDeadline must be strictly after overrunTime");
			TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedNext), "high-fps long-stall nextDeadline must stay on t0 grid");
			TEST_CHECK(pacer.nextDeadline() != reanchoredNext, "high-fps long-stall nextDeadline must differ from Reanchor");
		}

		// Consecutive off-grid overruns (255ms, 517ms, 789ms) then stepping to t0 + 1s.
		{
			FramePacer pacer(fps);
			pacer.reset(t0);
			TEST_CHECK(true == pacer.tryConsumeFrame(pacer.nextDeadline()), "high-fps consecutive frame 1 should consume");

			const TimePoint overrunTimes[3] =
			{
				t0 + std::chrono::milliseconds(255),
				t0 + std::chrono::milliseconds(517),
				t0 + std::chrono::milliseconds(789)
			};
			for (size_t idx = 0; idx < 3; ++idx)
			{
				const TimePoint overrunTime = overrunTimes[idx];
				const unsigned __int64 expectedStep = FindFirstStepAfter(t0, fps, overrunTime);
				const TimePoint expectedNext = ComputeExpectedDeadline(t0, fps, expectedStep);
				const TimePoint reanchoredNext = ComputeExpectedDeadline(overrunTime, fps, 1);
				TEST_CHECK(true == pacer.tryConsumeFrame(overrunTime), "high-fps consecutive overrun should consume once");
				TEST_CHECK((idx + 1) == pacer.overrunCount(), "high-fps overrunCount must count events, not skipped frames");
				TEST_CHECK(false == pacer.tryConsumeFrame(overrunTime), "high-fps consecutive overrun must not double-consume");
				TEST_CHECK(pacer.nextDeadline() > overrunTime, "high-fps consecutive nextDeadline must be strictly after overrunTime");
				TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), expectedNext), "high-fps consecutive nextDeadline must stay on t0 grid");
				TEST_CHECK(pacer.nextDeadline() != reanchoredNext, "high-fps consecutive nextDeadline must differ from Reanchor");
			}

			const TimePoint oneSecondTarget = t0 + std::chrono::seconds(1);
			TimePoint lastDeadline = overrunTimes[2];
			while (pacer.nextDeadline() <= oneSecondTarget + Duration(1))
			{
				const TimePoint deadline = pacer.nextDeadline();
				TEST_CHECK(true == pacer.tryConsumeFrame(deadline), "high-fps post-overrun on-grid frame should consume");
				lastDeadline = deadline;
			}
			TEST_CHECK(1 >= AbsTickDiff(lastDeadline, oneSecondTarget), "high-fps post-overrun 1s endpoint should land within 1 tick of t0 + 1s");
			TEST_CHECK(3 == pacer.overrunCount(), "high-fps on-grid continuation must not add overruns");
		}
	}

	// Independent reset() and setTargetFrameRate() re-anchor behavior.
	{
		FramePacer pacer(60);
		pacer.reset(t0);
		TEST_CHECK(true == pacer.tryConsumeFrame(t0 + std::chrono::milliseconds(255)), "pre-reset overrun should consume");
		TEST_CHECK(1 == pacer.overrunCount(), "pre-reset overrunCount should be 1");

		const TimePoint tReset = t0 + std::chrono::seconds(2);
		pacer.reset(tReset);
		TEST_CHECK(0 == pacer.overrunCount(), "reset() should clear overrunCount");
		TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), ComputeExpectedDeadline(tReset, 60, 1)), "reset() should re-anchor to tReset + 1/60s");

		const TimePoint tSwitch = tReset + std::chrono::milliseconds(500);
		pacer.setTargetFrameRate(144, tSwitch);
		TEST_CHECK(144 == pacer.targetFrameRate(), "setTargetFrameRate should update target FPS");
		TEST_CHECK(1 >= AbsTickDiff(pacer.nextDeadline(), ComputeExpectedDeadline(tSwitch, 144, 1)), "setTargetFrameRate() should re-anchor to tSwitch + 1/144s");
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
		TEST_CHECK(240 == app.getFrameRate(), "App::setFrameRate(0) must leave previous rate unchanged");
	}

	// P2-03: max expressible FPS boundary tests for FramePacer and App.
	{
		const unsigned __int32 maxFps = FramePacer::maxTargetFrameRate();
		const unsigned __int64 expectedMaxFps =
			((std::numeric_limits<unsigned __int32>::max)() < static_cast<unsigned __int64>(Clock::period::den))
				? static_cast<unsigned __int64>((std::numeric_limits<unsigned __int32>::max)())
				: static_cast<unsigned __int64>(Clock::period::den);
		TEST_CHECK(0 < maxFps, "maxTargetFrameRate() must be greater than zero");
		TEST_CHECK(expectedMaxFps == static_cast<unsigned __int64>(maxFps), "maxTargetFrameRate() must match min(UINT32_MAX, Clock::period::den)");

		FramePacer maxPacer(maxFps);
		maxPacer.reset(t0);
		TEST_CHECK(Duration(1) == maxPacer.frameInterval(), "maxTargetFrameRate frameInterval must be 1 tick");
		const TimePoint d1 = maxPacer.nextDeadline();
		TEST_CHECK(true == maxPacer.tryConsumeFrame(d1), "maxTargetFrameRate should consume frame at d1");
		const TimePoint d2 = maxPacer.nextDeadline();
		TEST_CHECK(d2 > d1, "maxTargetFrameRate nextDeadline must strictly advance");

		const unsigned __int32 uint32Max = (std::numeric_limits<unsigned __int32>::max)();
		const unsigned __int32 nextInvalidFps = (maxFps < uint32Max) ? (maxFps + 1U) : uint32Max;
		const unsigned __int32 invalidRates[2] = { nextInvalidFps, uint32Max };
		const size_t invalidRateCount = (maxFps < uint32Max) ? 2 : 0;

		for (size_t idx = 0; idx < invalidRateCount; ++idx)
		{
			const unsigned __int32 badFps = invalidRates[idx];

			threw = false;
			try
			{
				FramePacer badPacer(badFps);
				(void)badPacer;
			}
			catch (const std::invalid_argument&)
			{
				threw = true;
			}
			TEST_CHECK(threw, "FramePacer ctor with FPS > maxTargetFrameRate must throw std::invalid_argument");

			FramePacer validPacer(144);
			threw = false;
			try
			{
				validPacer.setTargetFrameRate(badFps);
			}
			catch (const std::invalid_argument&)
			{
				threw = true;
			}
			TEST_CHECK(threw, "FramePacer::setTargetFrameRate with FPS > maxTargetFrameRate must throw std::invalid_argument");
			TEST_CHECK(144 == validPacer.targetFrameRate(), "failed setTargetFrameRate must preserve previous targetFrameRate");

			CTestApp app(GetModuleHandleW(nullptr));
			app.setFrameRate(144);
			threw = false;
			try
			{
				app.setFrameRate(badFps);
			}
			catch (const std::invalid_argument&)
			{
				threw = true;
			}
			TEST_CHECK(threw, "App::setFrameRate with FPS > maxTargetFrameRate must throw std::invalid_argument");
			TEST_CHECK(144 == app.getFrameRate(), "failed App::setFrameRate must preserve previous frameRate");
		}
	}

	return true;
}

bool TestAseSpriteLoaderDurations()
{
	ImageManager::initialize();
	AnimationManager::initialize();
	CScopeExit managerCleanup([] ()
	{
		AnimationManager::finalize();
		ImageManager::finalize();
	});

	struct DurationCase
	{
		unsigned __int16 inputMs;
		__int64 expectedMs;
	};

	const DurationCase cases[4] =
	{
		{ 150U, 150 },
		{ 300U, 300 },
		{ 1500U, 1500 },
		{ 0U, 100 }
	};

	AseSpriteLoader loader;
	const std::filesystem::path tempDir = std::filesystem::temp_directory_path();
	for (size_t idx = 0; idx < 4; ++idx)
	{
		const unsigned __int16 inputMs = cases[idx].inputMs;
		const __int64 expectedMs = cases[idx].expectedMs;
		const std::filesystem::path asePath = tempDir / ("IsatroniaFrame_duration_test_" + std::to_string(inputMs) + ".ase");
		CScopeExit fileCleanup([&asePath] ()
		{
			std::error_code removeError;
			std::filesystem::remove(asePath, removeError);
		});

		TEST_CHECK(WriteMinimalAseFile(asePath, inputMs), "failed to write minimal synthetic .ase file");

		SpriteLoadResult result = loader.load(asePath);
		CScopeExit resultCleanup([&result] ()
		{
			for (const auto& [clipName, animationId] : result.animations)
			{
				(void)clipName;
				AnimationManager::release(animationId);
			}
		});

		TEST_CHECK(!result.defaultClip.empty(), "AseSpriteLoader defaultClip must not be empty");
		TEST_CHECK(result.animations.end() != result.animations.find(result.defaultClip), "defaultClip must exist in result.animations");

		const size_t animationId = result.animations.at(result.defaultClip);
		ObserverPtr<Animation> animation = AnimationManager::get(animationId);
		TEST_CHECK(animation.isValid(), "loaded Ase animation should be valid");

		const __int64 actualMs = std::chrono::duration_cast<std::chrono::milliseconds>(animation->getFrameDuration()).count();
		std::cout << "ASE_DURATION input_ms=" << inputMs << " actual_ms=" << actualMs << std::endl;
		TEST_CHECK(std::chrono::milliseconds(expectedMs) == animation->getFrameDuration(), "AseSpriteLoader must preserve exact duration (and map <= 0 to 100ms)");
	}

	return true;
}

bool TestBackendFrameTiming()
{
	if ( !RunD3D12TimingSuite() )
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
		passed = TestAseSpriteLoaderDurations() && passed;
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
