//--------------------------------------------------------------------------------------
// File: Utils.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include <Windows.h>
#include <unordered_map>
#include <string>
#include <utility>
#include <codecvt>
#include "../Resource/RGBInfo.h"

#define __RGB32BIT(a,r,g,b) ((b) + ((g) << 8) + ((r) << 16) + ((a) << 24))

namespace Isatronia::Framework
{
	// Swap func for all types
	template<typename T>
	void Swap(T& a, T& b) { T c; c = a; a = b; b = c; };

	// UvcRect类：
	// 存储了一些用于渲染和判定的矩形
	class IFRect
	{
	public:
		IFRect();
		IFRect(RECT& r);
		IFRect(RECT&& r) noexcept;
		IFRect(IFRect& r);
		IFRect(IFRect&& r) noexcept;
		~IFRect();

		RECT& rect();
		UINT& msg();
		POINT center();

		IFRect& operator=(IFRect);
		void	operator+() = delete;
		void	operator-() = delete;
		void	operator*() = delete;

	protected:
		RECT mRect;
		UINT mMessage;
	};

	Isatronia::Resource::RGBAInfo GetRGBAInfoInImageBuffer(
		const UCHAR* mBuffer,
		const BITMAPINFOHEADER& mBitMapInfoHeader,
		__int32 x,
		__int32 y);

	std::pair<std::string_view, std::string_view> SplitKeyValue(std::string_view s, const char delimiter = '=');

	std::vector<std::string> SplitString(std::string_view s, char delimiter = ',');

	std::string ToLower(const std::string& s);

	std::string_view Strip(std::string_view s, std::string_view delimiters = " ");

	inline std::string MakeString(const std::string_view _SV) { return std::string(_SV); };

#if defined(_WIN32)

	std::string WStringToString(const std::wstring& wstr, UINT codePage = CP_ACP);
#elif defined(__unix__) || defined(__linux__)

	std::string WStringToString(const std::wstring& wstr) { std::wstring_convert<std::codecvt_utf8<wchar_t>> converter; return converter.to_bytes(wstr); }

#endif
	class StaticConfig
	{
	public:
		static StaticConfig& getInstance()
		{
			static StaticConfig instance;
			return instance;
		}

		static StaticConfig& instance()
		{
			return StaticConfig::getInstance();
		}

	private:
		std::unordered_map<std::string, std::string> mConfig;
	};
}