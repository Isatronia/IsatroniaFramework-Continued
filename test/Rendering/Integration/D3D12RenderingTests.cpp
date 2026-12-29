//--------------------------------------------------------------------------------------
// File: D3D12RenderingTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "Isatronia/Rendering/D3D12Backend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/CrossfadeReference.h"
#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/SyntheticImageBuilder.h"
#include "Support/TestApps.h"

namespace
{
	namespace Framework = Isatronia::Framework;
	namespace Rendering = Isatronia::Rendering;
	namespace Resource = Isatronia::Resource;
	using Isatronia::TestSupport::CreateManagedSolidImage;
	using Isatronia::TestSupport::HasWhitePixelInRect;
	using Isatronia::TestSupport::IsDebugLayerClean;
	using Isatronia::TestSupport::PixelRgba;
	using Isatronia::TestSupport::PixelsEqual;
	using Isatronia::TestSupport::PixelsNear;
	using Isatronia::TestSupport::PopulateSolidImage;
	using Isatronia::TestSupport::ReadPixel;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::ScopedImageManager;
	using Isatronia::TestSupport::TestD3D12App;
	using Isatronia::TestSupport::TimingRecordFailed;
	using Isatronia::TestSupport::TimingRecordSucceeded;
} // namespace

TEST(D3D12Rendering, AsymmetricRgbaFixedRepeatStretch)
{
	ScopedImageManager imageManager;
	TestD3D12App app(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	app.initialize();

	const PixelRgba pattern[16] = {
		{ 255,   0,   0, 255 }, { 220,  40,  10, 255 }, {  30, 210,  20, 255 }, {   0, 255,   0, 255 },
		{ 200,  10,  50, 255 }, { 180,  90,  30, 255 }, {  60, 170,  80, 255 }, {  15, 220,  60, 255 },
		{  40,  30, 210, 255 }, {  80,  60, 190, 255 }, { 190, 160,  40, 255 }, { 210, 200,  20, 255 },
		{   0,   0, 255, 255 }, {  20,  40, 230, 255 }, { 230, 210,  30, 255 }, { 255, 255,   0, 255 }
	};

	const size_t imgId = Resource::ImageManager::alloc();
	Framework::ObserverPtr<Resource::Image> img = Resource::ImageManager::get(imgId);
	Resource::ImageInfo info;
	info.setSize(POINT{ 4, 4 });
	info.setColorDepth(32);
	info.setBitCnt(4);
	info.setRGBA(true);
	std::vector<Resource::RGBAInfo> pixels;
	pixels.reserve(16);
	for (size_t idx = 0; idx < 16; ++idx)
	{
		pixels.emplace_back(pattern[idx].r, pattern[idx].g, pattern[idx].b, pattern[idx].a);
	}
	img->setImage(&info, std::move(pixels));
	img->setLoadState(true);

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ img, RECT{ 0, 0, 4, 4 }, Rendering::ScaleMode::Fixed });
	app.submit(Rendering::RenderCommand2D{ img, RECT{ 156, 116, 160, 120 }, Rendering::ScaleMode::Fixed });
	app.submit(Rendering::RenderCommand2D{ img, RECT{ 16, 20, 20, 24 }, Rendering::ScaleMode::Fixed });
	app.submit(Rendering::RenderCommand2D{ img, RECT{ 32, 16, 44, 28 }, Rendering::ScaleMode::Repeat });
	app.submit(Rendering::RenderCommand2D{ img, RECT{ 80, 16, 112, 48 }, Rendering::ScaleMode::Stretch });
	app.present();
	app.endFrame();

	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));
	Rendering::ReadbackImage rb;
	ASSERT_TRUE(app.takeLastReadback(rb));
	const PixelRgba black{ 0, 0, 0, 255 };

	ASSERT_EQ(160U, rb.width);
	ASSERT_EQ(120U, rb.height);
	ASSERT_EQ(160U * 120U * 4U, rb.rgbaPixels.size());
	EXPECT_EQ(app.lastFrameTiming().frameIndex, rb.frameIndex);
	for (unsigned __int32 x = 0; x < 4; ++x)
	{
		EXPECT_TRUE(PixelsEqual(pattern[x], ReadPixel(rb, x, 0)));
		EXPECT_TRUE(PixelsEqual(pattern[12 + x], ReadPixel(rb, 156 + x, 119)));
	}
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 159, 0)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 0, 119)));

	// Fixed mode.
	for (unsigned __int32 dy = 0; dy < 4; ++dy)
	{
		for (unsigned __int32 dx = 0; dx < 4; ++dx)
		{
			EXPECT_TRUE(PixelsEqual(pattern[dy * 4 + dx], ReadPixel(rb, 16 + dx, 20 + dy)));
		}
	}
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 15, 20)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 20, 20)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 16, 19)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 16, 24)));

	// Repeat mode.
	for (unsigned __int32 dy = 0; dy < 12; ++dy)
	{
		for (unsigned __int32 dx = 0; dx < 12; ++dx)
		{
			EXPECT_TRUE(PixelsEqual(pattern[(dy % 4) * 4 + (dx % 4)], ReadPixel(rb, 32 + dx, 16 + dy)));
		}
	}
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 31, 16)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 44, 16)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 32, 15)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, 32, 28)));

	// Stretch mode.
	const PixelRgba tl = ReadPixel(rb, 80, 16);
	const PixelRgba tr = ReadPixel(rb, 111, 16);
	const PixelRgba bl = ReadPixel(rb, 80, 47);
	const PixelRgba br = ReadPixel(rb, 111, 47);
	EXPECT_TRUE(200 < tl.r && 50 > tl.g && 50 > tl.b);
	EXPECT_TRUE(50 > tr.r && 200 < tr.g && 50 > tr.b);
	EXPECT_TRUE(50 > bl.r && 50 > bl.g && 200 < bl.b);
	EXPECT_TRUE(200 < br.r && 200 < br.g && 50 > br.b);

	const PixelRgba mid = ReadPixel(rb, 95, 31);
	EXPECT_TRUE(0 < mid.r && 0 < mid.g && 0 < mid.b);
	EXPECT_FALSE(PixelsEqual(pattern[5], mid));
	EXPECT_FALSE(PixelsEqual(pattern[6], mid));
	EXPECT_FALSE(PixelsEqual(pattern[9], mid));
	EXPECT_FALSE(PixelsEqual(pattern[10], mid));
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(D3D12Rendering, ReadbackPacksShortAndPaddedRows)
{
	ScopedImageManager imageManager;
	const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 64, 3,
		nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	ASSERT_NE(nullptr, window);
	ScopeExit cleanup([window]() { DestroyWindow(window); });
	Rendering::RenderingContext context(std::make_unique<Rendering::D3D12Backend>());
	context.initialize(window, 64, 3);

	const size_t id = CreateManagedSolidImage(1, 1, 211, 79, 43, 255);
	Framework::ObserverPtr<Resource::Image> image = Resource::ImageManager::get(id);
	const PixelRgba color{ 211, 79, 43, 255 };
	const PixelRgba black{ 0, 0, 0, 255 };
	for (const LONG _WIDTH : { 1, 2, 3, 4, 5, 6, 7, 63, 64, 65 })
	{
		SCOPED_TRACE(_WIDTH);
		context.resize(_WIDTH, 3);
		ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.submit({ image, RECT{ 0, 0, _WIDTH, 1 }, Rendering::ScaleMode::Repeat });
		context.submit({ image, RECT{ _WIDTH - 1, 2, _WIDTH, 3 }, Rendering::ScaleMode::Fixed });
		context.present();
		context.endFrame();
		ASSERT_TRUE(TimingRecordSucceeded(context.lastFrameTiming()));

		Rendering::ReadbackImage result;
		ASSERT_TRUE(context.takeLastReadback(result));
		ASSERT_EQ(static_cast<unsigned __int32>(_WIDTH), result.width);
		ASSERT_EQ(3U, result.height);
		ASSERT_EQ(result.width * 3U * 4U, result.rgbaPixels.size());
		for (unsigned __int32 x = 0; x < result.width; ++x)
		{
			SCOPED_TRACE(x);
			EXPECT_TRUE(PixelsEqual(color, ReadPixel(result, x, 0)));
			EXPECT_TRUE(PixelsEqual(black, ReadPixel(result, x, 1)));
			EXPECT_TRUE(PixelsEqual(result.width == x + 1 ? color : black, ReadPixel(result, x, 2)));
		}
	}
}

