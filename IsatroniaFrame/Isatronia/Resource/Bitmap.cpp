//--------------------------------------------------------------------------------------
// File: Bitmap.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "BitMap.h"

#include "Macro.h"
#include "../Framework/Utils.h"
#include "../Exceptions/Exception.h"
#include "../Exceptions/ImageException.h"

namespace Isatronia::Resource
{
	using namespace Isatronia::Framework;

	std::pair<size_t, Image&> BitmapLoader::load(std::filesystem::path path)
	{
		using ImageManager = Isatronia::Framework::IFResourceManager<Image>;


		int fileHandle;	// the file handle
		int index;		// looping index
		BITMAPFILEHEADER BitmapFileHeader;
		BITMAPINFOHEADER BitmapInfoHeader;
		std::vector<PALETTEENTRY> palette;

		std::unique_ptr<UCHAR[]> imageBuffer(nullptr);
		OFSTRUCT fileData;
		memset(&fileData, 0, sizeof(fileData));


		//if (-1 == (fileHandle = OpenFile(fileName, &fileData, OF_READ)))
		if ( HFILE_ERROR == ( fileHandle = OpenFile(path.string().c_str(), &fileData, OF_READ) ) )
		{
			throw std::runtime_error("Image File not exiests, please check path: " + path.string());
		}

		// load the bitmap file header
		_lread(fileHandle, &BitmapFileHeader, sizeof(BITMAPFILEHEADER));

		// test if is a Bitmap
		if ( BitmapFileHeader.bfType != 0x4D42 )
		{
			_lclose(fileHandle);
			throw std::runtime_error("The file is not a Bitmap, please switch another loader.");
		}// end if

		// now load the bitmap file header
		_lread(fileHandle, &BitmapInfoHeader, sizeof(BITMAPINFOHEADER));

		// 从管理器申请资源
		size_t imageId = ImageManager::alloc();
		Image& image = *ImageManager::get(imageId);
		image.unloadImage();

		// fill ImageInfo
		image.info().setBitCnt(BitmapInfoHeader.biSize);
		image.info().setColorDepth(BitmapInfoHeader.biBitCount);
		image.setId(imageId);
		image.info().setSize({ BitmapInfoHeader.biWidth, std::abs(BitmapInfoHeader.biHeight) });
		if ( image.info().getColorDepth() < 32 )
		{
			image.info().setRGBA(false);
		}
		else
		{
			image.info().setRGBA(true);
		}

		// what we need done for 8-bit bitmap
		if ( BitmapInfoHeader.biBitCount == 8 )
		{
			_lread(fileHandle, palette.data(), 256 * sizeof(PALETTEENTRY));

			for ( index = 0; index < 256; index++ )
			{
				// reverse the red and greed fields, maybe.
				Swap(palette[index].peBlue, palette[index].peRed);

				// always set the flags word to this
				palette[index].peFlags = PC_NOCOLLAPSE;
			}
		}// end if

		// in case of 16 bits
		_llseek(fileHandle, -(int) ( BitmapInfoHeader.biSizeImage ), SEEK_END);

		// now read in the Image
		if ( BitmapInfoHeader.biBitCount == 8 ||
			BitmapInfoHeader.biBitCount == 16 ||
			BitmapInfoHeader.biBitCount == 24 ||
			BitmapInfoHeader.biBitCount == 32 )
		{
			try
			{
				imageBuffer.reset(new UCHAR[BitmapInfoHeader.biSizeImage]);
				image.setImage(&image.info(), std::vector<RGBAInfo>(image.info().getPixelCount()));
			}
			catch ( const std::bad_alloc& e )
			{
				//  if alloc memory failed.

				image.unloadImage();
				ImageManager::release(imageId);
				_lclose(fileHandle);
				throw e;
			}

			// now read.
			_lread(fileHandle, static_cast<LPVOID>( imageBuffer.get() ), BitmapInfoHeader.biSizeImage);
			try
			{
				for ( int y = 0; y < abs(BitmapInfoHeader.biHeight); ++y )
				{
					int src_y = BitmapInfoHeader.biHeight - y - 1;
					for ( int x = 0; x < BitmapInfoHeader.biWidth; ++x )
					{
						image[y * BitmapInfoHeader.biWidth + x] =
							getRGBAInfoInImageBuffer(imageBuffer.get(), BitmapInfoHeader, x, src_y);
					}
				}

			}
			catch ( std::out_of_range& e )
			{
				image.unloadImage();
				ImageManager::release(imageId);
				throw e;
			}
		}// end if
		else
		{
			image.unloadImage();
			ImageManager::release(imageId);
			throw std::logic_error("Bitmap depth invalid.");
		}
		_lclose(fileHandle);
		image.setLoadState(true);

		return { imageId, image };
	}

}
//Bitmap::Bitmap() : Image()
//{
//	mBitMapFileHeader = { 0 };
//	mBitMapInfoHeader = { 0 };
//	mPalette = std::vector<PALETTEENTRY>(255);
//}

