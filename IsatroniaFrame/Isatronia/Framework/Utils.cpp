//--------------------------------------------------------------------------------------
// File: Utils.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Utils.h"
#include <cstdint>
#include <algorithm>
#include <cctype>
#include <iterator>
#include <string>

namespace Isatronia::Framework
{
	// Swap func for all types

	// UvcRect类：
	IFRect::IFRect()
	{
		mRect = { 0 };
		mMessage = 0;
		return;
	}
	IFRect::IFRect(RECT& r) :IFRect()
	{
		mRect = r;
		mMessage = 0;
		return;
	}
	IFRect::IFRect(RECT&& r) noexcept
	{
		mRect = r;
		mMessage = 0;
		return;
	}

	IFRect::IFRect(IFRect& r)
	{
		mRect = r.mRect;
		mMessage = r.mMessage;
		return;
	}

	IFRect::IFRect(IFRect&& r) noexcept
	{
		mRect = r.mRect;
		mMessage = r.mMessage;
		return;
	}

	IFRect::~IFRect()
	{
		return;
	}
	RECT& IFRect::rect()
	{
		return mRect;
	}

	UINT& IFRect::msg()
	{
		return mMessage;
	}

	POINT IFRect::center()
	{
		return { ( mRect.left + mRect.right ) >> 1, ( mRect.top + mRect.bottom ) >> 1 };
	}

	IFRect& IFRect::operator=(IFRect _R)
	{
		mRect = _R.mRect;
		mMessage = _R.mMessage;
		return *this;
	}

	Isatronia::Resource::RGBAInfo GetRGBAInfoInImageBuffer(
		const UCHAR* mBuffer,
		const BITMAPINFOHEADER& mBitMapInfoHeader,
		__int32 x,
		__int32 y)
	{
		__int32 width = abs(mBitMapInfoHeader.biWidth); // 处理负的biWidth
		__int32 bytesPerPixel = mBitMapInfoHeader.biBitCount / 8;
		// 计算对齐后的每行字节数
		__int32 paddedWidth = ( width * bytesPerPixel + 3 ) & ~3;
		// 计算偏移量
		__int32 offset = y * paddedWidth + x * bytesPerPixel;

		Isatronia::Resource::RGBAInfo col;
		switch ( mBitMapInfoHeader.biBitCount )
		{
		case 16:
		{
			uint16_t pixel = *reinterpret_cast<const uint16_t*>( mBuffer + offset );
			col.r = ( pixel >> 11 ) & 0x1F; // 5位红色
			col.g = ( pixel >> 5 ) & 0x3F; // 6位绿色
			col.b = pixel & 0x1F;         // 5位蓝色
			break;
		}
		case 24: // BGR顺序
			col.b = mBuffer[offset];
			col.g = mBuffer[offset + 1];
			col.r = mBuffer[offset + 2];
			break;
		case 32: // BGRA顺序
			col.b = mBuffer[offset];
			col.g = mBuffer[offset + 1];
			col.r = mBuffer[offset + 2];
			col.a = mBuffer[offset + 3];
			break;
		default: break;
		}
		return col;
	}

	std::pair<std::string_view, std::string_view> SplitKeyValue(std::string_view s, const char delimiter)
	{
		const size_t pos = s.find(delimiter);
		if ( std::string_view::npos != pos )
		{
			return { s.substr(0, pos), s.substr(pos + 1) };
		}
		return { s, "" };
	}
	std::vector<std::string> SplitString(std::string_view s, char delimiter)
	{
		std::vector<std::string> tokens;
		size_t start = 0;
		size_t end = s.find(delimiter);

		while ( end != std::string_view::npos )
		{
			if ( end > start ) tokens.emplace_back(s.substr(start, end - start));
			start = end + 1;
			end = s.find(delimiter, start);
		}

		// 处理最后一个子串
		if ( start < s.size() ) tokens.emplace_back(s.substr(start));
		return tokens;
	}
	std::string ToLower(const std::string& s)
	{
		std::string result;
		result.reserve(s.size()); // 预分配内存优化

		std::transform(s.begin(), s.end(), std::back_inserter(result),
			[] (unsigned char c) { return std::tolower(c); } // 必须转为 unsigned char
		);
		return result;
	}
	std::string_view Strip(std::string_view s, std::string_view delimiters)
	{
		// Find the first character not in the delimiters set
		size_t start = s.find_first_not_of(delimiters);
		if ( std::string_view::npos == start )
			return {}; // String is all delimiters

		// Find the last character not in the delimiters set
		size_t end = s.find_last_not_of(delimiters);
		return s.substr(start, end - start + 1);
	}

#if defined(_WIN32)
	std::string WStringToString(const std::wstring& wstr, UINT codePage)
	{
		if ( wstr.empty() )
		{
			return std::string();
		}

		__int32 requiredSize = WideCharToMultiByte(codePage, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
		if ( 0 == requiredSize )
		{
			// Handle error
			return std::string();
		}

		std::string str(requiredSize - 1, '\0');
		WideCharToMultiByte(codePage, 0, wstr.c_str(), -1, &str[0], requiredSize, nullptr, nullptr);
		return str;
	}
#endif
}
