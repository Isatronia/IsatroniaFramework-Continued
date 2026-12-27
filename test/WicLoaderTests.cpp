//--------------------------------------------------------------------------------------
// File: WicLoaderTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <Windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "../IsatroniaFrame/Isatronia/Framework/IFMemory.h"
#include "../IsatroniaFrame/Isatronia/Rendering/RenderTypes.h"
#include "../IsatroniaFrame/Isatronia/Resource/Animation.h"
#include "../IsatroniaFrame/Isatronia/Resource/Image.h"
#include "../IsatroniaFrame/Isatronia/Resource/WICImageLoader.h"
#include "../IsatroniaFrame/Isatronia/Sprite/IfspriteSpriteLoader.h"

#define __TEST_CHECK(condition, message) \
	do \
	{ \
		if ( !(condition) ) \
		{ \
			std::cout << "FAIL: " << (message) << " (line " << __LINE__ << ")" << std::endl; \
			return false; \
		} \
	} while ( false )

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Rendering::ScaleMode;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::AnimationLoader;
	using Isatronia::Resource::AnimationManager;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::ImageLoader;
	using Isatronia::Resource::ImageManager;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::Resource::WICImageLoader;
	using Isatronia::Sprite::IfspriteSpriteLoader;
	using Isatronia::Sprite::SpriteLoadResult;

	class ScopeExit
	{
	public:
		explicit ScopeExit(std::function<void()> cleanup)
			: _mCleanup(std::move(cleanup))
		{
			return;
		}

		ScopeExit(const ScopeExit&) = delete;
		ScopeExit& operator=(const ScopeExit&) = delete;
		ScopeExit(ScopeExit&&) = delete;
		ScopeExit& operator=(ScopeExit&&) = delete;

		~ScopeExit()
		{
			if ( _mCleanup )
			{
				_mCleanup();
			}
			return;
		}

	private:
		std::function<void()> _mCleanup;
	};

	class ComScope
	{
	public:
		ComScope()
			: _mShouldUninitialize(false)
		{
			const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
			if ( S_OK == hr || S_FALSE == hr )
			{
				_mShouldUninitialize = true;
			}
			else if ( RPC_E_CHANGED_MODE != hr )
			{
				throw std::runtime_error("CoInitializeEx failed in WicLoaderTests.");
			}
			return;
		}

		ComScope(const ComScope&) = delete;
		ComScope& operator=(const ComScope&) = delete;
		ComScope(ComScope&&) = delete;
		ComScope& operator=(ComScope&&) = delete;

		~ComScope()
		{
			if ( _mShouldUninitialize )
			{
				CoUninitialize();
			}
			return;
		}

	private:
		bool _mShouldUninitialize;
	};

	class SentinelImageLoader : public ImageLoader
	{
	public:
		explicit SentinelImageLoader(bool& calledFlag)
			: _mCalled(calledFlag)
		{
			return;
		}

		virtual std::pair<size_t, Image&> load(std::filesystem::path /*path*/) override
		{
			_mCalled = true;
			throw std::runtime_error("SENTINEL_LOADER_CALLED");
		}

	private:
		bool& _mCalled;
	};

	struct TestFixtures
	{
		std::filesystem::path tempDir;
		std::filesystem::path pngPath;
		std::filesystem::path pngUpperPath;
		std::filesystem::path jpgPath;
		std::filesystem::path jpegPath;
		std::filesystem::path jpgUpperPath;
		std::filesystem::path bmpPath;
		std::filesystem::path missingPngPath;
		std::filesystem::path truncatedPngPath;
		std::filesystem::path truncatedJpgPath;
		std::filesystem::path emptyPngPath;
		std::filesystem::path garbageJpgPath;
		std::filesystem::path bmpAsPngPath;
		std::filesystem::path pngAsJpgPath;
		std::filesystem::path unsupportedTxtPath;
		std::vector<RGBAInfo> pngPixels;
		std::vector<RGBAInfo> bmpPixels;
	};

	void ThrowIfFailed(HRESULT _HR, const char* _MESSAGE)
	{
		if ( FAILED(_HR) )
		{
			std::ostringstream stream;
			stream << _MESSAGE << " (HRESULT=0x"
				<< std::hex << std::uppercase << std::setw(8) << std::setfill('0')
				<< static_cast<unsigned __int32>(_HR) << ")";
			throw std::runtime_error(stream.str());
		}
		return;
	}

	bool PixelEquals(
		const RGBAInfo& actual,
		unsigned __int8 r,
		unsigned __int8 g,
		unsigned __int8 b,
		unsigned __int8 a)
	{
		return (r == actual.r && g == actual.g && b == actual.b && a == actual.a);
	}

	bool WriteBytesToFile(const std::filesystem::path& filePath, const std::vector<unsigned __int8>& bytes)
	{
		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if ( !output )
		{
			return false;
		}
		if ( !bytes.empty() )
		{
			output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
		}
		return output.good();
	}

	std::vector<unsigned __int8> ReadBytesFromFile(const std::filesystem::path& filePath)
	{
		std::ifstream input(filePath, std::ios::binary);
		if ( !input )
		{
			throw std::runtime_error("Failed to open file for reading.");
		}
		std::vector<unsigned __int8> bytes(
			(std::istreambuf_iterator<char>(input)),
			std::istreambuf_iterator<char>());
		return bytes;
	}

	bool WriteTextFile(const std::filesystem::path& filePath, const std::string& content)
	{
		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if ( !output )
		{
			return false;
		}
		output.write(content.data(), static_cast<std::streamsize>(content.size()));
		return output.good();
	}

	void ResetManagers()
	{
		ImageManager::initialize();
		AnimationManager::initialize();
		AnimationManager::finalize();
		ImageManager::finalize();
		ImageManager::setLoader(nullptr);
		AnimationManager::setLoader(std::make_unique<AnimationLoader>());
		return;
	}

	bool VerifyNoLeakedSlots(size_t maxCheckId)
	{
		for ( size_t id = 1; id <= maxCheckId; ++id )
		{
			ObserverPtr<Image> imagePtr = ImageManager::get(id);
			__TEST_CHECK(nullptr == imagePtr.get(), "ImageManager slot leaked");
			ObserverPtr<Animation> animPtr = AnimationManager::get(id);
			__TEST_CHECK(nullptr == animPtr.get(), "AnimationManager slot leaked");
		}
		return true;
	}

	void WritePngFixture(
		const std::filesystem::path& filePath,
		unsigned __int32 width,
		unsigned __int32 height,
		const std::vector<RGBAInfo>& rgbaPixels)
	{
		ComScope comScope;

		Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
		ThrowIfFailed(
			CoCreateInstance(
				CLSID_WICImagingFactory,
				nullptr,
				CLSCTX_INPROC_SERVER,
				IID_PPV_ARGS(factory.GetAddressOf())),
			"CoCreateInstance(CLSID_WICImagingFactory) failed");

		Microsoft::WRL::ComPtr<IWICStream> stream;
		ThrowIfFailed(factory->CreateStream(stream.GetAddressOf()), "CreateStream failed");
		ThrowIfFailed(
			stream->InitializeFromFilename(filePath.wstring().c_str(), GENERIC_WRITE),
			"IWICStream::InitializeFromFilename failed for PNG");

		Microsoft::WRL::ComPtr<IWICBitmapEncoder> encoder;
		ThrowIfFailed(
			factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, encoder.GetAddressOf()),
			"CreateEncoder(PNG) failed");
		ThrowIfFailed(
			encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache),
			"IWICBitmapEncoder::Initialize failed for PNG");

		Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
		Microsoft::WRL::ComPtr<IPropertyBag2> props;
		ThrowIfFailed(encoder->CreateNewFrame(frame.GetAddressOf(), props.GetAddressOf()), "CreateNewFrame(PNG) failed");
		ThrowIfFailed(frame->Initialize(props.Get()), "Frame::Initialize(PNG) failed");
		ThrowIfFailed(frame->SetSize(width, height), "Frame::SetSize(PNG) failed");

		WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat32bppBGRA;
		ThrowIfFailed(frame->SetPixelFormat(&pixelFormat), "Frame::SetPixelFormat(PNG) failed");

		const bool isBgra = (FALSE != IsEqualGUID(pixelFormat, GUID_WICPixelFormat32bppBGRA));
		const bool isRgba = (FALSE != IsEqualGUID(pixelFormat, GUID_WICPixelFormat32bppRGBA));
		if ( !isBgra && !isRgba )
		{
			throw std::runtime_error("WIC PNG encoder negotiated an unexpected pixel format.");
		}

		const unsigned __int32 stride = width * 4U;
		std::vector<BYTE> encodedBytes(static_cast<size_t>(stride) * static_cast<size_t>(height));
		for ( size_t i = 0; i < rgbaPixels.size(); ++i )
		{
			const size_t offset = i * 4U;
			if ( isBgra )
			{
				encodedBytes[offset + 0] = rgbaPixels[i].b;
				encodedBytes[offset + 1] = rgbaPixels[i].g;
				encodedBytes[offset + 2] = rgbaPixels[i].r;
				encodedBytes[offset + 3] = rgbaPixels[i].a;
			}
			else
			{
				encodedBytes[offset + 0] = rgbaPixels[i].r;
				encodedBytes[offset + 1] = rgbaPixels[i].g;
				encodedBytes[offset + 2] = rgbaPixels[i].b;
				encodedBytes[offset + 3] = rgbaPixels[i].a;
			}
		}

		ThrowIfFailed(
			frame->WritePixels(height, stride, static_cast<UINT>(encodedBytes.size()), encodedBytes.data()),
			"Frame::WritePixels(PNG) failed");
		ThrowIfFailed(frame->Commit(), "Frame::Commit(PNG) failed");
		ThrowIfFailed(encoder->Commit(), "Encoder::Commit(PNG) failed");
		return;
	}

	void WriteJpegFixture(
		const std::filesystem::path& filePath,
		unsigned __int32 width,
		unsigned __int32 height)
	{
		ComScope comScope;

		Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
		ThrowIfFailed(
			CoCreateInstance(
				CLSID_WICImagingFactory,
				nullptr,
				CLSCTX_INPROC_SERVER,
				IID_PPV_ARGS(factory.GetAddressOf())),
			"CoCreateInstance(CLSID_WICImagingFactory) failed");

		Microsoft::WRL::ComPtr<IWICStream> stream;
		ThrowIfFailed(factory->CreateStream(stream.GetAddressOf()), "CreateStream failed");
		ThrowIfFailed(
			stream->InitializeFromFilename(filePath.wstring().c_str(), GENERIC_WRITE),
			"IWICStream::InitializeFromFilename failed for JPEG");

		Microsoft::WRL::ComPtr<IWICBitmapEncoder> encoder;
		ThrowIfFailed(
			factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, encoder.GetAddressOf()),
			"CreateEncoder(JPEG) failed");
		ThrowIfFailed(
			encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache),
			"IWICBitmapEncoder::Initialize failed for JPEG");

		Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
		Microsoft::WRL::ComPtr<IPropertyBag2> props;
		ThrowIfFailed(encoder->CreateNewFrame(frame.GetAddressOf(), props.GetAddressOf()), "CreateNewFrame(JPEG) failed");

		if ( nullptr != props.Get() )
		{
			PROPBAG2 option = {};
			option.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
			VARIANT qualityValue;
			VariantInit(&qualityValue);
			qualityValue.vt = VT_R4;
			qualityValue.fltVal = 0.95f;
			ThrowIfFailed(props->Write(1, &option, &qualityValue), "IPropertyBag2::Write(ImageQuality) failed");
			VariantClear(&qualityValue);
		}

		ThrowIfFailed(frame->Initialize(props.Get()), "Frame::Initialize(JPEG) failed");
		ThrowIfFailed(frame->SetSize(width, height), "Frame::SetSize(JPEG) failed");

		WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat24bppBGR;
		ThrowIfFailed(frame->SetPixelFormat(&pixelFormat), "Frame::SetPixelFormat(JPEG) failed");
		if ( FALSE == IsEqualGUID(pixelFormat, GUID_WICPixelFormat24bppBGR) )
		{
			throw std::runtime_error("WIC JPEG encoder negotiated an unexpected pixel format.");
		}

		const unsigned __int32 stride = ((width * 3U) + 3U) & ~3U;
		std::vector<BYTE> bgrBytes(static_cast<size_t>(stride) * static_cast<size_t>(height), 0U);
		for ( unsigned __int32 y = 0; y < height; ++y )
		{
			for ( unsigned __int32 x = 0; x < width; ++x )
			{
				unsigned __int8 r = 0;
				unsigned __int8 g = 0;
				unsigned __int8 b = 0;
				if ( y < 8U && x < 8U )
				{
					r = 255;
				}
				else if ( y < 8U && x >= 8U )
				{
					g = 255;
				}
				else if ( y >= 8U && x < 8U )
				{
					b = 255;
				}
				else
				{
					r = 255;
					g = 255;
				}
				const size_t offset = static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x) * 3U;
				bgrBytes[offset + 0] = b;
				bgrBytes[offset + 1] = g;
				bgrBytes[offset + 2] = r;
			}
		}

		ThrowIfFailed(
			frame->WritePixels(height, stride, static_cast<UINT>(bgrBytes.size()), bgrBytes.data()),
			"Frame::WritePixels(JPEG) failed");
		ThrowIfFailed(frame->Commit(), "Frame::Commit(JPEG) failed");
		ThrowIfFailed(encoder->Commit(), "Encoder::Commit(JPEG) failed");
		return;
	}

	bool WriteBmp24Fixture(
		const std::filesystem::path& filePath,
		__int32 width,
		__int32 height,
		const std::vector<RGBAInfo>& topDownPixels)
	{
		const __int32 stride = ((width * 3) + 3) & ~3;
		const unsigned __int32 imageBytes = static_cast<unsigned __int32>(stride) * static_cast<unsigned __int32>(height);

		BITMAPFILEHEADER fileHeader = {};
		fileHeader.bfType = 0x4D42;
		fileHeader.bfOffBits = static_cast<DWORD>(sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER));
		fileHeader.bfSize = fileHeader.bfOffBits + imageBytes;

		BITMAPINFOHEADER infoHeader = {};
		infoHeader.biSize = sizeof(BITMAPINFOHEADER);
		infoHeader.biWidth = width;
		infoHeader.biHeight = height;
		infoHeader.biPlanes = 1;
		infoHeader.biBitCount = 24;
		infoHeader.biCompression = BI_RGB;
		infoHeader.biSizeImage = imageBytes;

		std::vector<unsigned __int8> pixelBuffer(static_cast<size_t>(imageBytes), 0U);
		for ( __int32 y = 0; y < height; ++y )
		{
			const __int32 srcY = height - y - 1;
			for ( __int32 x = 0; x < width; ++x )
			{
				const RGBAInfo& px = topDownPixels[static_cast<size_t>(srcY) * static_cast<size_t>(width) + static_cast<size_t>(x)];
				const size_t offset = static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x) * 3U;
				pixelBuffer[offset + 0] = px.b;
				pixelBuffer[offset + 1] = px.g;
				pixelBuffer[offset + 2] = px.r;
			}
		}

		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if ( !output )
		{
			return false;
		}
		output.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
		output.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
		output.write(reinterpret_cast<const char*>(pixelBuffer.data()), static_cast<std::streamsize>(pixelBuffer.size()));
		return output.good();
	}

	std::vector<RGBAInfo> BuildPngPixels()
	{
		std::vector<RGBAInfo> pixels;
		pixels.reserve(16U);
		// Row 0
		pixels.emplace_back(255, 0, 0, 255);     // pure red
		pixels.emplace_back(0, 255, 0, 255);     // pure green
		pixels.emplace_back(0, 0, 255, 255);     // pure blue
		pixels.emplace_back(0, 0, 0, 0);         // fully transparent
		// Row 1
		pixels.emplace_back(200, 100, 50, 128);  // semi-transparent straight alpha
		pixels.emplace_back(64, 192, 255, 64);   // semi-transparent straight alpha
		pixels.emplace_back(255, 0, 255, 255);   // transparent-key color
		pixels.emplace_back(255, 255, 255, 255); // white
		// Row 2
		pixels.emplace_back(12, 34, 56, 255);
		pixels.emplace_back(98, 76, 54, 255);
		pixels.emplace_back(255, 0, 255, 128);   // same RGB as key, different alpha -> untouched
		pixels.emplace_back(10, 20, 30, 255);
		// Row 3
		pixels.emplace_back(255, 128, 0, 255);
		pixels.emplace_back(0, 128, 255, 255);
		pixels.emplace_back(128, 0, 255, 255);
		pixels.emplace_back(0, 0, 0, 255);
		return pixels;
	}

	std::vector<RGBAInfo> BuildBmpPixels()
	{
		std::vector<RGBAInfo> pixels;
		pixels.reserve(16U);
		// Row 0
		pixels.emplace_back(255, 0, 0, 255);
		pixels.emplace_back(0, 255, 0, 255);
		pixels.emplace_back(0, 0, 255, 255);
		pixels.emplace_back(255, 0, 255, 255); // key color
		// Row 1
		pixels.emplace_back(255, 255, 0, 255);
		pixels.emplace_back(0, 255, 255, 255);
		pixels.emplace_back(120, 60, 30, 255);
		pixels.emplace_back(15, 240, 90, 255);
		// Row 2
		pixels.emplace_back(255, 0, 255, 255); // key color
		pixels.emplace_back(10, 20, 30, 255);
		pixels.emplace_back(40, 50, 60, 255);
		pixels.emplace_back(70, 80, 90, 255);
		// Row 3
		pixels.emplace_back(200, 150, 100, 255);
		pixels.emplace_back(50, 100, 150, 255);
		pixels.emplace_back(255, 255, 255, 255);
		pixels.emplace_back(0, 0, 0, 255);
		return pixels;
	}

	bool CreateFixtures(TestFixtures& fixtures)
	{
		const unsigned __int32 pid = static_cast<unsigned __int32>(GetCurrentProcessId());
		fixtures.tempDir = std::filesystem::temp_directory_path() / ("if_g04_wic_" + std::to_string(pid));
		std::error_code ec;
		std::filesystem::remove_all(fixtures.tempDir, ec);
		ec.clear();
		std::filesystem::create_directories(fixtures.tempDir, ec);
		__TEST_CHECK(!ec, "Failed to create temp fixture directory");

		fixtures.pngPath = fixtures.tempDir / "frame.png";
		fixtures.pngUpperPath = fixtures.tempDir / "frame_upper.PNG";
		fixtures.jpgPath = fixtures.tempDir / "frame.jpg";
		fixtures.jpegPath = fixtures.tempDir / "frame.jpeg";
		fixtures.jpgUpperPath = fixtures.tempDir / "frame_upper.JPG";
		fixtures.bmpPath = fixtures.tempDir / "frame.bmp";
		fixtures.missingPngPath = fixtures.tempDir / "does_not_exist.png";
		fixtures.truncatedPngPath = fixtures.tempDir / "trunc.png";
		fixtures.truncatedJpgPath = fixtures.tempDir / "trunc.jpg";
		fixtures.emptyPngPath = fixtures.tempDir / "empty.png";
		fixtures.garbageJpgPath = fixtures.tempDir / "garbage.jpg";
		fixtures.bmpAsPngPath = fixtures.tempDir / "bmp_spoof.png";
		fixtures.pngAsJpgPath = fixtures.tempDir / "png_spoof.jpg";
		fixtures.unsupportedTxtPath = fixtures.tempDir / "invalid.txt";

		__TEST_CHECK(128U > fixtures.bmpPath.string().size(), "BMP fixture path must stay under OpenFile 128-char limit");

		fixtures.pngPixels = BuildPngPixels();
		fixtures.bmpPixels = BuildBmpPixels();

		WritePngFixture(fixtures.pngPath, 4U, 4U, fixtures.pngPixels);
		std::filesystem::copy_file(fixtures.pngPath, fixtures.pngUpperPath, std::filesystem::copy_options::overwrite_existing);

		WriteJpegFixture(fixtures.jpgPath, 16U, 16U);
		std::filesystem::copy_file(fixtures.jpgPath, fixtures.jpegPath, std::filesystem::copy_options::overwrite_existing);
		std::filesystem::copy_file(fixtures.jpgPath, fixtures.jpgUpperPath, std::filesystem::copy_options::overwrite_existing);

		__TEST_CHECK(WriteBmp24Fixture(fixtures.bmpPath, 4, 4, fixtures.bmpPixels), "Failed to write 24-bit BMP fixture");

		const std::vector<unsigned __int8> pngBytes = ReadBytesFromFile(fixtures.pngPath);
		const std::vector<unsigned __int8> jpgBytes = ReadBytesFromFile(fixtures.jpgPath);
		const std::vector<unsigned __int8> bmpBytes = ReadBytesFromFile(fixtures.bmpPath);

		const size_t pngTruncSize = (pngBytes.size() > 32U) ? 32U : (pngBytes.size() / 2U);
		const size_t jpgTruncSize = (jpgBytes.size() > 40U) ? 40U : (jpgBytes.size() / 2U);
		__TEST_CHECK(WriteBytesToFile(fixtures.truncatedPngPath, std::vector<unsigned __int8>(pngBytes.begin(), pngBytes.begin() + static_cast<std::ptrdiff_t>(pngTruncSize))), "Failed to write truncated PNG");
		__TEST_CHECK(WriteBytesToFile(fixtures.truncatedJpgPath, std::vector<unsigned __int8>(jpgBytes.begin(), jpgBytes.begin() + static_cast<std::ptrdiff_t>(jpgTruncSize))), "Failed to write truncated JPEG");
		__TEST_CHECK(WriteBytesToFile(fixtures.emptyPngPath, std::vector<unsigned __int8>()), "Failed to write empty PNG");

		const std::vector<unsigned __int8> garbageBytes = { 0xDE, 0xAD, 0xBE, 0xEF, 0x13, 0x37, 0x42, 0x99, 0x00, 0xFF, 0x55, 0xAA, 0x11, 0x22, 0x33, 0x44 };
		__TEST_CHECK(WriteBytesToFile(fixtures.garbageJpgPath, garbageBytes), "Failed to write garbage JPEG");
		__TEST_CHECK(WriteBytesToFile(fixtures.bmpAsPngPath, bmpBytes), "Failed to write BMP spoofed as PNG");
		__TEST_CHECK(WriteBytesToFile(fixtures.pngAsJpgPath, pngBytes), "Failed to write PNG spoofed as JPG");
		__TEST_CHECK(WriteTextFile(fixtures.unsupportedTxtPath, "not an image"), "Failed to write unsupported .txt file");
		return true;
	}

	bool CheckExactPngImage(Image& image, const std::vector<RGBAInfo>& expectedPixels)
	{
		__TEST_CHECK(true == image.isLoaded(), "PNG image should be loaded");
		__TEST_CHECK(4 == image.getImageInfo().getWidth(), "PNG width should be 4");
		__TEST_CHECK(4 == image.getImageInfo().getHeight(), "PNG height should be 4");
		__TEST_CHECK(32 == image.getImageInfo().getColorDepth(), "PNG colorDepth should be 32");
		__TEST_CHECK(true == image.getImageInfo().isRGBA(), "PNG isRGBA should be true");
		__TEST_CHECK(expectedPixels.size() == image.getImage().size(), "PNG pixel count should be 16");

		for ( size_t i = 0; i < expectedPixels.size(); ++i )
		{
			const RGBAInfo& expected = expectedPixels[i];
			const RGBAInfo& actual = image.getImage()[i];
			__TEST_CHECK(PixelEquals(actual, expected.r, expected.g, expected.b, expected.a), "PNG pixel mismatch (channel order or straight alpha)");
		}
		return true;
	}

	bool CheckJpegImage(Image& image, const char* label)
	{
		__TEST_CHECK(true == image.isLoaded(), "JPEG image should be loaded");
		__TEST_CHECK(16 == image.getImageInfo().getWidth(), "JPEG width should be 16");
		__TEST_CHECK(16 == image.getImageInfo().getHeight(), "JPEG height should be 16");
		__TEST_CHECK(32 == image.getImageInfo().getColorDepth(), "JPEG colorDepth should be 32");
		__TEST_CHECK(true == image.getImageInfo().isRGBA(), "JPEG isRGBA should be true");
		__TEST_CHECK(256U == image.getImage().size(), "JPEG pixel count should be 256");

		__int32 maxInteriorDiff = 0;
		for ( __int32 y = 0; y < 16; ++y )
		{
			for ( __int32 x = 0; x < 16; ++x )
			{
				const RGBAInfo& px = image.getImage()[static_cast<size_t>(y) * 16U + static_cast<size_t>(x)];
				__TEST_CHECK(255 == px.a, "Every JPEG pixel must have alpha == 255");

				const bool inLeftInterior = (1 <= x && x <= 6);
				const bool inRightInterior = (9 <= x && x <= 14);
				const bool inTopInterior = (1 <= y && y <= 6);
				const bool inBottomInterior = (9 <= y && y <= 14);
				if ( (inLeftInterior || inRightInterior) && (inTopInterior || inBottomInterior) )
				{
					__int32 expR = 0;
					__int32 expG = 0;
					__int32 expB = 0;
					if ( inTopInterior && inLeftInterior )
					{
						expR = 255;
					}
					else if ( inTopInterior && inRightInterior )
					{
						expG = 255;
					}
					else if ( inBottomInterior && inLeftInterior )
					{
						expB = 255;
					}
					else
					{
						expR = 255;
						expG = 255;
					}
					const __int32 diffR = std::abs(static_cast<__int32>(px.r) - expR);
					const __int32 diffG = std::abs(static_cast<__int32>(px.g) - expG);
					const __int32 diffB = std::abs(static_cast<__int32>(px.b) - expB);
					if ( diffR > maxInteriorDiff ) { maxInteriorDiff = diffR; }
					if ( diffG > maxInteriorDiff ) { maxInteriorDiff = diffG; }
					if ( diffB > maxInteriorDiff ) { maxInteriorDiff = diffB; }
					__TEST_CHECK(16 >= diffR && 16 >= diffG && 16 >= diffB, "JPEG quadrant interior pixel exceeds tolerance 16");
				}
			}
		}
		std::cout << "  INFO: " << label << " max interior RGB diff = " << maxInteriorDiff << std::endl;
		return true;
	}

	bool TestWicLoadPngExact(const TestFixtures& fixtures)
	{
		ResetManagers();
		WICImageLoader loader;

		const std::filesystem::path paths[2] = { fixtures.pngPath, fixtures.pngUpperPath };
		for ( size_t i = 0; i < 2U; ++i )
		{
			std::pair<size_t, Image&> loaded = loader.load(paths[i]);
			const size_t id = loaded.first;
			ScopeExit releaseGuard([id] () { ImageManager::release(id); });
			__TEST_CHECK(CheckExactPngImage(loaded.second, fixtures.pngPixels), "PNG exact check failed");
		}
		__TEST_CHECK(VerifyNoLeakedSlots(8U), "TestWicLoadPngExact leaked slots");
		std::cout << "PASS: TestWicLoadPngExact" << std::endl;
		return true;
	}

	bool TestWicLoadJpegOpaqueAndTolerance(const TestFixtures& fixtures)
	{
		ResetManagers();
		WICImageLoader loader;

		const std::pair<std::filesystem::path, const char*> cases[3] = {
			{ fixtures.jpgPath, ".jpg" },
			{ fixtures.jpegPath, ".jpeg" },
			{ fixtures.jpgUpperPath, ".JPG" }
		};
		for ( size_t i = 0; i < 3U; ++i )
		{
			std::pair<size_t, Image&> loaded = loader.load(cases[i].first);
			const size_t id = loaded.first;
			ScopeExit releaseGuard([id] () { ImageManager::release(id); });
			__TEST_CHECK(CheckJpegImage(loaded.second, cases[i].second), "JPEG opaque/tolerance check failed");
		}
		__TEST_CHECK(VerifyNoLeakedSlots(8U), "TestWicLoadJpegOpaqueAndTolerance leaked slots");
		std::cout << "PASS: TestWicLoadJpegOpaqueAndTolerance" << std::endl;
		return true;
	}

	bool TestWicFailureNoLeak(const TestFixtures& fixtures)
	{
		ResetManagers();
		const size_t sentinelBefore = ImageManager::alloc();
		ImageManager::release(sentinelBefore);

		const std::pair<std::filesystem::path, const char*> badCases[8] = {
			{ fixtures.missingPngPath, "missing .png" },
			{ fixtures.truncatedPngPath, "truncated .png" },
			{ fixtures.truncatedJpgPath, "truncated .jpg" },
			{ fixtures.emptyPngPath, "empty 0-byte .png" },
			{ fixtures.garbageJpgPath, "garbage .jpg" },
			{ fixtures.bmpAsPngPath, "BMP spoofed as .png" },
			{ fixtures.pngAsJpgPath, "PNG spoofed as .jpg" },
			{ fixtures.unsupportedTxtPath, "unsupported .txt" }
		};

		WICImageLoader loader;
		for ( size_t i = 0; i < 8U; ++i )
		{
			bool threw = false;
			try
			{
				std::pair<size_t, Image&> unexpected = loader.load(badCases[i].first);
				ImageManager::release(unexpected.first);
			}
			catch ( const std::exception& )
			{
				threw = true;
			}
			__TEST_CHECK(true == threw, badCases[i].second);
			__TEST_CHECK(VerifyNoLeakedSlots(16U), "Slot leaked after failed WICImageLoader::load");
		}

		const size_t sentinelAfter = ImageManager::alloc();
		ImageManager::release(sentinelAfter);
		__TEST_CHECK(sentinelBefore == sentinelAfter, "Next allocated Image ID must match recycled baseline sentinel");
		std::cout << "PASS: TestWicFailureNoLeak" << std::endl;
		return true;
	}

	bool TestWicUnicodePath(const TestFixtures& fixtures)
	{
		ResetManagers();
		const std::filesystem::path unicodePath = fixtures.tempDir / std::filesystem::path(L"\u6D4B\u8BD5_\u03B1.png");
		try
		{
			std::filesystem::copy_file(fixtures.pngPath, unicodePath, std::filesystem::copy_options::overwrite_existing);
		}
		catch ( const std::exception& ex )
		{
			std::cout << "FAIL: TestWicUnicodePath copy failed: " << ex.what() << std::endl;
			return false;
		}
		ScopeExit removeUnicode([unicodePath] ()
		{
			std::error_code ec;
			std::filesystem::remove(unicodePath, ec);
		});

		WICImageLoader loader;
		try
		{
			std::pair<size_t, Image&> loaded = loader.load(unicodePath);
			const size_t id = loaded.first;
			ScopeExit releaseGuard([id] () { ImageManager::release(id); });
			__TEST_CHECK(CheckExactPngImage(loaded.second, fixtures.pngPixels), "Unicode PNG pixel check failed");
		}
		catch ( const std::exception& ex )
		{
			std::cout << "FAIL: TestWicUnicodePath load failed: " << ex.what() << std::endl;
			return false;
		}
		__TEST_CHECK(VerifyNoLeakedSlots(8U), "TestWicUnicodePath leaked slots");
		std::cout << "PASS: TestWicUnicodePath" << std::endl;
		return true;
	}

	bool TestMixedIfclipAndIfsprite(const TestFixtures& fixtures)
	{
		ResetManagers();
		const std::filesystem::path mixedClipPath = fixtures.tempDir / "mixed.ifclip";
		const std::filesystem::path singlePngClipPath = fixtures.tempDir / "single_png.ifclip";
		const std::filesystem::path spritePath = fixtures.tempDir / "mixed.ifsprite";
		const std::filesystem::path badKeySpritePath = fixtures.tempDir / "bad_key.ifsprite";
		const std::filesystem::path mixSpriteFirstPath = fixtures.tempDir / "mix_sprite_first.ifsprite";
		const std::filesystem::path mixClipFirstPath = fixtures.tempDir / "mix_clip_first.ifsprite";
		const std::filesystem::path dupClipSpritePath = fixtures.tempDir / "dup_clip.ifsprite";

		std::ostringstream clipContent;
		clipContent << "path = " << fixtures.tempDir.string() << "\n";
		clipContent << "framerate = 12\n";
		clipContent << "anim = frame.bmp, frame.jpg, frame.jpeg, frame_upper.PNG, \n";
		__TEST_CHECK(WriteTextFile(mixedClipPath, clipContent.str()), "Failed to write mixed.ifclip");

		std::ostringstream singleClipContent;
		singleClipContent << "path = " << fixtures.tempDir.string() << "\n";
		singleClipContent << "framerate = 10\n";
		singleClipContent << "anim = frame.png\n";
		__TEST_CHECK(WriteTextFile(singlePngClipPath, singleClipContent.str()), "Failed to write single_png.ifclip");

		// Verify AnimationLoader does NOT clobber global ImageManager loader.
		bool sentinelHit = false;
		ImageManager::setLoader(std::make_unique<SentinelImageLoader>(sentinelHit));
		ScopeExit restoreLoader([] () { ImageManager::setLoader(nullptr); });

		{
			AnimationLoader animLoader;
			std::pair<size_t, Animation&> loadedAnim = animLoader.load(mixedClipPath);
			const size_t animId = loadedAnim.first;
			ScopeExit releaseAnim([animId] () { AnimationManager::release(animId); });

			__TEST_CHECK(false == sentinelHit, "AnimationLoader must not invoke or clobber global ImageManager loader");
			__TEST_CHECK(4U == loadedAnim.second.getClip().size(), "Mixed clip should contain 4 frames");
			__TEST_CHECK(1.0f > std::fabs(loadedAnim.second.getFrameRate() - 12.0f), "Mixed clip framerate should be 12");

			ObserverPtr<Image> f0 = loadedAnim.second.getImageByIndex(0U);
			ObserverPtr<Image> f1 = loadedAnim.second.getImageByIndex(1U);
			ObserverPtr<Image> f2 = loadedAnim.second.getImageByIndex(2U);
			ObserverPtr<Image> f3 = loadedAnim.second.getImageByIndex(3U);
			__TEST_CHECK(nullptr != f0.get() && nullptr != f1.get() && nullptr != f2.get() && nullptr != f3.get(), "All 4 clip frames must resolve");

			// Frame 0: legacy 24-bit BMP
			__TEST_CHECK(false == f0->getImageInfo().isRGBA(), "BMP frame must have isRGBA() == false");
			__TEST_CHECK(24 == f0->getImageInfo().getColorDepth(), "BMP frame must have colorDepth == 24");
			__TEST_CHECK(fixtures.bmpPixels.size() == f0->getImage().size(), "BMP pixel count should be 16");
			for ( size_t i = 0; i < fixtures.bmpPixels.size(); ++i )
			{
				const RGBAInfo& exp = fixtures.bmpPixels[i];
				__TEST_CHECK(PixelEquals(f0->getImage()[i], exp.r, exp.g, exp.b, 255), "BMP frame pixel mismatch");
			}

			// Frame 1 & 2: JPEG
			__TEST_CHECK(CheckJpegImage(*f1, "mixed[1] .jpg"), "Mixed clip frame 1 (.jpg) check failed");
			__TEST_CHECK(CheckJpegImage(*f2, "mixed[2] .jpeg"), "Mixed clip frame 2 (.jpeg) check failed");

			// Frame 3: uppercase PNG
			__TEST_CHECK(CheckExactPngImage(*f3, fixtures.pngPixels), "Mixed clip frame 3 (.PNG) check failed");

			// Without transparent key, revisions are strictly monotonic in load order: f0 < f1 < f2 < f3.
			__TEST_CHECK(f0->getRevision() < f1->getRevision(), "Unkeyed revision order f0 < f1");
			__TEST_CHECK(f1->getRevision() < f2->getRevision(), "Unkeyed revision order f1 < f2");
			__TEST_CHECK(f2->getRevision() < f3->getRevision(), "Unkeyed revision order f2 < f3");
		}
		__TEST_CHECK(VerifyNoLeakedSlots(16U), "Mixed clip AnimationLoader leaked slots");

		// Confirm global sentinel loader is still intact.
		bool sentinelThrew = false;
		try
		{
			std::pair<size_t, Image&> unexpected = ImageManager::load(fixtures.pngPath);
			ImageManager::release(unexpected.first);
		}
		catch ( const std::runtime_error& ex )
		{
			sentinelThrew = (std::string("SENTINEL_LOADER_CALLED") == ex.what());
		}
		__TEST_CHECK(true == sentinelHit && true == sentinelThrew, "Global ImageManager sentinel loader must remain intact");

		// Verify mixed .ifsprite with whitespace around '=', Repeat mode, TransparentKeyRGB, and revision bump.
		std::ostringstream spriteContent;
		spriteContent << "mode = repeat\n";
		spriteContent << "TransparentKeyRGB = #FF00FFFF\n";
		spriteContent << "clip idle = " << mixedClipPath.string() << "\n";
		__TEST_CHECK(WriteTextFile(spritePath, spriteContent.str()), "Failed to write mixed.ifsprite");

		{
			IfspriteSpriteLoader spriteLoader;
			SpriteLoadResult result = spriteLoader.load(spritePath);
			ScopeExit releaseSprite([&result] ()
			{
				for ( const auto& [name, animId] : result.animations )
				{
					AnimationManager::release(animId);
				}
			});

			__TEST_CHECK(ScaleMode::Repeat == result.scaleMode, "mode = repeat must set ScaleMode::Repeat");
			__TEST_CHECK(1U == result.animations.size(), "Sprite should contain 1 clip");
			__TEST_CHECK(result.animations.end() != result.animations.find("idle"), "Sprite should expose clip idle");

			ObserverPtr<Animation> idleAnim = AnimationManager::get(result.animations["idle"]);
			__TEST_CHECK(nullptr != idleAnim.get(), "idle animation must resolve");
			__TEST_CHECK(4U == idleAnim->getClip().size(), "idle clip should contain 4 frames");

			ObserverPtr<Image> bmpFrame = idleAnim->getImageByIndex(0U);
			ObserverPtr<Image> jpgFrame = idleAnim->getImageByIndex(1U);
			ObserverPtr<Image> jpegFrame = idleAnim->getImageByIndex(2U);
			ObserverPtr<Image> pngFrame = idleAnim->getImageByIndex(3U);
			__TEST_CHECK(
				nullptr != bmpFrame.get() && nullptr != jpgFrame.get() && nullptr != jpegFrame.get() && nullptr != pngFrame.get(),
				"All 4 keyed sprite frames must resolve");

			// Keyed BMP: (255,0,255,255) -> (0,0,0,0); other pixels unchanged.
			for ( size_t i = 0; i < fixtures.bmpPixels.size(); ++i )
			{
				const RGBAInfo& exp = fixtures.bmpPixels[i];
				const RGBAInfo& act = bmpFrame->getImage()[i];
				if ( 255 == exp.r && 0 == exp.g && 255 == exp.b )
				{
					__TEST_CHECK(PixelEquals(act, 0, 0, 0, 0), "BMP transparent-key pixel must become (0,0,0,0)");
				}
				else
				{
					__TEST_CHECK(PixelEquals(act, exp.r, exp.g, exp.b, 255), "Non-key BMP pixel must remain untouched");
				}
			}

			// Keyed PNG: (255,0,255,255) -> (0,0,0,0); semi-transparent (incl. 255,0,255,128) untouched.
			for ( size_t i = 0; i < fixtures.pngPixels.size(); ++i )
			{
				const RGBAInfo& exp = fixtures.pngPixels[i];
				const RGBAInfo& act = pngFrame->getImage()[i];
				if ( 255 == exp.r && 0 == exp.g && 255 == exp.b && 255 == exp.a )
				{
					__TEST_CHECK(PixelEquals(act, 0, 0, 0, 0), "PNG transparent-key pixel must become (0,0,0,0)");
				}
				else
				{
					__TEST_CHECK(PixelEquals(act, exp.r, exp.g, exp.b, exp.a), "Non-key and semi-transparent PNG pixels must remain untouched");
				}
			}

			// Transparent key modified BMP and PNG AFTER initial load of all 4 frames, so their revisions exceed JPEG frames.
			__TEST_CHECK(jpgFrame->getRevision() < jpegFrame->getRevision(), "Unmodified JPEG revision order preserved");
			__TEST_CHECK(bmpFrame->getRevision() > jpegFrame->getRevision(), "BMP revision must increase when transparent key modifies pixels");
			__TEST_CHECK(pngFrame->getRevision() > bmpFrame->getRevision(), "PNG revision must increase when transparent key modifies pixels");
		}
		__TEST_CHECK(VerifyNoLeakedSlots(16U), "Mixed .ifsprite leaked slots");

		// Invalid TransparentKeyRGB = NOTHEX with whitespace around '='.
		__TEST_CHECK(WriteTextFile(badKeySpritePath, "mode = fixed\nTransparentKeyRGB = NOTHEX\nclip idle = " + mixedClipPath.string() + "\n"), "Failed to write bad_key.ifsprite");
		{
			IfspriteSpriteLoader spriteLoader;
			bool threw = false;
			std::string errorMessage;
			try
			{
				SpriteLoadResult unexpected = spriteLoader.load(badKeySpritePath);
				for ( const auto& [name, animId] : unexpected.animations )
				{
					AnimationManager::release(animId);
				}
			}
			catch ( const std::exception& ex )
			{
				threw = true;
				errorMessage = ex.what();
			}
			__TEST_CHECK(true == threw, "TransparentKeyRGB = NOTHEX must throw");
			if ( std::string::npos == errorMessage.find("TransparentKeyRGB") )
			{
				std::cout << "FAIL: Unexpected bad_key exception message: " << errorMessage << std::endl;
				return false;
			}
			__TEST_CHECK(VerifyNoLeakedSlots(16U), "bad_key.ifsprite leaked slots");
		}

		// Mixing sprite and clip: sprite before clip.
		__TEST_CHECK(WriteTextFile(mixSpriteFirstPath, "mode = fixed\nsprite = missing.ase\nclip idle = " + mixedClipPath.string() + "\n"), "Failed to write mix_sprite_first.ifsprite");
		{
			IfspriteSpriteLoader spriteLoader;
			bool threw = false;
			std::string errorMessage;
			try
			{
				SpriteLoadResult unexpected = spriteLoader.load(mixSpriteFirstPath);
				for ( const auto& [name, animId] : unexpected.animations )
				{
					AnimationManager::release(animId);
				}
			}
			catch ( const std::exception& ex )
			{
				threw = true;
				errorMessage = ex.what();
			}
			__TEST_CHECK(true == threw, "Mixing sprite before clip must throw");
			if ( std::string::npos == errorMessage.find("cannot mix sprite and clip") )
			{
				std::cout << "FAIL: Unexpected mix_sprite_first exception message: " << errorMessage << std::endl;
				return false;
			}
			__TEST_CHECK(VerifyNoLeakedSlots(16U), "mix_sprite_first.ifsprite leaked slots");
		}

		// Mixing sprite and clip: clip before sprite.
		__TEST_CHECK(WriteTextFile(mixClipFirstPath, "mode = fixed\nclip idle = " + mixedClipPath.string() + "\nsprite = missing.ase\n"), "Failed to write mix_clip_first.ifsprite");
		{
			IfspriteSpriteLoader spriteLoader;
			bool threw = false;
			std::string errorMessage;
			try
			{
				SpriteLoadResult unexpected = spriteLoader.load(mixClipFirstPath);
				for ( const auto& [name, animId] : unexpected.animations )
				{
					AnimationManager::release(animId);
				}
			}
			catch ( const std::exception& ex )
			{
				threw = true;
				errorMessage = ex.what();
			}
			__TEST_CHECK(true == threw, "Mixing clip before sprite must throw");
			if ( std::string::npos == errorMessage.find("cannot mix sprite and clip") )
			{
				std::cout << "FAIL: Unexpected mix_clip_first exception message: " << errorMessage << std::endl;
				return false;
			}
			__TEST_CHECK(VerifyNoLeakedSlots(16U), "mix_clip_first.ifsprite leaked slots");
		}

		// Duplicate clip idle = ... must release previous animation ID without leaking.
		std::ostringstream dupContent;
		dupContent << "mode = fixed\n";
		dupContent << "clip idle = " << mixedClipPath.string() << "\n";
		dupContent << "clip idle = " << singlePngClipPath.string() << "\n";
		__TEST_CHECK(WriteTextFile(dupClipSpritePath, dupContent.str()), "Failed to write dup_clip.ifsprite");
		{
			IfspriteSpriteLoader spriteLoader;
			SpriteLoadResult result = spriteLoader.load(dupClipSpritePath);
			ScopeExit releaseSprite([&result] ()
			{
				for ( const auto& [name, animId] : result.animations )
				{
					AnimationManager::release(animId);
				}
			});
			__TEST_CHECK(1U == result.animations.size(), "Duplicate clip should leave 1 entry");
			ObserverPtr<Animation> idleAnim = AnimationManager::get(result.animations["idle"]);
			__TEST_CHECK(nullptr != idleAnim.get() && 1U == idleAnim->getClip().size(), "Duplicate clip must replace previous with 1-frame clip");
		}
		__TEST_CHECK(VerifyNoLeakedSlots(16U), "Duplicate clip leaked previous animation/image slots");

		std::cout << "PASS: TestMixedIfclipAndIfsprite" << std::endl;
		return true;
	}

	bool TestMixedClipAndSpriteRollback(const TestFixtures& fixtures)
	{
		const std::filesystem::path badJpgClipPath = fixtures.tempDir / "rollback_bad_jpg.ifclip";
		const std::filesystem::path badExtClipPath = fixtures.tempDir / "rollback_bad_ext.ifclip";
		const std::filesystem::path emptyClipPath = fixtures.tempDir / "rollback_empty.ifclip";
		const std::filesystem::path okClipPath = fixtures.tempDir / "rollback_ok.ifclip";
		const std::filesystem::path spriteRollbackPath = fixtures.tempDir / "rollback.ifsprite";

		const std::string basePathLine = "path = " + fixtures.tempDir.string() + "\nframerate = 10\n";
		__TEST_CHECK(WriteTextFile(badJpgClipPath, basePathLine + "anim = frame.png, trunc.jpg\n"), "Failed to write rollback_bad_jpg.ifclip");
		__TEST_CHECK(WriteTextFile(badExtClipPath, basePathLine + "anim = frame.png, invalid.txt\n"), "Failed to write rollback_bad_ext.ifclip");
		__TEST_CHECK(WriteTextFile(emptyClipPath, basePathLine + "anim =\n"), "Failed to write rollback_empty.ifclip");
		__TEST_CHECK(WriteTextFile(okClipPath, basePathLine + "anim = frame.png, frame.jpg\n"), "Failed to write rollback_ok.ifclip");
		__TEST_CHECK(WriteTextFile(spriteRollbackPath, "mode = fixed\nclip ok = " + okClipPath.string() + "\nclip bad = " + badJpgClipPath.string() + "\n"), "Failed to write rollback.ifsprite");

		const std::pair<std::filesystem::path, const char*> clipCases[3] = {
			{ badJpgClipPath, "valid PNG + corrupt JPEG" },
			{ badExtClipPath, "valid PNG + unsupported .txt" },
			{ emptyClipPath, "empty anim =" }
		};

		for ( size_t i = 0; i < 3U; ++i )
		{
			ResetManagers();
			AnimationLoader animLoader;
			bool threw = false;
			try
			{
				std::pair<size_t, Animation&> unexpected = animLoader.load(clipCases[i].first);
				AnimationManager::release(unexpected.first);
			}
			catch ( const std::exception& )
			{
				threw = true;
			}
			__TEST_CHECK(true == threw, clipCases[i].second);
			__TEST_CHECK(VerifyNoLeakedSlots(32U), "AnimationLoader rollback leaked slots");
			const size_t imgProbe = ImageManager::alloc();
			const size_t animProbe = AnimationManager::alloc();
			ImageManager::release(imgProbe);
			AnimationManager::release(animProbe);
			__TEST_CHECK(1U == imgProbe, "ImageManager baseline ID should recycle to 1 after clip rollback");
			__TEST_CHECK(1U == animProbe, "AnimationManager baseline ID should recycle to 1 after clip rollback");
		}

		// Sprite rollback: valid clip ok + failing clip bad.
		ResetManagers();
		{
			IfspriteSpriteLoader spriteLoader;
			bool threw = false;
			try
			{
				SpriteLoadResult unexpected = spriteLoader.load(spriteRollbackPath);
				for ( const auto& [name, animId] : unexpected.animations )
				{
					AnimationManager::release(animId);
				}
			}
			catch ( const std::exception& )
			{
				threw = true;
			}
			__TEST_CHECK(true == threw, "Sprite with valid ok + failing bad clip must throw");
			__TEST_CHECK(VerifyNoLeakedSlots(32U), "IfspriteSpriteLoader rollback leaked slots");
			// LIFO mFreeIds returns released IDs in reverse release order; verify all 3 image slots
			// and both animation slots are recycled with zero monotonic growth.
			std::vector<size_t> imgProbes;
			for ( size_t p = 0; p < 3U; ++p )
			{
				const size_t probeId = ImageManager::alloc();
				__TEST_CHECK(1U <= probeId && 3U >= probeId, "ImageManager ID should recycle within {1..3} after sprite rollback");
				for ( size_t prev : imgProbes )
				{
					__TEST_CHECK(prev != probeId, "ImageManager returned duplicate live ID");
				}
				imgProbes.push_back(probeId);
			}
			for ( size_t probeId : imgProbes )
			{
				ImageManager::release(probeId);
			}

			std::vector<size_t> animProbes;
			for ( size_t p = 0; p < 2U; ++p )
			{
				const size_t probeId = AnimationManager::alloc();
				__TEST_CHECK(1U <= probeId && 2U >= probeId, "AnimationManager ID should recycle within {1..2} after sprite rollback");
				for ( size_t prev : animProbes )
				{
					__TEST_CHECK(prev != probeId, "AnimationManager returned duplicate live ID");
				}
				animProbes.push_back(probeId);
			}
			for ( size_t probeId : animProbes )
			{
				AnimationManager::release(probeId);
			}
		}

		std::cout << "PASS: TestMixedClipAndSpriteRollback" << std::endl;
		return true;
	}

	bool TestRepeatedLoadReleaseLifecycle(const TestFixtures& fixtures)
	{
		ResetManagers();
		const std::filesystem::path clipPath = fixtures.tempDir / "lifecycle.ifclip";
		const std::filesystem::path spritePath = fixtures.tempDir / "lifecycle.ifsprite";
		__TEST_CHECK(WriteTextFile(clipPath, "path = " + fixtures.tempDir.string() + "\nframerate = 12\nanim = frame.bmp, frame.jpg, frame_upper.PNG\n"), "Failed to write lifecycle.ifclip");
		__TEST_CHECK(WriteTextFile(spritePath, "mode = repeat\nclip idle = " + clipPath.string() + "\n"), "Failed to write lifecycle.ifsprite");

		WICImageLoader wicLoader;
		IfspriteSpriteLoader spriteLoader;

		size_t maxImgIdWarmup = 0U;
		size_t maxAnimIdWarmup = 0U;

		for ( __int32 iter = 0; iter < 50; ++iter )
		{
			std::pair<size_t, Image&> pngLoaded = wicLoader.load(fixtures.pngPath);
			const size_t pngId = pngLoaded.first;
			ScopeExit releasePng([pngId] () { ImageManager::release(pngId); });

			std::pair<size_t, Image&> jpgLoaded = wicLoader.load(fixtures.jpgPath);
			const size_t jpgId = jpgLoaded.first;
			ScopeExit releaseJpg([jpgId] () { ImageManager::release(jpgId); });

			SpriteLoadResult sprite = spriteLoader.load(spritePath);
			ScopeExit releaseSprite([&sprite] ()
			{
				for ( const auto& [name, animId] : sprite.animations )
				{
					AnimationManager::release(animId);
				}
			});

			__TEST_CHECK(CheckExactPngImage(pngLoaded.second, fixtures.pngPixels), "Lifecycle PNG integrity mismatch");
			__TEST_CHECK(255 == jpgLoaded.second.getImage()[0].a, "Lifecycle JPEG alpha mismatch");

			const size_t animId = sprite.animations["idle"];
			ObserverPtr<Animation> animPtr = AnimationManager::get(animId);
			__TEST_CHECK(nullptr != animPtr.get() && 3U == animPtr->getClip().size(), "Lifecycle sprite clip invalid");
			__TEST_CHECK(CheckExactPngImage(*animPtr->getImageByIndex(2U), fixtures.pngPixels), "Lifecycle sprite PNG integrity mismatch");

			size_t iterMaxImgId = (pngId > jpgId) ? pngId : jpgId;
			for ( size_t imgId : animPtr->getClip() )
			{
				if ( imgId > iterMaxImgId )
				{
					iterMaxImgId = imgId;
				}
			}

			if ( 0 == iter )
			{
				maxImgIdWarmup = iterMaxImgId;
				maxAnimIdWarmup = animId;
			}
			else
			{
				__TEST_CHECK(iterMaxImgId <= maxImgIdWarmup, "ImageManager ID grew monotonically across lifecycle iterations");
				__TEST_CHECK(animId <= maxAnimIdWarmup, "AnimationManager ID grew monotonically across lifecycle iterations");
			}
		}

		__TEST_CHECK(VerifyNoLeakedSlots(32U), "Lifecycle test leaked slots");

		// Allocate maxImgIdWarmup IDs and confirm all stay within the warmup ceiling.
		std::vector<size_t> imgProbes;
		for ( size_t i = 0; i < maxImgIdWarmup; ++i )
		{
			const size_t probeId = ImageManager::alloc();
			imgProbes.push_back(probeId);
			__TEST_CHECK(probeId <= maxImgIdWarmup, "ImageManager recycled pool shrunk (leak detected)");
		}
		for ( size_t probeId : imgProbes )
		{
			ImageManager::release(probeId);
		}

		std::vector<size_t> animProbes;
		for ( size_t i = 0; i < maxAnimIdWarmup; ++i )
		{
			const size_t probeId = AnimationManager::alloc();
			animProbes.push_back(probeId);
			__TEST_CHECK(probeId <= maxAnimIdWarmup, "AnimationManager recycled pool shrunk (leak detected)");
		}
		for ( size_t probeId : animProbes )
		{
			AnimationManager::release(probeId);
		}

		std::cout << "PASS: TestRepeatedLoadReleaseLifecycle (maxImgId=" << maxImgIdWarmup
			<< ", maxAnimId=" << maxAnimIdWarmup << ")" << std::endl;
		return true;
	}
}