TEST(D3D12Rendering, StraightAlphaBlending)
{
	ScopedImageManager imageManager;
	TestD3D12App app(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	app.initialize();

	const size_t redId = CreateManagedSolidImage(16, 16, 255, 0, 0, 255);
	const size_t blueHalfId = CreateManagedSolidImage(16, 16, 0, 0, 255, 128);
	const size_t greenZeroId = CreateManagedSolidImage(16, 16, 0, 255, 0, 0);

	Framework::ObserverPtr<Resource::Image> redImg = Resource::ImageManager::get(redId);
	Framework::ObserverPtr<Resource::Image> blueHalfImg = Resource::ImageManager::get(blueHalfId);
	Framework::ObserverPtr<Resource::Image> greenZeroImg = Resource::ImageManager::get(greenZeroId);

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ redImg, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
	app.submit(Rendering::RenderCommand2D{ blueHalfImg, RECT{ 14, 14, 30, 30 }, Rendering::ScaleMode::Fixed });
	app.submit(Rendering::RenderCommand2D{ greenZeroImg, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
	app.submit(Rendering::RenderCommand2D{ greenZeroImg, RECT{ 40, 40, 56, 56 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();

	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));
	Rendering::ReadbackImage rb;
	ASSERT_TRUE(app.takeLastReadback(rb));

	EXPECT_TRUE(PixelsEqual(PixelRgba{ 255, 0, 0, 255 }, ReadPixel(rb, 11, 11)));
	EXPECT_TRUE(PixelsNear(PixelRgba{ 127, 0, 128, 255 }, ReadPixel(rb, 18, 18), 3));
	EXPECT_TRUE(PixelsNear(PixelRgba{ 0, 0, 128, 255 }, ReadPixel(rb, 28, 28), 3));
	EXPECT_TRUE(PixelsEqual(PixelRgba{ 0, 0, 0, 255 }, ReadPixel(rb, 48, 48)));
	EXPECT_TRUE(IsDebugLayerClean(app));
}

namespace
{
	using Isatronia::TestSupport::ReferenceCrossfade;
	using Isatronia::TestSupport::Rgba8;

	void ExpectCrossfadePixel(const Rendering::ReadbackImage& _IMAGE, unsigned __int32 _X,
		unsigned __int32 _Y, const Rgba8& _EXPECTED)
	{
		ASSERT_LT(_X, _IMAGE.width);
		ASSERT_LT(_Y, _IMAGE.height);
		ASSERT_EQ(_IMAGE.width * _IMAGE.height * 4U, _IMAGE.rgbaPixels.size());
		const PixelRgba actual = ReadPixel(_IMAGE, _X, _Y);
		std::cout << "BGRA8_UNORM frame=" << _IMAGE.frameIndex << " xy=" << _X << "," << _Y
			<< " RGB expected=" << +_EXPECTED[0] << "," << +_EXPECTED[1] << "," << +_EXPECTED[2]
			<< " actual=" << +actual.r << "," << +actual.g << "," << +actual.b << "\n";
		// UNORM conversion and hardware blending may round RGB by one code. The target stays opaque.
		EXPECT_NEAR(_EXPECTED[0], actual.r, 1);
		EXPECT_NEAR(_EXPECTED[1], actual.g, 1);
		EXPECT_NEAR(_EXPECTED[2], actual.b, 1);
		EXPECT_EQ(_EXPECTED[3], actual.a);
	}

	void SetTestPixel(Resource::Image& _IMAGE, unsigned __int32 _X, const Rgba8& _RGBA)
	{
		Resource::RGBAInfo pixel(_RGBA[0], _RGBA[1], _RGBA[2], _RGBA[3]);
		_IMAGE.setPixel(_X, 0, pixel);
	}
}

TEST(D3D12Rendering, CrossfadeMatchesReferenceAndRestoresSpritePipeline)
{
	using Isatronia::TestSupport::g_crossfadeCases;
	constexpr unsigned __int32 width = static_cast<unsigned __int32>(std::size(g_crossfadeCases));
	ScopedImageManager imageManager;
	const size_t firstId = CreateManagedSolidImage(width, 1, 0, 0, 0, 0);
	const size_t secondId = CreateManagedSolidImage(width, 1, 0, 0, 0, 0);
	const size_t backgroundId = CreateManagedSolidImage(width, 1, 0, 0, 0, 0);
	const size_t markerId = CreateManagedSolidImage(1, 1, 0, 255, 0, 128);
	const auto first = Resource::ImageManager::get(firstId);
	const auto second = Resource::ImageManager::get(secondId);
	const auto background = Resource::ImageManager::get(backgroundId);
	const auto marker = Resource::ImageManager::get(markerId);
	for (unsigned __int32 x = 0; x < width; ++x)
	{
		SetTestPixel(*first, x, g_crossfadeCases[x].first);
		SetTestPixel(*second, x, g_crossfadeCases[x].second);
		SetTestPixel(*background, x, g_crossfadeCases[x].background);
	}

	TestD3D12App app(GetModuleHandleW(nullptr));
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });
	app.initialize();
	Rendering::IRenderingContext& context = app.renderingContext();
	const RECT row{ 2, 3, 122, 40 };
	unsigned __int64 frame = 0;
	for (double _P : Isatronia::TestSupport::g_crossfadeProgress)
	{
		SCOPED_TRACE(_P);
		std::cout << "progress=" << _P << " RGB tolerance=1 alpha tolerance=0\n";
		ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		context.submit({ background, row });
		ASSERT_TRUE(context.submit({ first, second, _P }, row));
		context.submit({ marker, { 2, 4, 3, 5 } });
		ASSERT_TRUE(context.submit({ second, first, _P }, { 2, 5, 2, 5 }));
		context.drawDebugText(16, 16, L"A");
		context.present();
		context.endFrame();
		ASSERT_TRUE(TimingRecordSucceeded(context.lastFrameTiming()));
		Rendering::ReadbackImage result;
		ASSERT_TRUE(context.takeLastReadback(result));
		ASSERT_EQ(++frame, result.frameIndex);
		ASSERT_EQ(context.lastFrameTiming().frameIndex, result.frameIndex);
		ASSERT_EQ(160U, result.width);
		ASSERT_EQ(120U, result.height);
		ASSERT_EQ(160U * 120U * 4U, result.rgbaPixels.size());
		for (unsigned __int32 x = 0; x < width; ++x)
		{
			SCOPED_TRACE(x);
			const Isatronia::TestSupport::CrossfadeCase& sample = g_crossfadeCases[x];
			ExpectCrossfadePixel(result, x + 2, 3, ReferenceCrossfade(sample.first, sample.second, sample.background, _P));
			ExpectCrossfadePixel(result, x + 2, 5, ReferenceCrossfade(sample.second, sample.first, { 0, 0, 0, 255 }, _P));
		}
		EXPECT_TRUE(PixelsEqual(PixelRgba{ 0, 0, 0, 255 }, ReadPixel(result, 2 + width, 3)));
		EXPECT_TRUE(PixelsNear(PixelRgba{ 0, 128, 0, 255 }, ReadPixel(result, 2, 4), 1));
		EXPECT_TRUE(HasWhitePixelInRect(result, 16, 16, 31, 31));
	}
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(D3D12Rendering, CrossfadeReusesBothTexturesAndRefreshesOnlyChangedInput)
{
	const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 64, 64,
		nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	ASSERT_NE(nullptr, window);
	ScopeExit cleanup([window]() { DestroyWindow(window); });
	Resource::Image first, second, replacement;
	PopulateSolidImage(first, 1, 1, 255, 0, 0, 255);
	PopulateSolidImage(second, 1, 1, 0, 0, 255, 255);
	PopulateSolidImage(replacement, 1, 1, 255, 255, 255, 255);
	ASSERT_EQ(0U, first.getId());
	ASSERT_EQ(0U, second.getId());

	auto backend = std::make_unique<Rendering::D3D12Backend>();
	const Rendering::D3D12Backend& device = *backend;
	Rendering::RenderingContext context(std::move(backend));
	context.initialize(window, 64, 64);
	Rendering::Crossfade pair{ Framework::ObserverPtr<Resource::Image>(&first),
		Framework::ObserverPtr<Resource::Image>(&second) };
	unsigned __int64 frame = 0;
	const auto draw = [&](double progress, unsigned __int64 uploads, const Rgba8& expected)
	{
		pair.progress = progress;
		ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		context.beginFrame();
		ASSERT_TRUE(context.submit(pair, {}));
		context.present();
		context.endFrame();
		ASSERT_TRUE(TimingRecordSucceeded(context.lastFrameTiming()));
		Rendering::ReadbackImage result;
		ASSERT_TRUE(context.takeLastReadback(result));
		ASSERT_EQ(++frame, result.frameIndex);
		std::cout << "progress=" << progress << " uploads=" << device.imageUploadCount() << " ";
		EXPECT_EQ(uploads, device.imageUploadCount());
		ExpectCrossfadePixel(result, 0, 0, expected);
	};

	draw(0.0, 2, { 255, 0, 0, 255 });
	draw(0.25, 2, { 191, 0, 64, 255 });
	draw(1.0, 2, { 0, 0, 255, 255 });
	SetTestPixel(first, 0, { 0, 255, 0, 255 });
	draw(0.5, 3, { 0, 128, 128, 255 });
	SetTestPixel(second, 0, { 255, 0, 0, 128 });
	draw(0.5, 4, { 64, 128, 0, 255 });
	pair.first = Framework::ObserverPtr<Resource::Image>(&replacement);
	draw(0.5, 5, { 192, 128, 128, 255 });
	pair.second = Framework::ObserverPtr<Resource::Image>(&first);
	draw(0.5, 5, { 128, 255, 128, 255 });
	pair.first = pair.second;
	draw(0.5, 5, { 0, 255, 0, 255 });
}

namespace
{
	// Only the rendering test thread arms this counter, and only across renderFrame().
	thread_local size_t g_failAllocation = 0;
	thread_local bool g_signaled = false;

	HRESULT ArmFailureAfterSignal(ID3D12CommandQueue* _QUEUE, ID3D12Fence* _FENCE, UINT64 _VALUE) noexcept
	{
		const HRESULT hr = _QUEUE->Signal(_FENCE, _VALUE);
		if (FAILED(hr) || 0 == g_failAllocation)
		{
			return hr;
		}
		// Finish GPU work first so even a regression cannot release an in-flight upload.
		const HRESULT wait = _FENCE->SetEventOnCompletion(_VALUE, nullptr);
		if (SUCCEEDED(wait))
		{
			g_signaled = true;
			g_failAllocation = 1;
		}
		return wait;
	}
} // namespace

void* operator new(size_t _SIZE)
{
	// MSVC checked iterators allocate a two-pointer proxy in noexcept constructors.
	// Exclude that size during Debug recording only. Check every allocation after Signal.
	const bool proxy = 0 != _ITERATOR_DEBUG_LEVEL && 2 * sizeof(void*) == _SIZE && !g_signaled;
	if (0 != g_failAllocation && !proxy && 0 == --g_failAllocation)
	{
		throw std::bad_alloc();
	}
	if (void* memory = std::malloc(0 == _SIZE ? 1 : _SIZE))
	{
		return memory;
	}
	throw std::bad_alloc();
}

void operator delete(void* _MEMORY) noexcept
{
	std::free(_MEMORY);
}

void operator delete(void* _MEMORY, size_t) noexcept
{
	std::free(_MEMORY);
}

TEST(D3D12Rendering, CrossfadeRecoversFromAllocationFailuresWithoutLosingDescriptors)
{
	using Framework::ObserverPtr;
	using Resource::Image;
	const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 64, 64,
		nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	ASSERT_NE(nullptr, window);
	ScopeExit cleanup([window]() { DestroyWindow(window); });
	Rendering::D3D12Device device;
	Rendering::D3D12FrameRing frames(ArmFailureAfterSignal);
	Rendering::D3D12Renderer renderer;
	ScopeExit stop([&]()
	{
		g_failAllocation = 0;
		g_signaled = false;
		frames.shutdown(device.commandQueue());
	});
	ASSERT_TRUE(device.initialize(window, 64, 64));
	ASSERT_TRUE(frames.initialize(device.device(), Rendering::D3D12Device::BufferCount));
	ASSERT_TRUE(renderer.initialize(device, frames));

	constexpr size_t count = Rendering::D3D12Renderer::MaxDescriptors - 1;
	std::vector<Image> images(count);
	for (Image& _IMAGE : images)
	{
		PopulateSolidImage(_IMAGE, 1, 1, 255, 0, 0, 255);
	}
	SetTestPixel(images[1], 0, { 0, 0, 255, 255 });
	Rendering::RenderBatch batch;
	batch.commands.emplace_back(Rendering::CrossfadeCommand{
		{ ObserverPtr<Image>(&images[0]), ObserverPtr<Image>(&images[1]), 0.5 }, {} });
	const unsigned __int32 index = device.currentBackBufferIndex();

	// Fail successive recording allocations until the pair reaches Signal. From then
	// until renderFrame returns, even one allocation would consume the armed failure.
	for (size_t attempt = 1; ; ++attempt)
	{
		SCOPED_TRACE(attempt);
		g_failAllocation = attempt;
		const bool rendered = renderer.renderFrame(device, frames, index, batch.commands, batch.debugTexts);
		const size_t remaining = std::exchange(g_failAllocation, 0);
		const bool signaled = std::exchange(g_signaled, false);
		ASSERT_EQ(rendered, signaled);
		if (rendered)
		{
			ASSERT_EQ(1U, remaining);
			std::cout << "Failed recording attempts before successful Signal: " << attempt - 1 << '\n';
			ASSERT_LT(1U, attempt);
			break;
		}
		ASSERT_EQ(0U, remaining);
		ASSERT_EQ(0ULL, renderer.imageUploadCount());
		ASSERT_FALSE(frames.requiresGpuIdle());
	}
	ASSERT_EQ(2ULL, renderer.imageUploadCount());

	// Reuse the pair and require every other image slot, without an empty frame or a reset.
	for (size_t i = 2; count > i; ++i)
	{
		batch.commands.emplace_back(Rendering::RenderCommand2D{ ObserverPtr<Image>(&images[i]), { 1, 0, 2, 1 } });
	}
	ASSERT_TRUE(renderer.renderFrame(device, frames, index, batch.commands, batch.debugTexts, true));
	EXPECT_EQ(count, renderer.imageUploadCount());
	Rendering::ReadbackImage result;
	ASSERT_TRUE(renderer.consumeReadback(device, frames, result));
	ExpectCrossfadePixel(result, 0, 0, { 128, 0, 128, 255 });
	ExpectCrossfadePixel(result, 1, 0, { 255, 0, 0, 255 });
}

TEST(D3D12Rendering, CrossfadeReclaimsDescriptorsWithoutReadbackOrEmptyFrame)
{
	using Framework::ObserverPtr;
	using Resource::Image;
	constexpr size_t count = Rendering::D3D12Renderer::MaxDescriptors;
	std::vector<Image> images(count);
	for (Image& _IMAGE : images)
	{
		PopulateSolidImage(_IMAGE, 1, 1, 0, 255, 0, 255);
	}
	SetTestPixel(images[count - 2], 0, { 255, 0, 0, 255 });
	SetTestPixel(images.back(), 0, { 0, 0, 255, 255 });
	TestD3D12App app(GetModuleHandleW(nullptr));
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });
	app.initialize();
	Rendering::IRenderingContext& context = app.renderingContext();

	// The atlas and 511 pairs leave one free descriptor for the next pair.
	context.beginFrame();
	for (size_t i = 0; count - 2 > i; i += 2)
	{
		ASSERT_TRUE(context.submit({ ObserverPtr<Image>(&images[i]), ObserverPtr<Image>(&images[i + 1]), 0.5 }, {}));
	}
	context.present();
	context.endFrame();
	ASSERT_TRUE(TimingRecordSucceeded(context.lastFrameTiming()));

	Rendering::Crossfade pair{ ObserverPtr<Image>(&images[count - 2]), ObserverPtr<Image>(&images.back()), 0.5 };
	context.beginFrame();
	ASSERT_TRUE(context.submit(pair, {}));
	context.present();
	context.endFrame();
	ASSERT_TRUE(TimingRecordSucceeded(context.lastFrameTiming()));

	context.beginFrame();
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	pair.progress = 0.25;
	ASSERT_TRUE(context.submit(pair, {}));
	context.present();
	context.endFrame();
	ASSERT_TRUE(TimingRecordSucceeded(context.lastFrameTiming()));
	Rendering::ReadbackImage result;
	ASSERT_TRUE(context.takeLastReadback(result));
	ASSERT_EQ(3ULL, result.frameIndex);
	ExpectCrossfadePixel(result, 0, 0, { 191, 0, 64, 255 });
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(D3D12Rendering, CrossfadeStreamsRevisionsAcrossDescriptorCapacity)
{
	using Framework::ObserverPtr;
	using Resource::Image;
	// Three generations of 171 pairs exceed the heap by three image descriptors.
	constexpr size_t pairs = Rendering::D3D12Renderer::MaxDescriptors / 6 + 1;
	std::vector<Image> images(2 * pairs);
	for (Image& _IMAGE : images)
	{
		PopulateSolidImage(_IMAGE, 1, 1, 0, 0, 0, 255);
	}
	TestD3D12App app(GetModuleHandleW(nullptr));
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });
	app.initialize();
	Rendering::IRenderingContext& context = app.renderingContext();
	for (unsigned __int32 frame = 1; 4 >= frame; ++frame)
	{
		SCOPED_TRACE(frame);
		context.beginFrame();
		if (4 == frame)
		{
			ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
		}
		const unsigned __int8 green = static_cast<unsigned __int8>(frame * 32);
		for (size_t i = 0; pairs > i; ++i)
		{
			Image& a = images[2 * i];
			Image& b = images[2 * i + 1];
			SetTestPixel(a, 0, { 255, green, 0, 255 });
			SetTestPixel(b, 0, { 0, green, 255, 255 });
			const LONG x = static_cast<LONG>(i % 64);
			const LONG y = static_cast<LONG>(i / 64);
			ASSERT_TRUE(context.submit({ ObserverPtr<Image>(&a), ObserverPtr<Image>(&b), 0.5 }, { x, y, x + 1, y + 1 }));
		}
		context.present();
		context.endFrame();
		ASSERT_TRUE(TimingRecordSucceeded(context.lastFrameTiming()));
	}
	Rendering::ReadbackImage result;
	ASSERT_TRUE(context.takeLastReadback(result));
	ASSERT_EQ(4ULL, result.frameIndex);
	ExpectCrossfadePixel(result, 0, 0, { 128, 128, 128, 255 });
	ExpectCrossfadePixel(result, (pairs - 1) % 64, (pairs - 1) / 64, { 128, 128, 128, 255 });
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(D3D12Rendering, CrossfadeRollsBackWhenSecondDescriptorDoesNotFit)
{
	using Framework::ObserverPtr;
	using Resource::Image;
	constexpr size_t count = Rendering::D3D12Renderer::MaxDescriptors;
	std::vector<Image> images(count);
	for (Image& _IMAGE : images)
	{
		PopulateSolidImage(_IMAGE, 1, 1, 255, 0, 0, 255);
	}
	SetTestPixel(images.back(), 0, { 0, 0, 255, 255 });
	const Rendering::Crossfade pair{ ObserverPtr<Image>(&images[count - 2]), ObserverPtr<Image>(&images.back()), 0.5 };
	TestD3D12App app(GetModuleHandleW(nullptr));
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });
	app.initialize();
	Rendering::IRenderingContext& context = app.renderingContext();
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	context.beginFrame();
	// The font atlas owns one slot. Leave only one free slot for the pair.
	for (size_t i = 0; count - 2 > i; ++i)
	{
		context.submit({ ObserverPtr<Image>(&images[i]), {} });
	}
	ASSERT_TRUE(context.submit(pair, {}));
	context.present();
	context.endFrame();
	ASSERT_TRUE(TimingRecordFailed(context.lastFrameTiming()));
	Rendering::ReadbackImage result;
	EXPECT_FALSE(context.takeLastReadback(result));

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	context.beginFrame();
	ASSERT_TRUE(context.submit(pair, {}));
	context.present();
	context.endFrame();
	ASSERT_TRUE(TimingRecordSucceeded(context.lastFrameTiming()));
	ASSERT_TRUE(context.takeLastReadback(result));
	EXPECT_EQ(2ULL, result.frameIndex);
	ExpectCrossfadePixel(result, 0, 0, { 128, 0, 128, 255 });
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(D3D12Rendering, ResourceIdReuseAndRevisionInvalidation)
{
	ScopedImageManager imageManager;
	TestD3D12App app(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	app.initialize();
	Resource::ImageManager::clear();

	const PixelRgba red{ 255, 0, 0, 255 };
	const PixelRgba green{ 0, 255, 0, 255 };
	const PixelRgba blue{ 0, 0, 255, 255 };
	const PixelRgba magenta{ 255, 0, 255, 255 };
	const PixelRgba cyan{ 0, 255, 255, 255 };
	const PixelRgba black{ 0, 0, 0, 255 };

	// 1. Solid Red 8x8.
	const size_t id = CreateManagedSolidImage(8, 8, 255, 0, 0, 255);
	Framework::ObserverPtr<Resource::Image> img = Resource::ImageManager::get(id);
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ img, RECT{ 10, 10, 18, 18 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));
	Rendering::ReadbackImage rb1;
	ASSERT_TRUE(app.takeLastReadback(rb1));
	EXPECT_TRUE(PixelsEqual(red, ReadPixel(rb1, 10, 10)));
	EXPECT_TRUE(PixelsEqual(red, ReadPixel(rb1, 12, 13)));

	// 2. Single-pixel setPixel(2, 3, Green) + out-of-bounds setPixel(8, 0, Blue).
	const unsigned __int64 revRed = img->getRevision();
	Resource::RGBAInfo pxGreen(0, 255, 0, 255);
	img->setPixel(2, 3, pxGreen);
	const unsigned __int64 revGreen = img->getRevision();
	EXPECT_GT(revGreen, revRed);
	Resource::RGBAInfo pxBlue(0, 0, 255, 255);
	img->setPixel(8, 0, pxBlue);
	EXPECT_EQ(revGreen, img->getRevision());

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ img, RECT{ 10, 10, 18, 18 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));
	Rendering::ReadbackImage rb2;
	ASSERT_TRUE(app.takeLastReadback(rb2));
	EXPECT_TRUE(PixelsEqual(green, ReadPixel(rb2, 12, 13)));
	EXPECT_TRUE(PixelsEqual(red, ReadPixel(rb2, 10, 10)));

	// 3. Release id and reuse same id with Blue 8x8.
	const unsigned __int64 revBeforeRelease = img->getRevision();
	Resource::ImageManager::release(id);
	const size_t reusedId = CreateManagedSolidImage(8, 8, 0, 0, 255, 255);
	EXPECT_EQ(id, reusedId);
	Framework::ObserverPtr<Resource::Image> reusedImg = Resource::ImageManager::get(reusedId);
	EXPECT_GT(reusedImg->getRevision(), revBeforeRelease);

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ reusedImg, RECT{ 10, 10, 18, 18 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));
	Rendering::ReadbackImage rb3;
	ASSERT_TRUE(app.takeLastReadback(rb3));
	EXPECT_TRUE(PixelsEqual(blue, ReadPixel(rb3, 10, 10)));
	EXPECT_TRUE(PixelsEqual(blue, ReadPixel(rb3, 12, 13)));

	// 4. Dimension change on same id: 8x8 -> 12x6 Magenta.
	PopulateSolidImage(*reusedImg, 12, 6, 255, 0, 255, 255);
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ reusedImg, RECT{ 10, 10, 22, 16 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));
	Rendering::ReadbackImage rb4;
	ASSERT_TRUE(app.takeLastReadback(rb4));
	EXPECT_TRUE(PixelsEqual(magenta, ReadPixel(rb4, 20, 14)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb4, 22, 15)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb4, 10, 16)));

	// 5. ImageManager::clear() and re-allocating same id with Cyan 8x8.
	const unsigned __int64 revBeforeClear = reusedImg->getRevision();
	Resource::ImageManager::clear();
	const size_t clearedId = CreateManagedSolidImage(8, 8, 0, 255, 255, 255);
	EXPECT_EQ(reusedId, clearedId);
	Framework::ObserverPtr<Resource::Image> clearedImg = Resource::ImageManager::get(clearedId);
	EXPECT_GT(clearedImg->getRevision(), revBeforeClear);

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ clearedImg, RECT{ 10, 10, 18, 18 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));
	Rendering::ReadbackImage rb5;
	ASSERT_TRUE(app.takeLastReadback(rb5));
	EXPECT_TRUE(PixelsEqual(cyan, ReadPixel(rb5, 10, 10)));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb5, 20, 10)));
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(D3D12Rendering, FailedPresentDiscardAndLifetime)
{
	const PixelRgba black{ 0, 0, 0, 255 };
	const PixelRgba blue{ 0, 0, 255, 255 };

	TestD3D12App app(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	// Phase 1: pre-init failed present discards Image A before destruction.
	std::unique_ptr<Resource::Image> imgA = std::make_unique<Resource::Image>();
	imgA->setId(90001);
	PopulateSolidImage(*imgA, 16, 16, 0, 255, 0, 255);
	Framework::ObserverPtr<Resource::Image> obsA(imgA);

	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ obsA, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	const Rendering::FrameTimingRecord preInitFailRec = app.lastFrameTiming();
	EXPECT_TRUE(TimingRecordFailed(preInitFailRec));
	imgA.reset();

	app.initialize();
	std::unique_ptr<Resource::Image> imgB = std::make_unique<Resource::Image>();
	imgB->setId(90002);
	PopulateSolidImage(*imgB, 16, 16, 0, 0, 255, 255);
	Framework::ObserverPtr<Resource::Image> obsB(imgB);

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ obsB, RECT{ 40, 40, 56, 56 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming(), &preInitFailRec.presentCallEndTime));

	Rendering::ReadbackImage rb1;
	ASSERT_TRUE(app.takeLastReadback(rb1));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb1, 12, 12)));
	EXPECT_TRUE(PixelsEqual(blue, ReadPixel(rb1, 42, 42)));
	EXPECT_TRUE(IsDebugLayerClean(app));

	// Phase 2: post-stopRendering failed present discards Image C before destruction.
	app.stopRendering();
	std::unique_ptr<Resource::Image> imgC = std::make_unique<Resource::Image>();
	imgC->setId(90003);
	PopulateSolidImage(*imgC, 16, 16, 0, 255, 0, 255);
	Framework::ObserverPtr<Resource::Image> obsC(imgC);

	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ obsC, RECT{ 10, 10, 26, 26 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	const Rendering::FrameTimingRecord stoppedFailRec = app.lastFrameTiming();
	EXPECT_TRUE(TimingRecordFailed(stoppedFailRec));
	imgC.reset();

	app.reinitializeForTest();
	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.submit(Rendering::RenderCommand2D{ obsB, RECT{ 60, 40, 76, 56 }, Rendering::ScaleMode::Fixed });
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming(), &stoppedFailRec.presentCallEndTime));

	Rendering::ReadbackImage rb2;
	ASSERT_TRUE(app.takeLastReadback(rb2));
	EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb2, 12, 12)));
	EXPECT_TRUE(PixelsEqual(blue, ReadPixel(rb2, 62, 42)));
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(D3D12Rendering, BuiltInAsciiDebugText)
{
	TestD3D12App app(GetModuleHandleW(nullptr), 256, 192);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	app.initialize();

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.drawDebugText(8, 8, L"AB\n\u4E2D");
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));

	Rendering::ReadbackImage rb;
	ASSERT_TRUE(app.takeLastReadback(rb));
	EXPECT_TRUE(HasWhitePixelInRect(rb, 8, 8, 23, 23));
	EXPECT_TRUE(HasWhitePixelInRect(rb, 24, 8, 39, 23));
	EXPECT_TRUE(HasWhitePixelInRect(rb, 8, 24, 23, 39));

	const PixelRgba black{ 0, 0, 0, 255 };
	for (unsigned __int32 y = 8; y <= 23; ++y)
	{
		for (unsigned __int32 x = 48; x <= 63; ++x)
		{
			EXPECT_TRUE(PixelsEqual(black, ReadPixel(rb, x, y)));
		}
	}

	std::wstring allAscii;
	__int32 colCount = 0;
	for (wchar_t ch = 0x20; ch <= 0x7E; ++ch)
	{
		allAscii.push_back(ch);
		++colCount;
		if (12 == colCount)
		{
			allAscii.push_back(L'\n');
			colCount = 0;
		}
	}

	ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
	app.beginFrame();
	app.drawDebugText(8, 8, allAscii);
	app.present();
	app.endFrame();
	EXPECT_TRUE(TimingRecordSucceeded(app.lastFrameTiming()));
	Rendering::ReadbackImage rbAll;
	ASSERT_TRUE(app.takeLastReadback(rbAll));
	EXPECT_TRUE(HasWhitePixelInRect(rbAll, 8, 8, 200, 140));
	EXPECT_TRUE(IsDebugLayerClean(app));
}

