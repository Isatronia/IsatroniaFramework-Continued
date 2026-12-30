#pragma once

#include "Image.h"
#include "Memory/IFMemory.h"
#include <filesystem>
#include <stdexcept>

namespace Isatronia::Resource::Detail
{
#ifdef ISATRONIA_TEST_CREATION_TRACE
	using Memory::Detail::g_creationTrace;
	using Memory::Detail::ImageFault;

	inline void CheckFault(ImageFault _POINT, const char* _MESSAGE)
	{
		if (g_creationTrace && g_creationTrace->fault == _POINT)
			throw std::runtime_error(_MESSAGE);
	}

	inline std::pmr::vector<BYTE> Scratch(size_t _SIZE)
	{
		return std::pmr::vector<BYTE>(_SIZE, g_creationTrace
			? g_creationTrace->scratch : std::pmr::new_delete_resource());
	}
#else
	inline std::vector<BYTE> Scratch(size_t _SIZE)
	{
		return std::vector<BYTE>(_SIZE);
	}
#endif

	struct DecodedImage
	{
		UINT width;
		UINT height;
		UINT bitCount;
		std::vector<RGBAInfo> pixels;
		WORD depth = 32;
	};

	inline void InitializeImage(Image& _IMAGE, DecodedImage&& _DATA)
	{
		_IMAGE.info().setSize({ static_cast<__int32>(_DATA.width), static_cast<__int32>(_DATA.height) });
		_IMAGE.info().setBitCnt(static_cast<__int32>(_DATA.bitCount));
		_IMAGE.info().setColorDepth(_DATA.depth);
		_IMAGE.info().setRGBA(32 == _DATA.depth);
		_IMAGE.setImage(&_IMAGE.info(), std::move(_DATA.pixels));
#ifdef ISATRONIA_TEST_CREATION_TRACE
		CheckFault(ImageFault::Initializing, "image initialization");
#endif
		_IMAGE.setLoadState(true);
	}

	inline Memory::Handle<Image> Publish(Memory::IFMemory& _M, DecodedImage&& _DATA)
	{
#ifdef ISATRONIA_TEST_CREATION_TRACE
		Memory::Detail::RecordCreation<Image>(&_M, Memory::Detail::CreationEvent::Decoded);
#endif
		Image image;
		InitializeImage(image, std::move(_DATA));
		return _M.create<Image>(std::move(image));
	}

	// Lower-level operations for clip assembly without constructing another factory.
	Memory::Handle<Image> LoadBitmap(Memory::IFMemory& _M, const std::filesystem::path& _PATH);
	Memory::Handle<Image> LoadWic(Memory::IFMemory& _M, const std::filesystem::path& _PATH);
}
