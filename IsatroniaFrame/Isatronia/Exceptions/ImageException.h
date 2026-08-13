//--------------------------------------------------------------------------------------
// File: ImageException.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include <iostream>
#include "Exception.h"

namespace Isatronia::Exception
{
	using std::wstring;
	using std::string;

	class ImageException : public FileException
	{
	public:
		using FileException::FileException;
	
	};

	class BitmapFlipException : public ImageException
	{
	public:
		using ImageException::ImageException;
	};
}