TEST(D3D12Rendering, ConcurrentTakeLastReadback)
{
	TestD3D12App app(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&app]() { app.stopRendering(); });

	app.initialize();

	std::atomic<bool> done{ false };
	std::atomic<bool> invalidCapture{ false };
	std::atomic<unsigned __int64> captureCount{ 0 };

	std::thread reader([&app, &done, &invalidCapture, &captureCount]()
	{
		while (!done.load(std::memory_order_acquire))
		{
			Rendering::ReadbackImage localReadback;
			if (app.takeLastReadback(localReadback))
			{
				const size_t expectedBytes = 160u * 120u * 4u;
				if (160U != localReadback.width
					|| 120U != localReadback.height
					|| expectedBytes != localReadback.rgbaPixels.size())
				{
					invalidCapture.store(true, std::memory_order_release);
				}
				captureCount.fetch_add(1, std::memory_order_relaxed);
			}
			std::this_thread::yield();
		}
	});
	ScopeExit joinReader([&done, &reader]()
	{
		done.store(true, std::memory_order_release);
		if (reader.joinable())
		{
			reader.join();
		}
	});

	bool presentOk = true;
	for (__int32 frame = 0; frame < 10; ++frame)
	{
		ASSERT_EQ(Rendering::ReadbackRequestResult::Accepted, app.requestNextFrameReadback());
		app.beginFrame();
		app.present();
		app.endFrame();
		if (Rendering::FramePresentStatus::Succeeded != app.lastFrameTiming().status)
		{
			presentOk = false;
			break;
		}
	}

	done.store(true, std::memory_order_release);
	reader.join();
	std::cout << "CONCURRENT_READBACK captures=" << captureCount.load(std::memory_order_relaxed) << std::endl;

	EXPECT_TRUE(presentOk);
	EXPECT_FALSE(invalidCapture.load(std::memory_order_acquire));
	EXPECT_TRUE(IsDebugLayerClean(app));
}

