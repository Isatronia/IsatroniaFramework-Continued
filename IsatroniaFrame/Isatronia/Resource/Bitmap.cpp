//--------------------------------------------------------------------------------------
// File: Bitmap.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "BitMap.h"
#include "BitmapFactory.h"
#include "ImageDecode.h"
#include <array>
#include <limits>

namespace Isatronia::Resource
{
	namespace
	{
		void ReadExact(std::ifstream& _FILE, void* _DATA, std::streamsize _SIZE, const char* _ERROR)
		{
			_FILE.read(static_cast<char*>(_DATA), _SIZE);
#ifdef ISATRONIA_TEST_CREATION_TRACE
			if (Detail::g_creationTrace)
				Detail::g_creationTrace->bmpBytesRead += static_cast<size_t>(_FILE.gcount());
#endif
			if (!_FILE || _FILE.gcount() != _SIZE)
				throw std::runtime_error(_ERROR);
		}

		Detail::DecodedImage DecodeBitmap(const std::filesystem::path& path)
		{
			std::ifstream file(path, std::ios::binary | std::ios::ate);
			const std::streamoff length = file.tellg();
			if (length < 0 || !file.seekg(0))
				throw std::runtime_error("BMP open or seek failed");
#ifdef ISATRONIA_TEST_CREATION_TRACE
			Detail::CheckFault(Detail::ImageFault::Opened, "decoder open");
#endif
			BITMAPFILEHEADER header{};
			BITMAPINFOHEADER info{};
			ReadExact(file, &header, sizeof(header), "short BMP file header");
			if (0x4D42 != header.bfType)
				throw std::runtime_error("invalid BMP signature");
			ReadExact(file, &info, sizeof(info), "short BMP information header");
			if (40 != info.biSize && 56 != info.biSize)
				throw std::runtime_error("unsupported BMP information header");
			std::array<DWORD, 4> masks{};
			if (56 == info.biSize)
				ReadExact(file, masks.data(), sizeof(masks), "short BMP masks");
			const WORD depth = info.biBitCount;
			if (16 != depth && 24 != depth && 32 != depth)
				throw std::runtime_error("unsupported BMP depth");
			constexpr std::array<DWORD, 4> kBgra = { 0xff0000, 0xff00, 0xff, 0xff000000 };
			if (BI_RGB != info.biCompression && !(BI_BITFIELDS == info.biCompression
				&& 32 == depth && masks == kBgra))
				throw std::runtime_error("unsupported BMP compression or masks");
			if (1 != info.biPlanes || 0 >= info.biWidth || !info.biHeight
				|| (std::numeric_limits<LONG>::min)() == info.biHeight)
				throw std::runtime_error("invalid BMP geometry");

			const UINT width = static_cast<UINT>(info.biWidth);
			const UINT height = static_cast<UINT>(std::abs(info.biHeight));
			const unsigned __int64 stride = (width * (depth / 8ULL) + 3ULL) & ~3ULL;
			const unsigned __int64 bytes = stride * height;
			const DWORD offset = header.bfOffBits;
			// The existing channel reader computes signed 32-bit byte offsets.
			if (bytes > INT_MAX || offset < sizeof(header) + info.biSize
				|| offset + bytes > static_cast<unsigned __int64>(length)
				|| header.bfSize < offset + bytes || header.bfSize > length
				|| (info.biSizeImage && info.biSizeImage != bytes))
				throw std::runtime_error("invalid BMP pixel range");
			if (!file.seekg(offset))
				throw std::runtime_error("BMP pixel seek failed");
			auto raw = Detail::Scratch(static_cast<size_t>(bytes));
			ReadExact(file, raw.data(), static_cast<std::streamsize>(bytes), "short BMP pixels");

			std::vector<RGBAInfo> pixels(static_cast<size_t>(width) * height);
			for (UINT y = 0; y < height; ++y)
			{
#ifdef ISATRONIA_TEST_CREATION_TRACE
				if (y == height / 2)
					Detail::CheckFault(Detail::ImageFault::Converting, "pixel conversion");
#endif
				const UINT source = info.biHeight < 0 ? y : height - 1 - y;
				for (UINT x = 0; x < width; ++x)
					pixels[y * width + x] = Framework::GetRGBAInfoInImageBuffer(raw.data(), info, x, source);
			}
			return { width, height, info.biSize, std::move(pixels), depth };
		}
	}

	Memory::Handle<Image> Detail::LoadBitmap(Memory::IFMemory& _M, const std::filesystem::path& _PATH)
	{
		return Publish(_M, DecodeBitmap(_PATH));
	}

	Memory::Handle<Image> BitmapFactory::load(const std::filesystem::path& _PATH) const
	{
		return Detail::LoadBitmap(memory(), _PATH);
	}

	std::pair<size_t, Image&> BitmapLoader::load(std::filesystem::path path)
	{
		Detail::DecodedImage decoded = DecodeBitmap(path);
		const size_t id = ImageManager::alloc();
		try
		{
			Image& image = *ImageManager::get(id);
			image.setId(id);
			Detail::InitializeImage(image, std::move(decoded));
			return { id, image };
		}
		catch (...)
		{
			ImageManager::release(id);
			throw;
		}
	}
}
