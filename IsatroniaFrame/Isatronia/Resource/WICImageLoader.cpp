//--------------------------------------------------------------------------------------
// File: WICImageLoader.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "WICImageLoader.h"
#include "WICImageFactory.h"
#include "ImageDecode.h"
#include "../Framework/Utils.h"

#include <Windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace Isatronia::Resource
{
	namespace
	{
		void ThrowIfFailed(HRESULT _HR, const char* _MESSAGE)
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
					ThrowIfFailed(hr, "CoInitializeEx failed in WICImageLoader");
				}
				return;
			}

			ComScope(const ComScope&) = delete;
			ComScope& operator=(const ComScope&) = delete;
			ComScope(ComScope&&) = delete;
			ComScope& operator=(ComScope&&) = delete;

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

		GUID GetExpectedContainerFormat(const std::string& _EXT)
		{
			if (".jpg" == _EXT || ".jpeg" == _EXT)
			{
				return GUID_ContainerFormatJpeg;
			}
			if (".png" == _EXT)
			{
				return GUID_ContainerFormatPng;
			}
			throw std::runtime_error("Unsupported image extension for WICImageLoader: " + _EXT);
		}

		using Detail::DecodedImage;

		DecodedImage DecodeWic(const std::filesystem::path& path)
		{
			std::error_code ec;
			const bool exists = std::filesystem::exists(path, ec);
			if (ec || !exists)
			{
				throw std::runtime_error("Image file does not exist: " + path.string());
			}

			const bool isRegularFile = std::filesystem::is_regular_file(path, ec);
			if (ec || !isRegularFile)
			{
				throw std::runtime_error("Image path is not a regular file: " + path.string());
			}

			const std::string extension = Framework::ToLower(path.extension().string());
			const GUID expectedContainerFormat = GetExpectedContainerFormat(extension);

			UINT width = 0;
			UINT height = 0;
			UINT bufferSize = 0;
			std::vector<RGBAInfo> pixels;

			{
				// Declare COM scope before any ComPtr so CoUninitialize runs after all releases.
				ComScope comScope;

				Microsoft::WRL::ComPtr<IWICImagingFactory> factory;
				ThrowIfFailed(
					CoCreateInstance(
						CLSID_WICImagingFactory,
						nullptr,
						CLSCTX_INPROC_SERVER,
						IID_PPV_ARGS(factory.GetAddressOf())),
					"CoCreateInstance(CLSID_WICImagingFactory) failed");

				Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
				ThrowIfFailed(
					factory->CreateDecoderFromFilename(
						path.wstring().c_str(),
						nullptr,
						GENERIC_READ,
						WICDecodeMetadataCacheOnLoad,
						decoder.GetAddressOf()),
					"IWICImagingFactory::CreateDecoderFromFilename failed");

#ifdef ISATRONIA_TEST_CREATION_TRACE
				Detail::CheckFault(Detail::ImageFault::Opened, "decoder open");
#endif
				GUID containerFormat = GUID_NULL;
				ThrowIfFailed(
					decoder->GetContainerFormat(&containerFormat),
					"IWICBitmapDecoder::GetContainerFormat failed");
				if (FALSE == IsEqualGUID(containerFormat, expectedContainerFormat))
				{
					throw std::runtime_error("Image container format does not match file extension: " + path.string());
				}

				Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
				ThrowIfFailed(
					decoder->GetFrame(0, frame.GetAddressOf()),
					"IWICBitmapDecoder::GetFrame failed");

				ThrowIfFailed(
					frame->GetSize(&width, &height),
					"IWICBitmapFrameDecode::GetSize failed");
#ifdef ISATRONIA_TEST_CREATION_TRACE
				if (Detail::g_creationTrace)
				{
					switch (Detail::g_creationTrace->fault)
					{
					case Detail::ImageFault::Dimension: width = 0x80000000U; break;
					case Detail::ImageFault::Stride: width = 0x40000000U; break;
					case Detail::ImageFault::Buffer: width = 0x20000000U; break;
					default: break;
					}
				}
#endif
				if (0 == width || 0 == height)
				{
					throw std::runtime_error("Image has zero width or height: " + path.string());
				}

				constexpr unsigned __int64 kMaxInt32 = static_cast<unsigned __int64>((std::numeric_limits<__int32>::max)());
				constexpr unsigned __int64 kMaxUint = static_cast<unsigned __int64>((std::numeric_limits<UINT>::max)());
				const unsigned __int64 width64 = static_cast<unsigned __int64>(width);
				const unsigned __int64 height64 = static_cast<unsigned __int64>(height);
				if (width64 > kMaxInt32 || height64 > kMaxInt32)
				{
					throw std::runtime_error("Image dimensions exceed INT32_MAX: " + path.string());
				}

				const unsigned __int64 stride64 = width64 * 4ULL;
				if (stride64 > kMaxUint)
				{
					throw std::runtime_error("Image stride overflows UINT: " + path.string());
				}

				const unsigned __int64 bufferSize64 = stride64 * height64;
				if (bufferSize64 > kMaxInt32 || bufferSize64 > kMaxUint)
				{
					throw std::runtime_error("Image buffer size exceeds supported limits: " + path.string());
				}

				const UINT stride = static_cast<UINT>(stride64);
				bufferSize = static_cast<UINT>(bufferSize64);
				const size_t pixelCount = static_cast<size_t>(width64 * height64);

				Microsoft::WRL::ComPtr<IWICFormatConverter> converter;
				ThrowIfFailed(
					factory->CreateFormatConverter(converter.GetAddressOf()),
					"IWICImagingFactory::CreateFormatConverter failed");
				ThrowIfFailed(
					converter->Initialize(
						frame.Get(),
						GUID_WICPixelFormat32bppRGBA,
						WICBitmapDitherTypeNone,
						nullptr,
						0.0,
						WICBitmapPaletteTypeCustom),
					"IWICFormatConverter::Initialize failed");

				auto rawBytes = Detail::Scratch(bufferSize);
				ThrowIfFailed(
					converter->CopyPixels(nullptr, stride, bufferSize, rawBytes.data()),
					"IWICFormatConverter::CopyPixels failed");

				// Explicit element assignment because RGBAInfo has virtual methods and is not trivially copyable.
				std::vector<RGBAInfo> decodedPixels(pixelCount);
				for (size_t i = 0; i < pixelCount; ++i)
				{
#ifdef ISATRONIA_TEST_CREATION_TRACE
					if (i == pixelCount / 2)
						Detail::CheckFault(Detail::ImageFault::Converting, "pixel conversion");
#endif
					const size_t offset = i * 4;
					decodedPixels[i] = RGBAInfo(
						rawBytes[offset + 0],
						rawBytes[offset + 1],
						rawBytes[offset + 2],
						rawBytes[offset + 3]);
				}

				pixels = std::move(decodedPixels);
			}

			return { width, height, bufferSize, std::move(pixels) };
		}
	}

	Memory::Handle<Image> Detail::LoadWic(Memory::IFMemory& _M, const std::filesystem::path& _PATH)
	{
		return Publish(_M, DecodeWic(_PATH));
	}

	Memory::Handle<Image> WICImageFactory::load(const std::filesystem::path& _PATH) const
	{
		return Detail::LoadWic(memory(), _PATH);
	}

	std::pair<size_t, Image&> WICImageLoader::load(std::filesystem::path path)
	{
		DecodedImage decoded = DecodeWic(path);
		const size_t imageId = ImageManager::alloc();
		try
		{
			Image& image = *ImageManager::get(imageId);
			image.unloadImage();
			image.setId(imageId);
			InitializeImage(image, std::move(decoded));
			return { imageId, image };
		}
		catch (...)
		{
			Framework::obs_ptr<Image> imagePtr = ImageManager::get(imageId);
			if (nullptr != imagePtr.get())
			{
				imagePtr->unloadImage();
			}
			ImageManager::release(imageId);
			throw;
		}
	}
}
