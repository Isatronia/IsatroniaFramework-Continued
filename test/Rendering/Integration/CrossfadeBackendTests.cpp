//--------------------------------------------------------------------------------------
// File: CrossfadeBackendTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/D3D12Backend.h"
#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Support/CrossfadeReference.h"
#include "Support/ScopeExit.h"
#include "Support/ImageLifetime.h"
#include "Support/TestBackend.h"
#include "Isatronia/Platform/App.h"
#include "Support/SyntheticImageBuilder.h"

#include <array>
#include <bit>
#include <iostream>
#include <memory>
#include <type_traits>
#include <utility>

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::D3D12Backend;
	using Isatronia::Rendering::DDBackend;
	using Isatronia::Rendering::FramePresentStatus;
	using Isatronia::Rendering::ReadbackImage;
	using Isatronia::Rendering::ReadbackRequestResult;
	using Isatronia::Rendering::RenderingContext;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::TestSupport::g_crossfadeCases;
	using Isatronia::TestSupport::PopulateSolidImage;
	using Isatronia::TestSupport::ReferenceCrossfade;
	using Isatronia::TestSupport::Rgba8;
	using Isatronia::TestSupport::ScopeExit;

	class CrossfadeDDraw final : public DDBackend
	{
	protected:
		HRESULT lockSurface(DDSURFACEDESC2& _DESC) override
		{
			const HRESULT hr = DDBackend::lockSurface(_DESC);
			if (SUCCEEDED(hr))
			{
				mFormat = _DESC.ddpfPixelFormat;
			}
			return hr;
		}

	public:
		DDPIXELFORMAT mFormat{};
	};

	void SetPixelAt(Image& _ROW, DWORD _X, const Rgba8& _COLOR)
	{
		RGBAInfo pixel(_COLOR[0], _COLOR[1], _COLOR[2], _COLOR[3]);
		_ROW.setPixel(_X, 0, pixel);
	}

	void CheckPixel(const ReadbackImage& _FRAME, DWORD _X, DWORD _Y, const Rgba8& _EXPECTED, __int32 _RGB_TOLERANCE)
	{
		const BYTE* const actual = _FRAME.rgbaPixels.data() + (_Y * _FRAME.width + _X) * 4;
		std::cout << "frame=" << _FRAME.frameIndex << " xy=" << _X << ',' << _Y
			<< " expected=" << +_EXPECTED[0] << ',' << +_EXPECTED[1] << ',' << +_EXPECTED[2] << ',' << +_EXPECTED[3]
			<< " actual=" << +actual[0] << ',' << +actual[1] << ',' << +actual[2] << ',' << +actual[3] << '\n';
		for (size_t c = 0; 3 > c; ++c)
		{
			EXPECT_NEAR(_EXPECTED[c], actual[c], _RGB_TOLERANCE) << _X << ',' << _Y << " channel " << c;
		}
		EXPECT_EQ(_EXPECTED[3], actual[3]) << _X << ',' << _Y;
	}

	template<typename Backend>
	void CheckFrames()
	{
		constexpr DWORD count = static_cast<DWORD>(std::size(g_crossfadeCases));
		constexpr DWORD width = 32;
		constexpr DWORD height = 16;
		const HWND window = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, 20, 20,
			width, height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		ASSERT_NE(nullptr, window);
		ScopeExit destroy([window]() { DestroyWindow(window); });
		auto backend = std::make_unique<Backend>();
		Backend& device = *backend;
		RenderingContext context(std::move(backend));
		context.initialize(window, width, height);
		ScopeExit stop([&context]() { context.stop(); });

		Image first, second, third, backgrounds, white, wrongSize, marker;
		for (Image* _ROW : { &first, &second, &backgrounds })
		{
			PopulateSolidImage(*_ROW, count, 1, 0, 0, 0, 0);
		}
		for (DWORD x = 0; count > x; ++x)
		{
			SetPixelAt(first, x, g_crossfadeCases[x].first);
			SetPixelAt(second, x, g_crossfadeCases[x].second);
			SetPixelAt(backgrounds, x, g_crossfadeCases[x].background);
		}
		PopulateSolidImage(third, count, 1, 211, 37, 73, 117);
		PopulateSolidImage(white, count, 1, 255, 255, 255, 255);
		PopulateSolidImage(wrongSize, 1, count, 255, 0, 0, 255);
		PopulateSolidImage(marker, 1, 1, 0, 255, 0, 255);

		unsigned __int64 frame = 0;
		const auto draw = [&](Image& a, Image& b, double progress)
		{
			++frame;
			SCOPED_TRACE(frame);
			context.beginFrame();
			ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
			// Equal pixel count but transposed dimensions. Neither input may cover the marker.
			context.submit({ ObserverPtr<Image>(&marker), {} });
			ASSERT_FALSE(context.submit({ ObserverPtr<Image>(&first), ObserverPtr<Image>(&wrongSize), progress }, {}));
			context.submit({ ObserverPtr<Image>(&backgrounds), { 2, 1, 0, 0 } });
			context.submit({ ObserverPtr<Image>(&white), { 2, 2, 0, 0 } });
			for (LONG y = 1; 3 >= y; ++y)
			{
				ASSERT_TRUE(context.submit({ ObserverPtr<Image>(&a), ObserverPtr<Image>(&b), progress }, { 2, y, 0, 0 }));
			}
			context.present();
			context.endFrame();
			ASSERT_EQ(FramePresentStatus::Succeeded, context.lastFrameTiming().status);
			ASSERT_EQ(frame, context.lastFrameTiming().frameIndex);
			ReadbackImage result;
			ASSERT_TRUE(context.takeLastReadback(result));
			ASSERT_EQ(frame, result.frameIndex);
			ASSERT_EQ(width, result.width);
			ASSERT_EQ(height, result.height);
			ASSERT_EQ(width * height * 4, result.rgbaPixels.size());

			constexpr bool software = std::is_same_v<Backend, CrossfadeDDraw>;
			constexpr __int32 tolerance = software ? 0 : 1;
			std::array<BYTE, 3> rgbMax{ 255, 255, 255 };
			if constexpr (software)
			{
				const DDPIXELFORMAT& format = device.mFormat;
				ASSERT_TRUE(Isatronia::Rendering::DDrawSurface::supports(format));
				const auto maximum = [](DWORD _MASK) { return static_cast<BYTE>((1UL << std::popcount(_MASK)) - 1); };
				rgbMax = { maximum(format.dwRBitMask), maximum(format.dwGBitMask), maximum(format.dwBBitMask) };
				std::cout << "DDraw bits=" << format.dwRGBBitCount << " masks=" << format.dwRBitMask << ','
					<< format.dwGBitMask << ',' << format.dwBBitMask << ',' << format.dwRGBAlphaBitMask;
			}
			else
			{
				static_assert(DXGI_FORMAT_B8G8R8A8_UNORM == Isatronia::Rendering::D3D12Device::BackBufferFormat);
				std::cout << "D3D12 BGRA8_UNORM";
			}
			std::cout << " frame=" << frame << " progress=" << progress << " tolerance="
				<< tolerance << ',' << tolerance << ',' << tolerance << ",0\n";
			CheckPixel(result, 0, 0, { 0, 255, 0, 255 }, 0);
			for (DWORD x = 0; count > x; ++x)
			{
				const RGBAInfo& left = a.getImage()[x];
				const RGBAInfo& right = b.getImage()[x];
				const Rgba8 rows[]{ g_crossfadeCases[x].background, { 255, 255, 255, 255 }, { 0, 0, 0, 255 } };
				for (DWORD y = 1; 3 >= y; ++y)
				{
					const Rgba8 expected = ReferenceCrossfade({ left.r, left.g, left.b, left.a },
						{ right.r, right.g, right.b, right.a }, rows[y - 1], progress, rgbMax);
					CheckPixel(result, x + 2, y, expected, tolerance);
				}
			}
			EXPECT_FALSE(context.takeLastReadback(result));
		};

		for (double _P : Isatronia::TestSupport::g_crossfadeProgress)
		{
			ASSERT_NO_FATAL_FAILURE(draw(first, second, _P));
		}
		// Change one input at a time without changing the progress.
		ASSERT_NO_FATAL_FAILURE(draw(first, second, 0.5));
		ASSERT_NO_FATAL_FAILURE(draw(first, third, 0.5));
		ASSERT_NO_FATAL_FAILURE(draw(second, third, 0.5));
		ASSERT_NO_FATAL_FAILURE(draw(second, first, 0.5));
		// For black to white the binary64 value of 0.3 puts red just below
		// 76.5. The DD7 byte must be 76 even if a rounded product gives 76.5.
		for (double _P : { 0.2, 0.3, 0.4, 0.7 })
		{
			ASSERT_NO_FATAL_FAILURE(draw(first, second, _P));
		}
	}
}

