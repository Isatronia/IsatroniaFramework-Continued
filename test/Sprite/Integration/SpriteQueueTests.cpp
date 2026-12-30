#include <gtest/gtest.h>
#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/D3D12Backend.h"
#include "Isatronia/Rendering/RenderingContext.h"
#include "Isatronia/Sprite/IfspriteSpriteLoader.h"
#include "Support/CrossfadeReference.h"
#include "Support/ImageLifetime.h"
#include "Support/ScopeExit.h"
#include "Support/SpriteFiles.h"
#include <bit>

namespace
{
	using namespace Isatronia::Rendering;
	using Isatronia::Memory::ObjectID;
	using Isatronia::TestSupport::Rgba8;
	namespace Support = Isatronia::TestSupport;

	class SurfaceFormat : public DDBackend
	{
	public:
		std::array<BYTE, 3> maximum{};

	protected:
		HRESULT lockSurface(DDSURFACEDESC2& desc) override
		{
			const auto hr = DDBackend::lockSurface(desc);
			if (SUCCEEDED(hr))
			{
				const auto& format = desc.ddpfPixelFormat;
				const auto maxCode = [](DWORD mask) { return static_cast<BYTE>((1UL << std::popcount(mask)) - 1); };
				maximum = { maxCode(format.dwRBitMask), maxCode(format.dwGBitMask), maxCode(format.dwBBitMask) };
			}
			return hr;
		}
	};

	template<class Backend>
	class ObservedDevice final : public Backend
	{
	public:
		std::vector<ObjectID> ids;

		std::optional<BackendFrameResult> present(const RenderBatch& batch) override
		{
			ids.clear();
			for (const auto& command : batch.commands)
			{
				if (const auto* draw = std::get_if<RenderCommand2D>(&command))
					ids.push_back(draw->image.managedId());
				else
				{
					const auto& effect = std::get<CrossfadeCommand>(command).effect;
					ids.push_back(effect.first.managedId());
					ids.push_back(effect.second.managedId());
				}
			}
			return Backend::present(batch);
		}
	};

	enum class Change { Replace, Clear, Apply, Destroy, Fade, Discard, Stop };

	template<class Backend>
	void CheckQueue()
	{
		Support::ClipFiles files;
		files.write(false);
		Isatronia::Memory::IFMemory memory;
		Isatronia::Memory::IFRootFactory root(memory);
		const auto window = CreateWindowExW(WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP,
			20, 20, 32, 16, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		ASSERT_NE(nullptr, window);
		Support::ScopeExit cleanup([&]() { DestroyWindow(window); });
		auto device = std::make_unique<ObservedDevice<Backend>>();
		auto& view = *device;
		RenderingContext context(std::move(device));
		context.initialize(window, 32, 16);
		for (auto change : { Change::Replace, Change::Clear, Change::Apply, Change::Destroy,
			Change::Fade, Change::Discard, Change::Stop })
		{
			SCOPED_TRACE(static_cast<int>(change));
			Support::ImageLifetime trace;
			context.beginFrame();
			ASSERT_EQ(ReadbackRequestResult::Accepted, context.requestNextFrameReadback());
			ObjectID a{}, b{};
			{
				auto source = root.create(Isatronia::Sprite::IfspriteSpriteDesc{}).load(files.config);
				auto destination = root.create(Isatronia::Sprite::IfspriteSpriteDesc{}).load(files.config);
				auto red = source->setCurrentAnimClip("red");
				auto blue = destination->setCurrentAnimClip("blue");
				ASSERT_TRUE(red && blue);
				a = source->getRenderingTarget().id();
				b = destination->getRenderingTarget().id();
				ASSERT_NE(a, b);
				if (change == Change::Fade)
				{
					ASSERT_TRUE(context.submit({ source->getRenderingTarget(), destination->getRenderingTarget(), 0.5 }, {}));
					source->apply({ { { "new", blue } }, "new" });
					red = {};
				}
				else
				{
					context.submit({ source->getRenderingTarget(), {} });
					if (change == Change::Replace)
						red->setClip(blue->getClip());
					else if (change == Change::Clear)
					{
						red->clearClip();
						red->setClip(blue->getClip());
					}
					else if (change == Change::Apply)
					{
						red = {};
						source->apply({ { { "new", blue } }, "new" });
					}
					else
					{
						if (change == Change::Discard)
						{
							source->getRenderingTarget()->setLoadState(false);
							destination->getRenderingTarget()->setLoadState(false);
						}
						red = {};
						source = {};
					}
					trace.check(memory, a, 1, 0);
					context.submit({ source ? source->getRenderingTarget() : destination->getRenderingTarget(),
						{ 2, 0, 0, 0 } });
				}
			}
			trace.check(memory, a, 1, 0);
			trace.check(memory, b, 1, 0);
			ReadbackImage output;
			if (change == Change::Stop)
			{
				context.stop();
				EXPECT_FALSE(context.takeLastReadback(output));
				context.initialize(window, 32, 16);
			}
			else
			{
				context.present();
				trace.check(memory, a, 0, 1);
				trace.check(memory, b, 0, 1);
				context.endFrame();
				ASSERT_EQ(FramePresentStatus::Succeeded, context.lastFrameTiming().status);
				ASSERT_TRUE(context.takeLastReadback(output));
				ASSERT_EQ(output.frameIndex, context.lastFrameTiming().frameIndex);
				ASSERT_EQ(32U * 16 * 4, output.rgbaPixels.size());
				constexpr bool software = std::is_same_v<Backend, SurfaceFormat>;
				const auto check = [&](size_t x, Rgba8 expected)
				{
					std::cout << "change=" << static_cast<int>(change) << " frame=" << output.frameIndex << " x=" << x;
					for (size_t i = 0; i < 3; ++i)
					{
						const int value = output.rgbaPixels[x * 4 + i];
						std::cout << " actual/expected=" << value << '/' << int(expected[i]);
						EXPECT_NEAR(value, expected[i], software ? 0 : 1);
					}
					std::cout << '\n';
				};
				constexpr Rgba8 red{ 255, 0, 0, 255 }, blue{ 0, 0, 255, 255 };
				if (change == Change::Discard)
				{
					EXPECT_TRUE(view.ids.empty());
					check(0, {});
					check(5, {});
				}
				else
				{
					EXPECT_EQ((std::vector<ObjectID>{ a, b }), view.ids);
					if (change == Change::Fade)
					{
						std::array<BYTE, 3> maximum{ 255, 255, 255 };
						if constexpr (software)
							maximum = view.maximum;
						check(0, Support::ReferenceCrossfade(red, blue, {}, 0.5, maximum));
					}
					else
					{
						check(0, red);
						check(2, blue);
						check(5, blue);
					}
				}
			}
			context.beginFrame();
			context.present();
			context.endFrame();
			EXPECT_TRUE(view.ids.empty());
			EXPECT_FALSE(context.takeLastReadback(output));
			trace.check(memory, a, 0, 1);
			trace.check(memory, b, 0, 1);
		}
	}
}

TEST(SpriteQueue, DDraw)
{
	CheckQueue<SurfaceFormat>();
}

TEST(SpriteQueue, D3D12)
{
	CheckQueue<D3D12Backend>();
}
