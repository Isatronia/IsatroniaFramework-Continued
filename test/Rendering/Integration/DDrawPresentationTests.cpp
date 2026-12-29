//--------------------------------------------------------------------------------------
// File: DDrawPresentationTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/ScopeExit.h"
#include "Support/TestApps.h"

#include <memory>
#include <string>
#include <utility>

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
	using Isatronia::TestSupport::ReadbackPixelEquals;
	using Isatronia::TestSupport::ReadbackRectAllBlack;
	using Isatronia::TestSupport::ScopeExit;
	using Microsoft::WRL::ComPtr;

	bool MatchesPattern(const ReadbackImage& _IMAGE)
	{
		return ReadbackPixelEquals(_IMAGE, 0, 0, 255, 0, 0, 255)
			&& ReadbackPixelEquals(_IMAGE, 1, 0, 0, 0, 255, 255)
			&& ReadbackPixelEquals(_IMAGE, 2, 0, 255, 255, 0, 255)
			&& ReadbackPixelEquals(_IMAGE, 0, 1, 0, 255, 255, 255)
			&& ReadbackPixelEquals(_IMAGE, 1, 1, 255, 0, 255, 255)
			&& ReadbackPixelEquals(_IMAGE, 2, 1, 255, 255, 255, 255);
	}

	// A successful call and a correct capture can coexist with a completely wrong Blt source.
	HRESULT CreateBlackSource(IDirectDrawSurface7& source, RECT bounds, ComPtr<IDirectDrawSurface7>& other)
	{
		ComPtr<IDirectDraw7> device;
		HRESULT hr = source.GetDDInterface(reinterpret_cast<void**>(device.GetAddressOf()));
		if (FAILED(hr))
		{
			return hr;
		}
		DDSURFACEDESC2 desc{};
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
		desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
		desc.dwWidth = bounds.right;
		desc.dwHeight = bounds.bottom;
		hr = device->CreateSurface(&desc, other.GetAddressOf(), nullptr);
		DDBLTFX fill{};
		fill.dwSize = sizeof(fill);
		return FAILED(hr) ? hr : other->Blt(nullptr, nullptr, nullptr, DDBLT_COLORFILL | DDBLT_WAIT, &fill);
	}

	class ObservedSurface final : public DDBackend
	{
	protected:
		HRESULT lockSurface(DDSURFACEDESC2& _DESC) override
		{
			const HRESULT hr = DDBackend::lockSurface(_DESC);
			mLocked = SUCCEEDED(hr);
			mWidth = _DESC.dwWidth;
			mHeight = _DESC.dwHeight;
			mFormat = _DESC.ddpfPixelFormat;
			mPitch = _DESC.lPitch;
			EXPECT_NE(0U, _DESC.ddsCaps.dwCaps & DDSCAPS_OFFSCREENPLAIN);
			return hr;
		}

		std::optional<ReadbackImage> captureReadback() const override
		{
			EXPECT_TRUE(mLocked);
			return DDBackend::captureReadback();
		}

		HRESULT unlockSurface() noexcept override
		{
			mLocked = false;
			return DDBackend::unlockSurface();
		}

		HRESULT presentSurface(IDirectDrawSurface7& target, RECT dest, IDirectDrawSurface7& source, RECT src) override
		{
			EXPECT_FALSE(mLocked);
			EXPECT_NE(&target, &source);
			ComPtr<IDirectDrawClipper> clipper;
			EXPECT_EQ(DD_OK, target.GetClipper(clipper.GetAddressOf()));
			if (clipper)
			{
				EXPECT_EQ(DD_OK, clipper->GetHWnd(&mClipWindow));
			}
			mDest = dest;
			mSrc = src;
			HDC dc = nullptr;
			EXPECT_EQ(DD_OK, source.GetDC(&dc));
			if (nullptr != dc)
			{
				mSourcePixel = GetPixel(dc, 1, 1);
				EXPECT_EQ(DD_OK, source.ReleaseDC(dc));
			}
			ComPtr<IDirectDrawSurface7> other;
			if (mSubstituteSource)
			{
				const HRESULT hr = CreateBlackSource(source, src, other);
				if (FAILED(hr))
				{
					return hr;
				}
			}
			++mCalls;
			return DDBackend::presentSurface(target, dest, other ? *other.Get() : source, src);
		}

	public:
		bool mLocked = false;
		bool mSubstituteSource = false;
		DWORD mWidth = 0;
		DWORD mHeight = 0;
		DDPIXELFORMAT mFormat{};
		LONG mPitch = 0;
		DWORD mCalls = 0;
		RECT mDest{};
		RECT mSrc{};
		HWND mClipWindow = nullptr;
		COLORREF mSourcePixel = CLR_INVALID;
	};

	class DDrawPresentation : public testing::Test
	{
	private:
		explicit DDrawPresentation(std::unique_ptr<ObservedSurface> _DEVICE)
			: mDevice(*_DEVICE), mContext(std::move(_DEVICE)) {}

	protected:
		DDrawPresentation() : DDrawPresentation(std::make_unique<ObservedSurface>()) {}

		void SetUp() override
		{
			mWindow = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP,
				40, 50, 48, 32, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
			ASSERT_NE(nullptr, mWindow);
			ShowWindow(mWindow, SW_SHOWNOACTIVATE);
			UpdateWindow(mWindow);
			mContext.initialize(mWindow, 48, 32);
			ImageInfo info;
			info.setSize({ 3, 2 });
			info.setColorDepth(32);
			info.setBitCnt(4);
			info.setRGBA(true);
			mImage.setImage(&info, {
				RGBAInfo(255, 0, 0), RGBAInfo(0, 0, 255), RGBAInfo(255, 255, 0),
				RGBAInfo(0, 255, 255), RGBAInfo(255, 0, 255), RGBAInfo(255, 255, 255)
			});
			mImage.setLoadState(true);
		}

		void TearDown() override
		{
			mContext.stop();
			DestroyWindow(mWindow);
		}

		void submit(LONG _X, LONG _Y)
		{
			mContext.submit({ ObserverPtr<Image>(&mImage), { _X, _Y, 0, 0 } });
		}

		void capture(bool draw)
		{
			ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
			mContext.beginFrame();
			if (draw)
			{
				submit(0, 0);
				submit(-1, 4);
				submit(static_cast<LONG>(mDevice.mWidth) - 1, static_cast<LONG>(mDevice.mHeight) - 1);
			}
			mContext.present();
			EXPECT_TRUE(mDevice.mLocked);
			EXPECT_FALSE(mContext.takeLastReadback(mImageOut));
			mContext.endFrame();
			const FrameTimingRecord timing = mContext.lastFrameTiming();
			ASSERT_EQ(FramePresentStatus::Succeeded, timing.status) << std::hex << timing.errorCode;
			ASSERT_TRUE(mContext.takeLastReadback(mImageOut));
			ASSERT_EQ(timing.frameIndex, mImageOut.frameIndex);
			ASSERT_EQ(mDevice.mCalls, timing.frameIndex);
			EXPECT_FALSE(mContext.takeLastReadback(mImageOut));
		}

		void checkFrame(LONG x, LONG y, LONG width, LONG height)
		{
			const RECT src{ 0, 0, width, height };
			const RECT dest{ x, y, x + width, y + height };
			const DDPIXELFORMAT& format = mDevice.mFormat;
			RecordProperty("bits", format.dwRGBBitCount);
			RecordProperty("redMask", format.dwRBitMask);
			RecordProperty("greenMask", format.dwGBitMask);
			RecordProperty("blueMask", format.dwBBitMask);
			RecordProperty("alphaMask", format.dwRGBAlphaBitMask);
			RecordProperty("pitch" + std::to_string(mDevice.mCalls), mDevice.mPitch);
			EXPECT_EQ(mWindow, mDevice.mClipWindow);
			EXPECT_TRUE(EqualRect(&dest, &mDevice.mDest));
			EXPECT_TRUE(EqualRect(&src, &mDevice.mSrc));
			ASSERT_EQ(static_cast<DWORD>(width), mDevice.mWidth);
			ASSERT_EQ(static_cast<DWORD>(height), mDevice.mHeight);
			ASSERT_EQ(mDevice.mWidth, mImageOut.width);
			ASSERT_EQ(mDevice.mHeight, mImageOut.height);
			ASSERT_EQ(static_cast<size_t>(width) * height * 4, mImageOut.rgbaPixels.size());
			EXPECT_TRUE(MatchesPattern(mImageOut));
			EXPECT_TRUE(ReadbackPixelEquals(mImageOut, 0, 4, 0, 0, 255, 255));
			EXPECT_TRUE(ReadbackPixelEquals(mImageOut, 1, 5, 255, 255, 255, 255));
			EXPECT_TRUE(ReadbackPixelEquals(mImageOut, 2, 5, 0, 0, 0, 255));
			EXPECT_TRUE(ReadbackPixelEquals(mImageOut, width - 1, height - 1, 255, 0, 0, 255));
			EXPECT_EQ(RGB(255, 0, 255), mDevice.mSourcePixel);
			HDC dc = GetDC(mWindow);
			ASSERT_NE(nullptr, dc);
			ScopeExit release([&]() { ReleaseDC(mWindow, dc); });
			EXPECT_EQ(RGB(255, 0, 255), GetPixel(dc, 1, 1));
			EXPECT_EQ(RGB(255, 255, 0), GetPixel(dc, 2, 0));
			EXPECT_EQ(RGB(255, 0, 0), GetPixel(dc, width - 1, height - 1));
		}

	protected:
		HWND mWindow = nullptr;
		Image mImage;
		ReadbackImage mImageOut;
		ObservedSurface& mDevice;
		RenderingContext mContext;
	};
}

