//--------------------------------------------------------------------------------------
// File: Image.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <Windows.h>
#include <iostream>
#include <conio.h>
#include <vector>

#include "./Resource.h"
#include "./RGBInfo.h"
#include "./ImageInfo.h"
#include "IFMemory.h"
#include "Utils.h"

namespace Isatronia::Resource
{
	class Image : public Resource
	{
	public:
		// This constructor will give u an empty Image.
		Image(Image&&) noexcept;
		Image();
		virtual ~Image();
		// functions for public access
	public:
		virtual void [[deprecated("Image should load through ImageLoader")]] loadImage(const char* fileName);
		// load image from file.
		virtual void unloadImage();
		virtual RGBAInfo& getPixelRGBA(__int32 x, __int32 y);

		// public getters
	public:
		const ImageInfo& getImageInfo() const;
		ImageInfo& info();

		const std::vector<RGBAInfo>& getImage() const;
		// Monotonic revision from a process-wide atomic counter; direct mutation via
		// non-const accessors (info(), operator[], getPixelRGBA()) bypasses revision tracking.
		unsigned __int64 getRevision() const;
		bool isLoaded();
		const RECT getImageRect();
		const RECT getTargetRect(__int32 x, __int32 y);

		void [[deprecated("Set Image will broke down img pass in, use std::move.")]] setImage(ImageInfo* info, std::vector<RGBAInfo>& img);
		void setImage(ImageInfo* info, std::vector<RGBAInfo>&& img);
		void setPixel(unsigned __int32 x, unsigned __int32 y, RGBAInfo& pixel);
		void setLoadState(bool isLoaded);

		virtual void initialize()override;
		virtual void finalize()override;

		RGBAInfo& operator[](size_t index);
	protected:

		ImageInfo mImageInfo;			// Image Info
		std::vector<RGBAInfo> mImage;	// The memory where Image stored.
		bool mIsLoaded;

		friend class ImageLoader;

	private:
		unsigned __int64 _mRevision;
	};

	using ImageManager = Isatronia::Framework::IFResourceManager<Image>;

	class ImageLoader : public Isatronia::Framework::ResourceLoader<Image>
	{
	public:
		virtual std::pair<size_t, Image&> load(std::filesystem::path path) noexcept(false) = 0;
	};

	//--------------------------------------------------------------------------------------
	// Static Defination
	//--------------------------------------------------------------------------------------
}
