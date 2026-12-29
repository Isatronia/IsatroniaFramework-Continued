//--------------------------------------------------------------------------------------
// File: DDrawColorKeyTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include "Isatronia/Rendering/DDrawSurface.h"
#include "Isatronia/Sprite/Sprite.h"
#include "Isatronia/Sprite/SpriteLoader.h"
#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/ScopedTempDir.h"
#include "Support/SyntheticAseBuilder.h"
#include "Support/SyntheticImageBuilder.h"

#include <filesystem>
#include <string>
#include <vector>

namespace
{
	namespace Support = Isatronia::TestSupport;
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::DDrawSurface;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::Sprite::Sprite;
	using Isatronia::Sprite::SpriteLoaderFactory;

	// The last four pixels each differ from the key in exactly one channel.
	const std::vector<RGBAInfo> g_pixels{
		RGBAInfo(0, 255, 0), RGBAInfo(0, 255, 0, 128), RGBAInfo(1, 255, 0),
		RGBAInfo(0, 254, 0), RGBAInfo(0, 255, 1)
	};

	bool WriteAse(const std::filesystem::path& path)
	{
		const WORD width = static_cast<WORD>(g_pixels.size());
		std::vector<BYTE> data(128, 0);
		Support::WriteLittleEndian16(data, 4, 0xa5e0);
		Support::WriteLittleEndian16(data, 6, 1);
		Support::WriteLittleEndian16(data, 8, width);
		Support::WriteLittleEndian16(data, 10, 1);
		Support::WriteLittleEndian16(data, 12, 32);
		const size_t frame = data.size();
		data.resize(frame + 16, 0);
		Support::WriteLittleEndian16(data, frame + 4, 0xf1fa);
		Support::WriteLittleEndian16(data, frame + 6, 3);
		Support::WriteLittleEndian16(data, frame + 8, 100);
		Support::AppendLayerChunk(data);
		Support::AppendTagsChunk(data, { { "idle", 0, 0 } });
		std::vector<BYTE> rgba;
		for (const RGBAInfo& _P : g_pixels)
		{
			rgba.insert(rgba.end(), { _P.r, _P.g, _P.b, _P.a });
		}
		Support::AppendRawCelChunk(data, width, 1, rgba);
		Support::WriteLittleEndian32(data, frame, static_cast<DWORD>(data.size() - frame));
		Support::WriteLittleEndian32(data, 0, static_cast<DWORD>(data.size()));
		return Support::WriteBytesToFile(path, data);
	}

	void CheckSprite(const std::filesystem::path& path, const std::string& source, bool keyed)
	{
		SCOPED_TRACE(keyed);
		Support::ScopedResourceManagers managers;
		SpriteLoaderFactory::getInstance().initializeDefault();
		const std::string key = keyed ? "TransparentKeyRGB=#00FF00FF\n" : "";
		ASSERT_TRUE(Support::WriteTextFile(path, "mode=fixed\n" + source + "\n" + key));
		Sprite sprite = SpriteLoaderFactory::create(path);
		Support::ScopeExit cleanup([&sprite]() { sprite.finalize(); });
		std::string name = "idle";
		ObserverPtr<Animation> animation = sprite.getAnimObsPtr(name);
		ASSERT_TRUE(animation.isValid());
		ObserverPtr<Image> image = animation->getImageByIndex(0);
		ASSERT_TRUE(image.isValid());
		const auto& decoded = image->getImage();
		ASSERT_EQ(g_pixels.size(), decoded.size());
		for (size_t i = 0; i < decoded.size(); ++i)
		{
			const RGBAInfo expected = keyed && 0 == i ? RGBAInfo(0, 0, 0, 0) : g_pixels[i];
			ASSERT_TRUE(Support::PixelEquals(decoded[i], expected.r, expected.g, expected.b, expected.a)) << i;
		}

		DWORD pixels[]{ 255, 255, 255, 255, 255 }; // Opaque blue XRGB8888.
		DDSURFACEDESC2 desc{};
		desc.dwSize = sizeof(desc);
		desc.dwWidth = 5;
		desc.dwHeight = 1;
		desc.lPitch = sizeof(pixels);
		desc.lpSurface = pixels;
		DDPIXELFORMAT& format = desc.ddpfPixelFormat;
		format.dwSize = sizeof(format);
		format.dwFlags = DDPF_RGB;
		format.dwRGBBitCount = 32;
		format.dwRBitMask = 0xff0000;
		format.dwGBitMask = 0xff00;
		format.dwBBitMask = 0xff;
		auto view = DDrawSurface::fromLock(desc, { 0, 0, 5, 1 });
		ASSERT_TRUE(view);
		view->draw({ image, {} });
		EXPECT_EQ(keyed ? 0x0000ffUL : 0x00ff00UL, pixels[0]);
		EXPECT_EQ(0x00807fUL, pixels[1]);
		EXPECT_EQ(0x01ff00UL, pixels[2]);
		EXPECT_EQ(0x00fe00UL, pixels[3]);
		EXPECT_EQ(0x00ff01UL, pixels[4]);

		// Crossfade the same decoded image over blue. The key affects opaque green only.
		Image red;
		Support::PopulateSolidImage(red, 5, 1, 255, 0, 0, 255);
		view->writePixel(0, 0, RGBAInfo(0, 0, 255));
		view->writePixel(1, 0, RGBAInfo(0, 0, 255));
		view->draw({ image, ObserverPtr<Image>(&red), 0.5 }, {});
		EXPECT_EQ(keyed ? 0x800080UL : 0x808000UL, pixels[0]);
		EXPECT_EQ(0x804040UL, pixels[1]);
	}
}

TEST(DDrawColorKey, AseSpriteOnlyKeysExactRgbaWhenConfigured)
{
	Support::ScopedTempDir temp("key");
	const std::filesystem::path asset = temp.path() / "a.ase";
	ASSERT_TRUE(WriteAse(asset));
	for (bool _KEYED : { false, true })
	{
		CheckSprite(temp.path() / "a.ifsprite", "sprite=" + asset.string(), _KEYED);
	}
}

TEST(DDrawColorKey, NamedPngClipOnlyKeysExactRgbaWhenConfigured)
{
	Support::ScopedTempDir temp("key");
	Support::WritePngFixture(temp.path() / "a.png", 5, 1, g_pixels);
	const std::filesystem::path clip = temp.path() / "a.ifclip";
	ASSERT_TRUE(Support::WriteTextFile(clip, "path=" + temp.path().string() + "\\\nframerate=1\nanim=a.png\n"));
	for (bool _KEYED : { false, true })
	{
		CheckSprite(temp.path() / "a.ifsprite", "clip idle=" + clip.string(), _KEYED);
	}
}