//Bitmap::Bitmap(const char* fileName) :Image()
//{
//	mBitMapFileHeader = { 0 };
//	mBitMapInfoHeader = { 0 };
//	mPalette = std::vector<PALETTEENTRY>(255);
//	Bitmap::loadImage(fileName);
//}

//Bitmap::Bitmap(Bitmap&& bmp) noexcept
//{
//	mBitMapFileHeader = bmp.mBitMapFileHeader;
//	mBitMapInfoHeader = bmp.mBitMapInfoHeader;
//	mPalette = bmp.mPalette;
//	mImageInfo = bmp.mImageInfo;
//	mImage = bmp.mImage;
//	if ( bmp.mImage.size() > 0 )
//	{
//		std::vector<RGBAInfo>().swap(bmp.mImage);
//	}
//	mIsLoaded = bmp.mIsLoaded;
//	return;
//}

//Bitmap::~Bitmap()
//{
//	unloadImage();
//}

//void Bitmap::loadImage(const char* fileName)
//{
//	int fileHandle;	// the file handle
//	int index;		// looping index

//	std::unique_ptr<UCHAR[]> imageBuffer(nullptr);
//	OFSTRUCT fileData;
//	memset(&fileData, 0, sizeof(fileData));

//	unloadImage();

//	//if (-1 == (fileHandle = OpenFile(fileName, &fileData, OF_READ)))
//	if ( HFILE_ERROR == ( fileHandle = OpenFile(fileName, &fileData, OF_READ) ) )
//	{
//		return;
//	}

//	// load the bitmap file header
//	_lread(fileHandle, &mBitMapFileHeader, sizeof(BITMAPFILEHEADER));

//	// test if is a Bitmap
//	if ( mBitMapFileHeader.bfType != 0x4D42 )
//	{
//		_lclose(fileHandle);
//		return;
//	}// end if

//	// now load the bitmap file header
//	_lread(fileHandle, &mBitMapInfoHeader, sizeof(BITMAPINFOHEADER));

//	// fill ImageInfo
//	info().setBitCnt(mBitMapInfoHeader.biSize);
//	info().setColorDepth(mBitMapInfoHeader.biBitCount);
//	info().setSize({ mBitMapInfoHeader.biWidth, std::abs(mBitMapInfoHeader.biHeight) });
//	if ( info().getColorDepth() < 32 )
//	{
//		info().setRGBA(false);
//	}
//	else
//	{
//		info().setRGBA(true);
//	}

//	// what we need done for 8-bit bitmap
//	if ( mBitMapInfoHeader.biBitCount == 8 )
//	{
//		_lread(fileHandle, mPalette.data(), 256 * sizeof(PALETTEENTRY));

//		for ( index = 0; index < 256; index++ )
//		{
//			// reverse the red and greed fields, maybe.
//			Swap(mPalette[index].peBlue, mPalette[index].peRed);

//			// always set the flags word to this
//			mPalette[index].peFlags = PC_NOCOLLAPSE;
//		}
//	}// end if

//	// in case of 16 bits
//	_llseek(fileHandle, -(int) ( mBitMapInfoHeader.biSizeImage ), SEEK_END);

