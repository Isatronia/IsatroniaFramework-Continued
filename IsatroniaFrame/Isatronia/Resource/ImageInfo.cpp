#include "ImageInfo.h"

namespace Isatronia::Resource
{
	ImageInfo::ImageInfo() noexcept
	{
		mSize = { 0 };
		mBitCnt = 0;
		mColorDepth = 0;
		mRGBA = false;
	}

	ImageInfo::ImageInfo(ImageInfo& _I) noexcept
	{
		mSize = _I.mSize;
		mBitCnt = _I.mBitCnt;
		mColorDepth = _I.mColorDepth;
		mRGBA = _I.mRGBA;
	}

	ImageInfo::ImageInfo(ImageInfo&& _I) noexcept
	{
		mSize = _I.mSize;
		mBitCnt = _I.mBitCnt;
		mColorDepth = _I.mColorDepth;
		mRGBA = _I.mRGBA;
	}
	ImageInfo& ImageInfo::operator=(ImageInfo& _I) noexcept
	{
		mSize = _I.mSize;
		mBitCnt = _I.mBitCnt;
		mColorDepth = _I.mColorDepth;
		mRGBA = _I.mRGBA;
		return *this;
	}

	ImageInfo& ImageInfo::operator=(ImageInfo&& _I) noexcept
	{
		mSize = _I.mSize;
		mBitCnt = _I.mBitCnt;
		mColorDepth = _I.mColorDepth;
		mRGBA = _I.mRGBA;
		return *this;
	}

	POINT ImageInfo::getSize() const noexcept
	{
		return mSize;
	}

	__int32 ImageInfo::getWidth() const noexcept
	{
		return mSize.x;
	}

	__int32 ImageInfo::getHeight() const noexcept
	{
		return mSize.y;
	}

	__int32 ImageInfo::getBitCount() const noexcept
	{
		return mBitCnt;
	}

	__int32 ImageInfo::getPixelCount() const noexcept
	{
		return ( mSize.x * mSize.y );
	}

	__int32 ImageInfo::getColorDepth() const noexcept
	{
		return mColorDepth;
	}

	bool ImageInfo::isRGBA() const noexcept
	{
		return mRGBA;
	}

	void ImageInfo::setSize(POINT& size)
	{
		this->mSize.x = size.x;
		this->mSize.y = size.y;
		return;
	}
	void ImageInfo::setSize(POINT&& size)
	{
		this->mSize.x = size.x;
		this->mSize.y = size.y;
		return;
	}

	void ImageInfo::setBitCnt(__int32 count)
	{
		this->mBitCnt = count;
		return;
	}

	void ImageInfo::setColorDepth(__int32 depth)
	{
		this->mColorDepth = depth;
		return;
	}

	void ImageInfo::setRGBA(bool isRGBA)
	{
		this->mRGBA = isRGBA;
		return;
	}

	// extra methods
}