namespace
{
	class SignalFailureBackend final : public Rendering::D3D12Backend
	{
	public:
		SignalFailureBackend() : D3D12Backend(signal) {}

		void failNextSignal() { _mFailNext = true; }

	private:
		static HRESULT signal(ID3D12CommandQueue* _QUEUE, ID3D12Fence* _FENCE, UINT64 _VALUE) noexcept
		{
			return std::exchange(_mFailNext, false) ? E_FAIL : _QUEUE->Signal(_FENCE, _VALUE);
		}

		inline static thread_local bool _mFailNext = false;
	};

	class ControlledD3D12Backend final : public Rendering::D3D12Backend
	{
	public:
		using D3D12Backend::hasPendingReadback;

	protected:
		HRESULT presentVSync() override
		{
			if (hasPendingReadback())
			{
				++mRecorded;
			}
			return FAILED(mPresentError) ? mPresentError : D3D12Backend::presentVSync();
		}

		bool consumeReadback(Rendering::ReadbackImage& _OUT) override
		{
			++mConsumes;
			return !mFailCapture && D3D12Backend::consumeReadback(_OUT);
		}

	public:
		HRESULT mPresentError = S_OK;
		bool mFailCapture = false;
		unsigned __int32 mRecorded = 0;
		unsigned __int32 mConsumes = 0;
	};
}

