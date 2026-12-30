//--------------------------------------------------------------------------------------
// File: Image.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Image.h"
#include "Memory/CreationTrace.h"
#include "../Exceptions/exceptions.h"

#include <atomic>
#include <utility>

//#define __POSTERR(str) {MessageBoxA(0, str, L"Error", NULL);}

namespace Isatronia::Resource
{
	namespace
	{
		unsigned __int64 AllocateImageRevision()
		{
			static std::atomic<unsigned __int64> nextRevision{ 1 };
			return nextRevision.fetch_add(1, std::memory_order_relaxed);
		}
	}

	// ---------------------------------------------------
	// Methods
	// ---------------------------------------------------

	Image::Image(Image&& _I) noexcept
	{
		mImage.swap(_I.mImage);
		mImageInfo = _I.mImageInfo;
		mIsLoaded = _I.mIsLoaded;
		_mRevision = _I._mRevision;
	}

	// ---------------------------------------------------
	// Constructors
	// ---------------------------------------------------
	Image::Image()
	{
		initialize();
	}

	Image::~Image()
	{
#ifdef ISATRONIA_TEST_CREATION_TRACE
		if (Memory::Detail::g_creationTrace)
			++Memory::Detail::g_creationTrace->imageDestructions;
#endif
		finalize();
		return;
	}

	void Image::loadImage(const char* fileName)
	{
		return;
	}

	void Image::unloadImage()
	{
		mIsLoaded = false;
		_mRevision = AllocateImageRevision();
		return;
	}

	inline RGBAInfo& Image::getPixelRGBA(__int32 x, __int32 y)
	{
		if ( x < 0 || y < 0
			|| x > mImageInfo.getWidth()
			|| y > mImageInfo.getHeight() )
		{
			throw std::runtime_error("Pixel index out of range.");
		}
		return mImage[y * mImageInfo.getWidth() + x];
	}

	// ---------------------------------------------------
	// Getters And Setters
	// ---------------------------------------------------

	const ImageInfo& Image::getImageInfo() const
	{
		return mImageInfo;
	}

	const std::vector<RGBAInfo>& Image::getImage() const
	{
		return mImage;
	}

	unsigned __int64 Image::getRevision() const
	{
		return _mRevision;
	}

	bool Image::isLoaded() const
	{
		return mIsLoaded;
	}

	const RECT Image::getImageRect()
	{
		return { 0, 0, mImageInfo.getWidth(), mImageInfo.getHeight() };
	}

	const RECT Image::getTargetRect(__int32 x, __int32 y)
	{
		return { x, y, x + mImageInfo.getWidth(), y + mImageInfo.getHeight() };
	}

	ImageInfo& Image::info()
	{
		return mImageInfo;
	}

	void Image::setLoadState(bool isLoaded)
	{
		mIsLoaded = isLoaded;
		_mRevision = AllocateImageRevision();
		return;
	}

	void Image::initialize()
	{
		Resource::initialize();
		mImageInfo = ImageInfo();
		std::vector<RGBAInfo>().swap(mImage);
		mIsLoaded = false;
		_mRevision = AllocateImageRevision();
		return;
	}

	void Image::finalize()
	{
		_mRevision = AllocateImageRevision();
		return;
	}

	RGBAInfo& Image::operator[](size_t index)
	{
		if ( 0 < mImageInfo.getPixelCount()
			&& index < static_cast<size_t>(mImageInfo.getPixelCount())
			&& index < mImage.size() )
		{
			return mImage[index];
		}
		else
		{
			throw std::out_of_range("Pixel index out of range.");
		}
	}

	void Image::setImage(ImageInfo* info, std::vector<RGBAInfo>& img)
	{
		if ( nullptr != info )
		{
			if ( &mImageInfo != info )
			{
				mImageInfo = *info;
			}
			mImage.swap(img);
			_mRevision = AllocateImageRevision();
		}
		return;
	}

	void Image::setImage(ImageInfo* info, std::vector<RGBAInfo>&& img)
	{
		if ( nullptr != info )
		{
			if ( &mImageInfo != info )
			{
				mImageInfo = *info;
			}
			mImage = std::move(img);
			_mRevision = AllocateImageRevision();
		}
		return;
	}