int main()
{
	try
	{
		TestFixtures fixtures;
		ScopeExit cleanupTemp([&fixtures] ()
		{
			if ( !fixtures.tempDir.empty() )
			{
				std::error_code ec;
				std::filesystem::remove_all(fixtures.tempDir, ec);
			}
		});

		if ( !CreateFixtures(fixtures) )
		{
			std::cout << "FAIL: Fixture generation failed." << std::endl;
			return 1;
		}

		bool passed = true;
		passed = TestWicLoadPngExact(fixtures) && passed;
		passed = TestWicLoadJpegOpaqueAndTolerance(fixtures) && passed;
		passed = TestWicFailureNoLeak(fixtures) && passed;
		passed = TestWicUnicodePath(fixtures) && passed;
		passed = TestMixedIfclipAndIfsprite(fixtures) && passed;
		passed = TestMixedClipAndSpriteRollback(fixtures) && passed;
		passed = TestRepeatedLoadReleaseLifecycle(fixtures) && passed;

		AnimationManager::finalize();
		ImageManager::finalize();

		std::cout << (passed ? "All IsatroniaWicTests passed." : "IsatroniaWicTests failed.") << std::endl;
		return passed ? 0 : 1;
	}
	catch ( const std::exception& ex )
	{
		std::cout << "FATAL: " << ex.what() << std::endl;
		return 2;
	}
	catch ( ... )
	{
		std::cout << "FATAL: unknown exception" << std::endl;
		return 2;
	}
}