TEST(D3D12Rendering, SignalFailureBlocksReadbackUntilResize)
{
	using Rendering::ReadbackRequestResult;
	const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 160, 120,
		nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	ASSERT_NE(nullptr, window);
	ScopeExit cleanup([window]() { DestroyWindow(window); });
	Resource::Image first, second;
	PopulateSolidImage(first, 1, 1, 255, 0, 0, 255);
	PopulateSolidImage(second, 1, 1, 0, 0, 255, 255);
	const Rendering::Crossfade pair{ Framework::ObserverPtr<Resource::Image>(&first),
		Framework::ObserverPtr<Resource::Image>(&second), 0.5 };
	auto backend = std::make_unique<SignalFailureBackend>();
	SignalFailureBackend& device = *backend;
	Rendering::RenderingContext context(std::move(backend));
	context.initialize(window, 160, 120);
	Rendering::ReadbackImage image;
	auto frame = [&]()
	{
		context.beginFrame();
		context.present();
		context.endFrame();
		return context.lastFrameTiming();
	};

	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	ASSERT_TRUE(context.submit(pair, {}));
	device.failNextSignal();
	ASSERT_TRUE(TimingRecordFailed(frame()));
	EXPECT_EQ(0ULL, device.imageUploadCount());
	EXPECT_FALSE(device.isAvailable());
	EXPECT_FALSE(context.takeLastReadback(image));
	for (unsigned __int32 i = 0; i < 2; ++i)
	{
		EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
		EXPECT_TRUE(TimingRecordFailed(frame()));
		EXPECT_FALSE(context.takeLastReadback(image));
	}

	context.resize(0, 0);
	context.resize(160, 120);
	EXPECT_EQ(window, context.nativeWindowHandle());
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	context.resize(192, 128);
	ASSERT_TRUE(device.isAvailable());
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	EXPECT_EQ(0ULL, device.imageUploadCount());
	EXPECT_FALSE(context.takeLastReadback(image));
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	ASSERT_TRUE(context.submit(pair, {}));
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	EXPECT_EQ(2ULL, device.imageUploadCount());
	ASSERT_TRUE(context.takeLastReadback(image));
	EXPECT_EQ(5ULL, image.frameIndex);
	ExpectCrossfadePixel(image, 0, 0, { 128, 0, 128, 255 });
	EXPECT_EQ(192U, image.width);
	EXPECT_EQ(128U, image.height);
}