TEST(DDrawCrossfade, MatchesReferenceAcrossFramesAndRejectsMismatchedPairs)
{
	CheckFrames<CrossfadeDDraw>();
}

TEST(D3D12Crossfade, MatchesReferenceAcrossFramesAndRejectsMismatchedPairs)
{
	CheckFrames<D3D12Backend>();
}

namespace
{
	using Isatronia::Memory::IFMemory;
	using Isatronia::Memory::ObjectID;
	using Isatronia::Rendering::ImageInput;
	using Isatronia::TestSupport::ImageLifetime;

	struct AppImages
	{
		struct Desc
		{
			using Factory = AppImages;
		};

		AppImages(IFMemory& _M, const Desc&) : mMemory(_M) {}

		IFMemory& mMemory;
	};

	class ImageApp final : public Isatronia::Windows::App
	{
	public:
		ImageApp() : App(nullptr, std::make_unique<Isatronia::TestSupport::TestBackend>()) {}

	private:
		void draw(const Isatronia::Framework::Timer&) override {}
	};

	template<class Backend>
	void CheckManagedFrames()
	{
		const HWND window = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, 20, 20,
			32, 16, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		ASSERT_NE(nullptr, window);
		ScopeExit destroy([window]() { DestroyWindow(window); });
		auto owner = std::make_unique<ImageApp>();
		IFMemory& memory = owner->factory().create(AppImages::Desc{}).mMemory;
		ImageLifetime trace;
		auto backend = std::make_unique<Backend>();
		Backend& device = *backend;
		RenderingContext context(std::move(backend));
		context.initialize(window, 32, 16);
		constexpr bool software = std::is_same_v<Backend, CrossfadeDDraw>;
		constexpr __int32 tolerance = software ? 0 : 1;
		constexpr Rgba8 red{ 255, 0, 0, 255 };
		constexpr Rgba8 blue{ 0, 0, 255, 255 };
		constexpr Rgba8 green{ 0, 255, 0, 255 };
		std::array<BYTE, 3> maximum{ 255, 255, 255 };
		unsigned __int64 frame = 0;
		unsigned __int64 uploads = 0;
		ReadbackImage output;
		const auto begin = [&]()
		{
			context.beginFrame();
			ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
			++frame;
		};
		const auto finish = [&](unsigned __int64 _DELTA)
		{
			context.present();
			context.endFrame();
			ASSERT_EQ(FramePresentStatus::Succeeded, context.lastFrameTiming().status);
			ASSERT_TRUE(context.takeLastReadback(output));
			ASSERT_EQ(frame, output.frameIndex);
			ASSERT_EQ(32U * 16 * 4, output.rgbaPixels.size());
			if constexpr (software)
			{
				const DDPIXELFORMAT& format = device.mFormat;
				ASSERT_TRUE(Isatronia::Rendering::DDrawSurface::supports(format));
				const auto channel = [](DWORD _MASK) { return static_cast<BYTE>((1UL << std::popcount(_MASK)) - 1); };
				maximum = { channel(format.dwRBitMask), channel(format.dwGBitMask), channel(format.dwBBitMask) };
				std::cout << "DDraw bits=" << format.dwRGBBitCount << " masks=" << format.dwRBitMask
					<< ',' << format.dwGBitMask << ',' << format.dwBBitMask;
			}
			else
			{
				std::cout << "D3D12 BGRA8 uploads=" << device.imageUploadCount() - uploads;
				EXPECT_EQ(_DELTA, device.imageUploadCount() - uploads);
				uploads = device.imageUploadCount();
			}
			std::cout << " frame=" << frame << " tolerance=" << tolerance << '\n';
		};

		auto a = memory.create<Image>();
		auto b = memory.create<Image>();
		const ObjectID idA = a.id();
		const ObjectID idB = b.id();
		for (bool _DIRECT : { false, true })
		{
			for (bool _RIGHT : { false, true })
			{
				PopulateSolidImage(*a, 1, 1, 255, 0, 0, 255);
				PopulateSolidImage(*b, 1, 1, 0, 0, 255, 255);
				for (__int32 step = 0; 3 > step; ++step)
				{
					ASSERT_NO_FATAL_FAILURE(begin());
					const double progress = 2 == step ? 0.25 : 0.5;
					ASSERT_TRUE(context.submit({ a, b, progress }, {}));
					Image& target = _RIGHT ? *b : *a;
					const unsigned __int64 before = target.getRevision();
					if (1 == step)
					{
						if (_DIRECT)
						{
							target[0] = RGBAInfo(0, 255, 0, 255);
							EXPECT_EQ(before, target.getRevision());
							std::cout << "direct revision=" << target.getRevision() << ' ';
							target.setLoadState(true);
						}
						else
							SetPixelAt(target, 0, green);
						EXPECT_GT(target.getRevision(), before);
					}
					std::cout << "progress=" << progress << " before=" << before << " A=" << a->getRevision()
						<< " B=" << b->getRevision() << '\n';
					ASSERT_NO_FATAL_FAILURE(finish(2 - step));
					const Rgba8 expected = ReferenceCrossfade(step && !_RIGHT ? green : red,
						step && _RIGHT ? green : blue, {}, progress, maximum);
					CheckPixel(output, 0, 0, expected, tolerance);
				}
			}
		}

		// Stable managed identity, new dimensions. Borrowed ID deliberately collides.
		PopulateSolidImage(*a, 4, 1, 255, 0, 0, 255);
		PopulateSolidImage(*b, 4, 1, 0, 0, 255, 255);
		Image external;
		PopulateSolidImage(external, 4, 1, 0, 255, 0, 255);
		external.setId(idA);
		for (__int32 pass = 0; 2 > pass; ++pass)
		{
			ASSERT_NO_FATAL_FAILURE(begin());
			context.submit({ a, {} });
			context.submit({ b, { 2, 0, 0, 0 } });
			context.submit({ ImageInput::borrow(external), { 6, 0, 0, 0 } });
			ASSERT_TRUE(context.submit({ a, ImageInput::borrow(external), 0.5 }, { 10, 0, 0, 0 }));
			trace.check(memory, idA, 3, 0);
			trace.check(memory, idB, 2, 0);
			if (pass)
			{
				a.reset();
				b.reset();
				trace.check(memory, idA, 2, 0);
				trace.check(memory, idB, 1, 0);
			}
			ASSERT_NO_FATAL_FAILURE(finish(pass ? 0 : 3));
			CheckPixel(output, 0, 0, red, tolerance);
			CheckPixel(output, 2, 0, blue, tolerance);
			CheckPixel(output, 5, 0, blue, tolerance);
			CheckPixel(output, 6, 0, green, tolerance);
			CheckPixel(output, 10, 0, ReferenceCrossfade(red, green, {}, 0.5, maximum), tolerance);
		}
		trace.check(memory, idA, 0, 1);
		trace.check(memory, idB, 0, 1);
		EXPECT_TRUE(external.isLoaded());
		owner.reset();

		const auto single = [&](ImageInput input, Rgba8 expected)
		{
			std::cout << "id=" << input.managedId() << " image=" << input.get()
				<< " revision=" << input->getRevision() << '\n';
			ASSERT_NO_FATAL_FAILURE(begin());
			context.submit({ std::move(input), {} });
			ASSERT_NO_FATAL_FAILURE(finish(1));
			CheckPixel(output, 0, 0, expected, tolerance);
		};
		// Keep the renderer alive across slot generation wrap and across App lifetimes.
		IFMemory reuse;
		Isatronia::Memory::Detail::Access::limit(reuse, 1, 2, 8);
		ObjectID first = 0;
		for (const Rgba8& _COLOR : { red, blue, green })
		{
			auto image = reuse.create<Image>();
			if (!first)
				first = image.id();
			EXPECT_EQ(Isatronia::Memory::Detail::Index(first), Isatronia::Memory::Detail::Index(image.id()));
			EXPECT_EQ(_COLOR != blue, first == image.id());
			PopulateSolidImage(*image, 1, 1, _COLOR[0], _COLOR[1], _COLOR[2], 255);
			ASSERT_NO_FATAL_FAILURE(single(std::move(image), _COLOR));
		}
		std::optional<Image> local;
		for (const Rgba8& _COLOR : { red, blue })
		{
			Image& image = local.emplace();
			PopulateSolidImage(image, 1, 1, _COLOR[0], _COLOR[1], _COLOR[2], 255);
			ASSERT_NO_FATAL_FAILURE(single(ImageInput::borrow(image), _COLOR));
			ImageApp app;
			IFMemory& appMemory = app.factory().create(AppImages::Desc{}).mMemory;
			ImageLifetime appTrace;
			auto owned = appMemory.create<Image>();
			EXPECT_EQ(first, owned.id());
			PopulateSolidImage(*owned, 1, 1, _COLOR[0], _COLOR[1], _COLOR[2], 255);
			ASSERT_NO_FATAL_FAILURE(single(std::move(owned), _COLOR));
			appTrace.check(appMemory, first, 0, 1);
		}
	}
}

TEST(DDrawCrossfade, ManagedRevisionOrderAndIdentity)
{
	CheckManagedFrames<CrossfadeDDraw>();
}

TEST(D3D12Crossfade, ManagedRevisionOrderAndIdentity)
{
	CheckManagedFrames<D3D12Backend>();
}
