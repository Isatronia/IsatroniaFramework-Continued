#pragma once

#include <Windows.h>

namespace Isatronia::Resource
{
	class ImageInfo
	{
	public:
		ImageInfo() noexcept;
		ImageInfo(ImageInfo&) noexcept;
		ImageInfo(ImageInfo&&) noexcept;
		ImageInfo& operator=(ImageInfo&) noexcept;
		ImageInfo& operator=(ImageInfo&&) noexcept;

		POINT getSize() const noexcept;
		__int32 getWidth() const noexcept;
		__int32 getHeight() const noexcept;

		__int32 getBitCount() const noexcept;
		__int32 getPixelCount() const noexcept;
		__int32 getColorDepth() const noexcept;
		bool isRGBA() const noexcept;

		void setSize(POINT& size);
		void setSize(POINT&& size);
		void setBitCnt(__int32 count);
		void setColorDepth(__int32 depth);
		void setRGBA(bool isRGBA);


	protected:
		POINT mSize;			// size of the image
		__int32 mBitCnt;		// total size of image, save for later.
		__int32 mColorDepth;	// col dip
		bool mRGBA;				// is RGBA
	};
}