TEST(D3D12Rendering, ReadbackFailureIsolationAndRecovery)
{
	using Rendering::ReadbackRequestResult;
	const HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 160, 120,
		nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	ASSERT_NE(nullptr, window);
	ScopeExit cleanup([window]() { DestroyWindow(window); });
	auto backend = std::make_unique<ControlledD3D12Backend>();
	ControlledD3D12Backend& device = *backend;
	Rendering::RenderingContext host(std::move(backend));
	Rendering::IRenderingContext& context = host;
	Rendering::ReadbackImage image;
	auto frame = [&]()
	{
		context.beginFrame();
		context.present();
		const Rendering::FrameTimingRecord record = context.lastFrameTiming();
		context.endFrame();
		EXPECT_EQ(record.frameIndex, context.lastFrameTiming().frameIndex);
		EXPECT_EQ(record.presentCallEndTime, context.lastFrameTiming().presentCallEndTime);
		EXPECT_FALSE(device.hasPendingReadback());
		return record;
	};

	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	EXPECT_THROW(host.initialize(nullptr, 160, 120), std::runtime_error);
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	host.initialize(window, 160, 120);
	host.resize(0, 0);
	ASSERT_TRUE(device.isAvailable());
	host.resize(160, 120);
	ASSERT_TRUE(device.isAvailable());
	EXPECT_TRUE(TimingRecordSucceeded(frame()));
	EXPECT_EQ(0U, device.mRecorded);
	EXPECT_EQ(0U, device.mConsumes);

	// Leave the first successful result unread. The next attempt must invalidate it.
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	EXPECT_EQ(1U, device.mRecorded);
	EXPECT_EQ(1U, device.mConsumes);
	device.mPresentError = E_FAIL;
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	const Rendering::FrameTimingRecord failure = frame();
	EXPECT_TRUE(TimingRecordFailed(failure));
	EXPECT_EQ(E_FAIL, failure.errorCode);
	EXPECT_EQ(2U, device.mRecorded);
	EXPECT_EQ(1U, device.mConsumes);
	EXPECT_FALSE(context.takeLastReadback(image));
	device.mPresentError = S_OK;
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	EXPECT_EQ(2U, device.mRecorded);
	EXPECT_EQ(1U, device.mConsumes);
	EXPECT_FALSE(context.takeLastReadback(image));

	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	device.mFailCapture = true;
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	EXPECT_FALSE(context.takeLastReadback(image));
	device.mFailCapture = false;
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	EXPECT_EQ(4U, device.mRecorded);
	EXPECT_EQ(3U, device.mConsumes);
	EXPECT_FALSE(context.takeLastReadback(image));

	device.mPresentError = DXGI_ERROR_DEVICE_REMOVED;
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	EXPECT_EQ(DXGI_ERROR_DEVICE_REMOVED, frame().errorCode);
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	EXPECT_FALSE(context.takeLastReadback(image));
	host.stop();
	device.mPresentError = S_OK;
	host.initialize(window, 160, 120);
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	host.stop();
	EXPECT_EQ(ReadbackRequestResult::Unavailable, context.requestNextFrameReadback());
	host.initialize(window, 160, 120);
	EXPECT_FALSE(context.takeLastReadback(image));
	ASSERT_TRUE(TimingRecordSucceeded(frame()));
	EXPECT_EQ(6U, device.mRecorded);
	EXPECT_EQ(4U, device.mConsumes);
	EXPECT_FALSE(context.takeLastReadback(image));

	ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
	const Rendering::FrameTimingRecord recovered = frame();
	ASSERT_TRUE(TimingRecordSucceeded(recovered));
	ASSERT_TRUE(context.takeLastReadback(image));
	EXPECT_EQ(11ULL, recovered.frameIndex);
	EXPECT_EQ(recovered.frameIndex, image.frameIndex);
	EXPECT_FALSE(context.takeLastReadback(image));
	EXPECT_EQ(recovered.frameIndex, image.frameIndex);
}