TEST_F(DDrawPresentation, TracksClientMovementClippingAndResize)
{
	ASSERT_NO_FATAL_FAILURE(capture(true));
	ASSERT_NO_FATAL_FAILURE(checkFrame(40, 50, 48, 32));
	mContext.resize(0, 0);
	ASSERT_TRUE(SetWindowPos(mWindow, nullptr, 75, 90, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE));
	ASSERT_NO_FATAL_FAILURE(capture(true));
	ASSERT_NO_FATAL_FAILURE(checkFrame(75, 90, 48, 32));
	ASSERT_TRUE(SetWindowPos(mWindow, nullptr, -1, 50, 51, 35, SWP_NOACTIVATE));
	mContext.resize(51, 35);
	ASSERT_NO_FATAL_FAILURE(capture(true));
	ASSERT_NO_FATAL_FAILURE(checkFrame(-1, 50, 51, 35));
	ASSERT_TRUE(SetWindowPos(mWindow, nullptr, 60, 40, 37, 23, SWP_NOACTIVATE));
	mContext.resize(37, 23);
	ASSERT_NO_FATAL_FAILURE(capture(true));
	ASSERT_NO_FATAL_FAILURE(checkFrame(60, 40, 37, 23));

	mContext.drawDebugText(3, 2, L"DD");
	ASSERT_NO_FATAL_FAILURE(capture(false));
	EXPECT_TRUE(ReadbackRectAllBlack(mImageOut, 0, 0, 37, 23));
	EXPECT_EQ(RGB(0, 0, 0), mDevice.mSourcePixel);
	HDC dc = GetDC(mWindow);
	ASSERT_NE(nullptr, dc);
	ScopeExit release([&]() { ReleaseDC(mWindow, dc); });
	bool visible = false;
	for (LONG y = 2; y < 23 && !visible; ++y)
	{
		for (LONG x = 3; x < 37 && !visible; ++x)
		{
			visible = RGB(255, 255, 255) == GetPixel(dc, x, y);
		}
	}
	EXPECT_TRUE(visible);
}

