//--------------------------------------------------------------------------------------
// File: SyntheticImageBuilder.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <Windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Isatronia/Memory/Factory.h"
#include "Isatronia/Resource/Image.h"
#include "Isatronia/Resource/ImageInfo.h"
#include "Isatronia/Resource/RGBInfo.h"

namespace Isatronia::TestSupport
{
	class ComScope
	{
	public:
		ComScope()
			: _mShouldUninitialize(false)
		{
			const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
			if (S_OK == hr || S_FALSE == hr)
			{
				_mShouldUninitialize = true;
			}
			else if (RPC_E_CHANGED_MODE != hr)
			{
				throw std::runtime_error("CoInitializeEx failed in test support.");
			}
			return;
		}

		ComScope(const ComScope&) = delete;
		ComScope& operator=(const ComScope&) = delete;

		~ComScope()
		{
			if (_mShouldUninitialize)
			{
				CoUninitialize();
			}
			return;
		}

	private:
		bool _mShouldUninitialize;
	};

	inline void ThrowIfFailed(HRESULT _HR, const char* _MESSAGE)
	{
		if (FAILED(_HR))
		{
			std::ostringstream stream;
			stream << _MESSAGE << " (HRESULT=0x"
				<< std::hex << std::uppercase << std::setw(8) << std::setfill('0')
				<< static_cast<unsigned __int32>(_HR) << ")";
			throw std::runtime_error(stream.str());
		}
		return;
	}

	inline bool PixelEquals(
		const Isatronia::Resource::RGBAInfo& actual,
		unsigned __int8 r,
		unsigned __int8 g,
		unsigned __int8 b,
		unsigned __int8 a)
	{
		return (r == actual.r && g == actual.g && b == actual.b && a == actual.a);
	}

	inline void PopulateSolidImage(
		Isatronia::Resource::Image& image,
		__int32 width,
		__int32 height,
		unsigned __int8 r,
		unsigned __int8 g,
		unsigned __int8 b,
		unsigned __int8 a)
	{
		Isatronia::Resource::ImageInfo info;
		info.setSize(POINT{ width, height });
		info.setColorDepth(32);
		info.setBitCnt(4);
		info.setRGBA(true);
		const size_t pixelCount = static_cast<size_t>(width) * static_cast<size_t>(height);
		std::vector<Isatronia::Resource::RGBAInfo> pixels;
		pixels.reserve(pixelCount);
		for (size_t idx = 0; idx < pixelCount; ++idx)
		{
			pixels.emplace_back(r, g, b, a);
		}
		image.setImage(&info, std::move(pixels));
		image.setLoadState(true);
		return;
	}

	struct ImageEnvironment
	{
		struct Desc { using Factory = ImageEnvironment; };

		ImageEnvironment(Memory::IFMemory& _M, const Desc&) : mMemory(_M) {}

		Memory::IFMemory& mMemory;
	};

	inline Memory::IFMemory& ImageMemory(const Memory::IFRootFactory& _ROOT)
	{
		return _ROOT.create(ImageEnvironment::Desc{}).mMemory;
	}

	inline Memory::Handle<Resource::Image> CreateManagedSolidImage(
		Memory::IFMemory& memory,
		__int32 width,
		__int32 height,
		unsigned __int8 r,
		unsigned __int8 g,
		unsigned __int8 b,
		unsigned __int8 a)
	{
		auto image = memory.create<Resource::Image>();
		PopulateSolidImage(*image, width, height, r, g, b, a);
		return image;
	}

	inline Memory::Handle<Resource::Image> CreateManagedRedImage(
		Memory::IFMemory& memory, unsigned char red, __int32 width = 1, __int32 height = 1)
	{
		return CreateManagedSolidImage(memory, width, height, red, 0, 0, 255);
	}

	inline bool WriteBytesToFile(const std::filesystem::path& filePath, const std::vector<unsigned __int8>& bytes)
	{
		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if (!output)
		{
			return false;
		}
		if (!bytes.empty())
		{
			output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
		}
		return output.good();
	}

	inline std::vector<unsigned __int8> ReadBytesFromFile(const std::filesystem::path& filePath)
	{
		std::ifstream input(filePath, std::ios::binary);
		if (!input)
		{
			throw std::runtime_error("Failed to open file for reading: " + filePath.string());
		}
		return std::vector<unsigned __int8>(
			(std::istreambuf_iterator<char>(input)),
			std::istreambuf_iterator<char>());
	}

	inline bool WriteTextFile(const std::filesystem::path& filePath, const std::string& content)
	{
		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if (!output)
		{
			return false;
		}
		output.write(content.data(), static_cast<std::streamsize>(content.size()));
		return output.good();
	}