	void Image::setPixel(unsigned __int32 x, unsigned __int32 y, RGBAInfo& pixel)
	{
		if ( 0 < mImageInfo.getWidth()
			&& 0 < mImageInfo.getHeight()
			&& x < static_cast<unsigned __int32>(mImageInfo.getWidth())
			&& y < static_cast<unsigned __int32>(mImageInfo.getHeight()) )
		{
			const unsigned __int64 index = static_cast<unsigned __int64>(y) * static_cast<unsigned __int64>(mImageInfo.getWidth()) + static_cast<unsigned __int64>(x);
			if ( index < static_cast<unsigned __int64>(mImage.size()) )
			{
				mImage[static_cast<size_t>(index)] = pixel;
				_mRevision = AllocateImageRevision();
			}
		}
		return;
	}
}

/*
void Image::setImageMemory(RGBAInfo* img)
	{
		if ( nullptr != img )
		{
			if ( mBuffer ) delete[] mBuffer;
			mBuffer = img;
			img = nullptr;
		}
		return;
	}

		void Image::setImageInfo(ImageInfo* info)
	{
		mImageInfo = info;
		return;
	}

*/

//Image::Image()
//{
//	mBitMapFileHeader = { 0 };
//	mBitMapInfoHeader = { 0 };
//	memset(&mPalette, 0, sizeof(mPalette));
//	mBuffer = nullptr;
//	mBitCnt = 0;
//}
//
//Image::Image(const char* fileName)
//{
//	Image::loadImage(fileName);
//}
//
//Image::~Image()
//{
//}
//
//__int32 Image::loadImage(const char* fileName)
//{
//	// TODO: 在此处添加实现代码.
//
//	__int32 fileHandle,	// the file handle
//		index;			// looping index
//
//	UCHAR* tempBuffer = nullptr;	// used to convert 24bit image to 16bit
//	OFSTRUCT fileData;
//	memset(&fileData, 0, sizeof(fileData));
//
//	if (-1 == (fileHandle = OpenFile(fileName, &fileData, OF_READ)))
//	{
//		return 0;
//	}
//
//	// load the bitmap file header
//	_lread(fileHandle, &mBitMapFileHeader, sizeof(BITMAPFILEHEADER));
//
//	// test if is a Bitmap
//	if (mBitMapFileHeader.bfType != 0x4D42)
//	{
//		_lclose(fileHandle);
//		return 0;
//	}// end if
//
//	// now load the bitmap file header
//	_lread(fileHandle, &mBitMapInfoHeader, sizeof(BITMAPINFOHEADER));
//
//	// what we need done for 8-bit bitmap
//	if (mBitMapInfoHeader.biBitCount == 8)
//	{
//		_lread(fileHandle, &mPalette,
//			256 * sizeof(PALETTEENTRY));
//
//		for (index = 0; index < 256; index++)
//		{
//			// reverse the red and greed fields, maybe.
//			Swap(mPalette[index].peBlue, mPalette->peRed);
//
//			// aleays set the flags word to this
//			mPalette->peFlags = PC_NOCOLLAPSE;
//		}
//	}// end if
//
//	// in case of 16 bits
//	_llseek(fileHandle, -(__int32)(mBitMapFileHeader.bfSize), SEEK_END);
//
//	// now read in the Image
//	if (mBitMapInfoHeader.biBitCount == 8 ||
//		mBitMapInfoHeader.biBitCount == 16 ||
//		mBitMapInfoHeader.biBitCount == 24)
//	{
//		// if have another bitmap before, del it.
//		if (mBuffer != nullptr)
//		{
//			free(mBuffer);
//		}
//
//		if (!(mBuffer = (UCHAR*)malloc(mBitMapInfoHeader.biSizeImage)))
//		{
//			_lclose(fileHandle);
//			return 0;
//		}
//
//		// now read.
//		_lread(fileHandle, mBuffer,
//			mBitMapInfoHeader.biSizeImage);
//	}// end if
//	else
//	{
//		return 0;
//	}
//
//	_lclose(fileHandle);
//
//	Flip();
//
//	return 1;
//}
//
//__int32 Image::unloadImage()
//{
//	if (mBuffer != nullptr)
//	{
//		free(mBuffer);
//		mBuffer = nullptr;
//	}
//	return 1;
//}
//
//bool Image::Flip()
//{
//	// TODO: 在此处添加实现代码.
//	UCHAR* buffer = (UCHAR*)malloc(sizeof(mBuffer));
//
//	if (mBitMapInfoHeader.biHeight < 0) return true; // the BM do not need flip.
//	if (mBitMapInfoHeader.biBitCount < 8) return false;	// not deal with 1&4bit bitmap.
//
//	mBitCnt = mBitMapInfoHeader.biBitCount / 8;
//	// Flip the bitmap
//	for (__int32 y = 0; y < mBitMapInfoHeader.biHeight; y++)
//	{
//		memcpy(buffer + y * mBitMapInfoHeader.biHeight,
//			mBuffer + (mBitMapInfoHeader.biHeight - y) * mBitMapInfoHeader.biHeight,
//			mBitMapInfoHeader.biWidth);
//	}
//
//	free(mBuffer);
//	mBuffer = buffer;
//	buffer = nullptr;
//	return true;
//}
//
//RECT Image::getRect()
//{
//	RECT r = { 0 };
//	r.top = 0;
//	r.left = 0;
//	r.right = mBitMapInfoHeader.biWidth;
//	r.bottom = mBitMapInfoHeader.biHeight;
//	return r;
//}
//
//RECT Image::GetDestRect(long x, long y)
//{
//	RECT r = { 0 };
//	r.top = y;
//	r.left = x;
//	r.right = x + mBitMapInfoHeader.biWidth;
//	r.bottom = y + mBitMapInfoHeader.biHeight;
//	return r;
//}