TEST_F(DDrawPresentation, RejectsMissingAndWrongColorPatterns)
{
	ASSERT_NO_FATAL_FAILURE(capture(true));
	ASSERT_TRUE(MatchesPattern(mImageOut));
	ASSERT_NO_FATAL_FAILURE(capture(false));
	EXPECT_FALSE(MatchesPattern(mImageOut));
	RGBAInfo red(255, 0, 0);
	mImage.setPixel(1, 1, red);
	ASSERT_NO_FATAL_FAILURE(capture(true));
	EXPECT_TRUE(ReadbackPixelEquals(mImageOut, 1, 1, 255, 0, 0, 255));
	EXPECT_FALSE(MatchesPattern(mImageOut));
}

TEST_F(DDrawPresentation, DetectsWrongSourceEvenWhenCaptureAndBltSucceed)
{
	ASSERT_NO_FATAL_FAILURE(capture(true));
	ASSERT_NO_FATAL_FAILURE(checkFrame(40, 50, 48, 32));
	mDevice.mSubstituteSource = true;
	ASSERT_NO_FATAL_FAILURE(capture(true));
	EXPECT_TRUE(ReadbackPixelEquals(mImageOut, 1, 1, 255, 0, 255, 255));
	EXPECT_EQ(RGB(255, 0, 255), mDevice.mSourcePixel);
	HDC dc = GetDC(mWindow);
	ASSERT_NE(nullptr, dc);
	ScopeExit release([&]() { ReleaseDC(mWindow, dc); });
	EXPECT_EQ(RGB(0, 0, 0), GetPixel(dc, 1, 1));
	EXPECT_NE(mDevice.mSourcePixel, GetPixel(dc, 1, 1));
}

TEST_F(DDrawPresentation, ResizeDoesNotPublishAnObsoleteSurface)
{
	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mContext.beginFrame();
	submit(0, 0);
	mContext.present();
	ASSERT_TRUE(mDevice.mLocked);
	ASSERT_TRUE(SetWindowPos(mWindow, nullptr, 50, 40, 56, 40, SWP_NOACTIVATE));
	mContext.resize(56, 40);
	EXPECT_FALSE(mDevice.mLocked);
	mContext.endFrame();
	EXPECT_EQ(FramePresentStatus::Failed, mContext.lastFrameTiming().status);
	EXPECT_EQ(0U, mDevice.mCalls);
	EXPECT_FALSE(mContext.takeLastReadback(mImageOut));
	mContext.beginFrame();
	mContext.present();
	mContext.endFrame();
	EXPECT_EQ(FramePresentStatus::Succeeded, mContext.lastFrameTiming().status);
	EXPECT_EQ(1U, mDevice.mCalls);
	EXPECT_FALSE(mContext.takeLastReadback(mImageOut));

	ASSERT_EQ(ReadbackRequestResult::Accepted, mContext.requestNextFrameReadback());
	mContext.resize(0xffffffffU, 1);
	EXPECT_EQ(nullptr, mContext.nativeWindowHandle());
	EXPECT_EQ(ReadbackRequestResult::Unavailable, mContext.requestNextFrameReadback());
	EXPECT_FALSE(mContext.takeLastReadback(mImageOut));
}