	inline bool WriteBmp24Fixture(
		const std::filesystem::path& filePath,
		__int32 width,
		__int32 height,
		const std::vector<Isatronia::Resource::RGBAInfo>& topDownPixels)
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
		for (__int32 y = 0; y < height; ++y)
		{
			const __int32 srcY = height - y - 1;
			for (__int32 x = 0; x < width; ++x)
			{
				const Isatronia::Resource::RGBAInfo& px =
					topDownPixels[static_cast<size_t>(srcY) * static_cast<size_t>(width) + static_cast<size_t>(x)];
				const size_t offset = static_cast<size_t>(y) * static_cast<size_t>(stride) + static_cast<size_t>(x) * 3U;
				pixelBuffer[offset + 0] = px.b;
				pixelBuffer[offset + 1] = px.g;
				pixelBuffer[offset + 2] = px.r;
			}
		}

		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if (!output)
		{
			return false;
		}
		output.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
		output.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
		output.write(reinterpret_cast<const char*>(pixelBuffer.data()), static_cast<std::streamsize>(pixelBuffer.size()));
		return output.good();
	}

	inline bool CanReopenExclusively(const std::filesystem::path& _PATH)
	{
		HANDLE file = CreateFileW(_PATH.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		return INVALID_HANDLE_VALUE != file && CloseHandle(file);
	}

	// Preserve both declared lengths for the nested clip/sprite recovery tests.
	inline void TruncateLastBmp24Row(const std::filesystem::path& _PATH, UINT _WIDTH)
	{
		const unsigned __int64 stride = (_WIDTH * 3ULL + 3ULL) & ~3ULL;
		const std::uintmax_t length = std::filesystem::file_size(_PATH);
		if (length < 54 + stride)
			throw std::invalid_argument("incomplete BMP fixture");
		std::filesystem::resize_file(_PATH, length - stride);
	}

	inline bool WriteSinglePixelBmp32Fixture(
		const std::filesystem::path& filePath,
		unsigned __int8 b,
		unsigned __int8 g,
		unsigned __int8 r,
		unsigned __int8 a)
	{
		BITMAPFILEHEADER fileHeader = {};
		fileHeader.bfType = 0x4D42;
		fileHeader.bfSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + 4;
		fileHeader.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);

		BITMAPINFOHEADER infoHeader = {};
		infoHeader.biSize = sizeof(BITMAPINFOHEADER);
		infoHeader.biWidth = 1;
		infoHeader.biHeight = 1;
		infoHeader.biPlanes = 1;
		infoHeader.biBitCount = 32;
		infoHeader.biSizeImage = 4;

		unsigned char pixelData[4] = { b, g, r, a };
		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if (!output)
		{
			return false;
		}
		output.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
		output.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
		output.write(reinterpret_cast<const char*>(pixelData), sizeof(pixelData));
		return output.good();
	}

	inline void WritePngFixture(
		const std::filesystem::path& filePath,
		unsigned __int32 width,
		unsigned __int32 height,
		const std::vector<Isatronia::Resource::RGBAInfo>& rgbaPixels)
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
		if (!isBgra && !isRgba)
		{
			throw std::runtime_error("WIC PNG encoder negotiated an unexpected pixel format.");
		}

		const unsigned __int32 stride = width * 4U;
		std::vector<BYTE> encodedBytes(static_cast<size_t>(stride) * static_cast<size_t>(height));
		for (size_t i = 0; i < rgbaPixels.size(); ++i)
		{
			const size_t offset = i * 4U;
			if (isBgra)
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

	inline void WriteJpegFixture(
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

		if (nullptr != props.Get())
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
		if (FALSE == IsEqualGUID(pixelFormat, GUID_WICPixelFormat24bppBGR))
		{
			throw std::runtime_error("WIC JPEG encoder negotiated an unexpected pixel format.");
		}

		const unsigned __int32 stride = ((width * 3U) + 3U) & ~3U;
		std::vector<BYTE> bgrBytes(static_cast<size_t>(stride) * static_cast<size_t>(height), 0U);
		for (unsigned __int32 y = 0; y < height; ++y)
		{
			for (unsigned __int32 x = 0; x < width; ++x)
			{
				unsigned __int8 r = 0;
				unsigned __int8 g = 0;
				unsigned __int8 b = 0;
				if (y < 8U && x < 8U)
				{
					r = 255;
				}
				else if (y < 8U && x >= 8U)
				{
					g = 255;
				}
				else if (y >= 8U && x < 8U)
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
} // namespace Isatronia::TestSupport