//	// now read in the Image
//	if ( mBitMapInfoHeader.biBitCount == 8 ||
//		mBitMapInfoHeader.biBitCount == 16 ||
//		mBitMapInfoHeader.biBitCount == 24 ||
//		mBitMapInfoHeader.biBitCount == 32 )
//	{
//		try
//		{
//			imageBuffer.reset(new UCHAR[mBitMapInfoHeader.biSizeImage]);
//			this->setImage(&mImageInfo, std::vector<RGBAInfo>(info().getPixelCount()));
//		}
//		catch ( const std::bad_alloc& e )
//		{
//			//  if alloc memory failed.

//			unloadImage();
//			_lclose(fileHandle);
//			return;
//		}

//		// now read.
//		_lread(fileHandle, static_cast<LPVOID>( imageBuffer.get() ), mBitMapInfoHeader.biSizeImage);
//		for ( int y = 0; y < abs(mBitMapInfoHeader.biHeight); ++y )
//		{
//			int src_y = mBitMapInfoHeader.biHeight - y - 1;
//			for ( int x = 0; x < mBitMapInfoHeader.biWidth; ++x )
//			{
//				mImage[y * mBitMapInfoHeader.biWidth + x] =
//					getRGBAInfoInImageBuffer(imageBuffer.get(), mBitMapInfoHeader, x, src_y);
//			}
//		}
//	}// end if
//	else
//	{
//		return;
//	}
//	_lclose(fileHandle);
//	setLoadState(true);
//	return;
//}

//void Bitmap::unloadImage()
//{
//	mBitMapFileHeader = { 0 };
//	mBitMapInfoHeader = { 0 };
//	mPalette = std::vector<PALETTEENTRY>(255, { 0 });
//	mIsLoaded = false;
//	if ( mImage.size() > 0 )
//	{
//		std::vector<RGBAInfo>().swap(mImage);
//	}

//	return;
//}

//void Bitmap::Flip()
//{
//	if ( mBitMapInfoHeader.biHeight < 0 ) return; // the BM do not need flip.
//	if ( mBitMapInfoHeader.biBitCount < 8 )
//	{
//		throw( new BitmapFlipException("Flip Exception Occured.") );
//		return;	// not deal with 1&4bit bitmap.
//	}

//	std::vector<RGBAInfo> buffer(info().getPixelCount());
//	//mBitCnt = mBitMapInfoHeader.biBitCount / 8;
//	//setImageSize(mBitMapInfoHeader.biBitCount / 8);

//	// Flip the bitmap
//	int _ylim = mBitMapInfoHeader.biHeight >> 1;
//	int _width = info().getWidth();
//	for ( int y = 0; y < _ylim; ++y )
//	{
//		int _yOppo = info().getHeight() - y - 1;
//		/*memcpy(buffer + y * (int) mBitMapInfoHeader.biHeight,
//			getImage() + ( (int) mBitMapInfoHeader.biHeight - y ) * mBitMapInfoHeader.biHeight,
//			mBitMapInfoHeader.biWidth);*/
//		for ( int x = 0; x < mBitMapInfoHeader.biWidth; ++x )
//		{
//			std::swap(mImage[y * _width + x], mImage[_yOppo * _width + x]);
//			//buffer[getPixelIndex(x, y)] = mBuffer[getPixelIndex(x, abs(getInfo().getHeight() - y - 1))];
//		}
//	}
//	return;
//}

//RECT Bitmap::getImageRect()
//{
//	return { 0, 0, info().getWidth(), info().getHeight() };
//}
//RECT Bitmap::GetDestRect(__int32 x, __int32 y)
//{
//	return { x , y, x + info().getWidth(), y + info().getHeight() };
//}


//RGBInfo& Bitmap::getPixelRGBA(__int32 x, __int32 y)
//{
//	if ( x < info().getWidth() && y < info().getHeight() )
//	{
//		return mImage[getPixelIndex(x, y)];
//	}
//	RGBInfo col;
//	return col;
//}

//__int32 Bitmap::getPixelIndex(unsigned __int32 x, unsigned __int32 y)
//{
//	if ( !isLoaded() ||
//		static_cast<__int64>( x ) > static_cast<__int64>( info().getWidth() ) ||
//		static_cast<__int64>( y ) > static_cast<__int64>( info().getHeight() ) )
//	{
//		return NULL;
//	}
//	return info().getWidth() * y + x;
//}