/*
LPDIRECTDRAWSURFACE7 Image::GetDDSurface()
{
	return mlpDDS7;
}

RECT Image::GetRect()
{
	RECT r = { 0 };
	r.top = 0;
	r.right = 0;
	r.left = mBitMapInfoHeader.biWidth;
	r.bottom = mBitMapInfoHeader.biHeight;
	return r;
}

LPDIRECTDRAWSURFACE7 Image::CreatDDSurface(LPDIRECTDRAW7& lpDD7, __int32 Height, __int32 Width, __int32 mem_flags)
{
	DDSURFACEDESC2 ddsd;
	LPDIRECTDRAWSURFACE7 lpdds7;

	memset(&ddsd, 0, sizeof(ddsd));
	ddsd.dwSize = sizeof(ddsd);

	ddsd.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;

	ddsd.dwHeight = Height;
	ddsd.dwWidth = Width;
	ddsd.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | mem_flags;

	DWORD debugCode = 0;

	if (FAILED(debugCode = lpDD7->CreateSurface(&ddsd, &lpdds7, NULL)))
	{
		__POSTERR(L"Gif Surface Creat Failed");

		return false;
	}

	return lpdds7;
}

__int32 Image::loadBufferTODDSurface(LPDIRECTDRAW7& lpdd7)
{
	mlpDDS7 = CreatDDSurface(lpdd7, mBitMapInfoHeader.biHeight, mBitMapInfoHeader.biWidth);

		if (nullptr == mlpDDS7)
	{
		__POSTERR(L"Creat Surface ERR");
		PostQuitMessage(0);
		return 0;
	}

	DDSURFACEDESC2 ddsd;
	memset(&ddsd, 0, sizeof(ddsd));
	ddsd.dwSize = sizeof(ddsd);

	if (FAILED(mlpDDS7->Lock(NULL, &ddsd,
		DDLOCK_SURFACEMEMORYPTR | DDLOCK_WAIT,
		NULL)))
	{
		__POSTERR(L"Image Lock Failed");
		PostQuitMessage(0);
		return 0;
	}

	UINT* videoBuffer = (UINT*)& ddsd.lpSurface;
	__int32 lPitch32 = (__int32)(ddsd.lPitch >> 2);
	__int32 index = 0;
	UCHAR blue, green, red;

	for (__int32 y = 0; y < mBitMapInfoHeader.biHeight; y++)
	{
		for (__int32 x = 0; x < mBitMapInfoHeader.biWidth; x++)
		{
			blue = mBuffer[index * 3 + 0];
			green = mBuffer[index * 3 + 1];
			red = mBuffer[index * 3 + 2];
			videoBuffer[x + y * lPitch32] = __RGB32BIT(0, red, green, blue);
			index++;
		}
	}

	if (FAILED(mlpDDS7->Unlock(NULL)))
	{
		__POSTERR(L"unlock failed");
		PostQuitMessage(0);
		return 0;
	}

	mSurfaceLoaded = true;

	return 1;
}

__int32 Image::loadImageToDDSurface(LPDIRECTDRAW7& lpdd7, const char* fileName)
{
	if (!loadImage(fileName))
	{
		__POSTERR(L"loadFailed");
		return 0;
	}

	if (!loadBufferTODDSurface(lpdd7))
	{
		return 0;
	}

	return 1;
}
*/
