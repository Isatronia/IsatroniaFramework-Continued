//--------------------------------------------------------------------------------------
// File: DDrawFormatTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderingContext.h"

#include <bit>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::DDBackend;
	using Isatronia::Rendering::FramePresentStatus;
	using Isatronia::Rendering::FrameTimingRecord;
	using Isatronia::Rendering::ReadbackImage;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderingContext;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageInfo;
	using Isatronia::Resource::RGBAInfo;

	enum class Fault { None, Indexed, ShortPitch, WrongExtent };

	class FormatBackend final : public DDBackend
	{
	protected:
		HRESULT lockSurface(DDSURFACEDESC2& desc) override
		{
			const HRESULT hr = DDBackend::lockSurface(desc);
			if (FAILED(hr))
			{
				return hr;
			}
			mFormat = desc.ddpfPixelFormat;
			mPitch = desc.lPitch;
			if (Fault::Indexed == mFault)
			{
				desc.ddpfPixelFormat = {};
				desc.ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
				desc.ddpfPixelFormat.dwFlags = DDPF_RGB | DDPF_PALETTEINDEXED8;
				desc.ddpfPixelFormat.dwRGBBitCount = 8;
			}
			else if (Fault::ShortPitch == mFault)
			{
				desc.lPitch = -1;
			}
			else if (Fault::WrongExtent == mFault)
			{
				--desc.dwHeight;
			}
			return hr;
		}

		std::optional<ReadbackImage> captureReadback() const override
		{
			++mCaptures;
			return DDBackend::captureReadback();
		}

		HRESULT unlockSurface() noexcept override
		{
			++mUnlocks;
			return DDBackend::unlockSurface();
		}

		HRESULT presentSurface(IDirectDrawSurface7& _TARGET, RECT _DEST, IDirectDrawSurface7& _SOURCE, RECT _SRC) override
		{
			++mPresents;
			return DDBackend::presentSurface(_TARGET, _DEST, _SOURCE, _SRC);
		}

	public:
		Fault mFault = Fault::None;
		DDPIXELFORMAT mFormat{};
		LONG mPitch = 0;
		mutable DWORD mCaptures = 0;
		DWORD mUnlocks = 0;
		DWORD mPresents = 0;
	};

	BYTE RoundTrip(BYTE _VALUE, DWORD _MASK)
	{
		const DWORD maximum = (1UL << std::popcount(_MASK)) - 1;
		const LONG stored = std::lround(_VALUE * (maximum / 255.0));
		return static_cast<BYTE>(std::lround(stored * (255.0 / maximum)));
	}

	class DDrawFormat : public testing::Test
	{
	private:
		explicit DDrawFormat(std::unique_ptr<FormatBackend> _BACKEND)
			: mDevice(*_BACKEND), mContext(std::move(_BACKEND)) {}

	protected:
		DDrawFormat() : DDrawFormat(std::make_unique<FormatBackend>()) {}

		void SetUp() override
		{
			mWindow = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP,
				40, 50, 37, 23, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
			ASSERT_NE(nullptr, mWindow);
			mContext.initialize(mWindow, 37, 23);
		}

		void TearDown() override
		{
			mContext.stop();
			DestroyWindow(mWindow);
		}

		void render()
		{
			ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
			mContext.beginFrame();
			mContext.present();
			mContext.endFrame();
		}

	protected:
		HWND mWindow = nullptr;
		FormatBackend& mDevice;
		RenderingContext mContext;
	};
}

TEST_F(DDrawFormat, MatchesDeviceQuantizationAcrossClippedRows)
{
	std::vector<RGBAInfo> pixels;
	for (LONG y = 0; y < 25; ++y)
	{
		for (LONG x = 0; x < 39; ++x)
		{
			pixels.emplace_back(static_cast<BYTE>(x * 5), static_cast<BYTE>(y * 9), static_cast<BYTE>(x + y * 13));
		}
	}
	Image image;
	ImageInfo info;
	info.setSize({ 39, 25 });
	info.setRGBA(true);
	info.setColorDepth(32);
	info.setBitCnt(4);
	image.setImage(&info, std::move(pixels));
	image.setLoadState(true);
	mContext.submit({ ObserverPtr<Image>(&image), { -1, -1, 0, 0 } });
	ASSERT_NO_FATAL_FAILURE(render());
	ASSERT_EQ(FramePresentStatus::Succeeded, mContext.lastFrameTiming().status);
	ASSERT_EQ(1U, mDevice.mPresents);
	const DDPIXELFORMAT& format = mDevice.mFormat;
	RecordProperty("bits", format.dwRGBBitCount);
	RecordProperty("redMask", format.dwRBitMask);
	RecordProperty("greenMask", format.dwGBitMask);
	RecordProperty("blueMask", format.dwBBitMask);
	RecordProperty("alphaMask", format.dwRGBAlphaBitMask);
	RecordProperty("pitch", mDevice.mPitch);
	ReadbackImage result;
	ASSERT_TRUE(mContext.takeLastReadback(result));
	ASSERT_EQ(37U, result.width);
	ASSERT_EQ(23U, result.height);
	ASSERT_EQ(37U * 23 * 4, result.rgbaPixels.size());
	for (LONG y = 0; y < 23; ++y)
	{
		for (LONG x = 0; x < 37; ++x)
		{
			const size_t index = (y * 37 + x) * 4;
			EXPECT_EQ(RoundTrip(static_cast<BYTE>((x + 1) * 5), format.dwRBitMask), result.rgbaPixels[index]);
			EXPECT_EQ(RoundTrip(static_cast<BYTE>((y + 1) * 9), format.dwGBitMask), result.rgbaPixels[index + 1]);
			EXPECT_EQ(RoundTrip(static_cast<BYTE>(x + 1 + (y + 1) * 13), format.dwBBitMask), result.rgbaPixels[index + 2]);
			EXPECT_EQ(255, result.rgbaPixels[index + 3]);
		}
	}
}

TEST_F(DDrawFormat, UnlocksRejectedLayoutsWithoutCaptureOrPresentation)
{
	ASSERT_NO_FATAL_FAILURE(render());
	ASSERT_EQ(FramePresentStatus::Succeeded, mContext.lastFrameTiming().status);
	ReadbackImage result;
	DWORD attempts = 1;
	for (Fault _FAULT : { Fault::Indexed, Fault::ShortPitch, Fault::WrongExtent })
	{
		mDevice.mFault = _FAULT;
		ASSERT_NO_FATAL_FAILURE(render());
		const FrameTimingRecord frame = mContext.lastFrameTiming();
		EXPECT_EQ(FramePresentStatus::Failed, frame.status);
		EXPECT_EQ(DDERR_INVALIDPIXELFORMAT, frame.errorCode);
		EXPECT_EQ(frame.presentCallStartTime, frame.presentCallEndTime);
		++attempts;
		EXPECT_EQ(attempts, mDevice.mUnlocks);
		EXPECT_EQ(1U, mDevice.mCaptures);
		EXPECT_EQ(1U, mDevice.mPresents);
		EXPECT_FALSE(mContext.takeLastReadback(result));
	}
	mDevice.mFault = Fault::None;
	ASSERT_NO_FATAL_FAILURE(render());
	EXPECT_EQ(FramePresentStatus::Succeeded, mContext.lastFrameTiming().status);
	EXPECT_EQ(2U, mDevice.mCaptures);
	EXPECT_EQ(2U, mDevice.mPresents);
	ASSERT_TRUE(mContext.takeLastReadback(result));
	EXPECT_EQ(attempts + 1, result.frameIndex);
}
