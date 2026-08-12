//--------------------------------------------------------------------------------------
// File: RenderingBackend.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "RenderingBackend.h"

#include <cwctype>
#include <string_view>

namespace Isatronia::Windows::RenderingBackend
{
	namespace
	{
		std::wstring Lowercase(std::wstring value)
		{
			for (auto& ch : value)
			{
				ch = static_cast<wchar_t>(std::towlower(ch));
			}
			return value;
		}
	}

	Isatronia::Rendering::BackendType parseBackendType(const std::wstring& value)
	{
		const std::wstring name = Lowercase(value);
		if (name == L"ddraw") return Isatronia::Rendering::BackendType::DDraw;
		if (name == L"d2d") return Isatronia::Rendering::BackendType::D2D;
		if (name == L"d3d12") return Isatronia::Rendering::BackendType::D3D12;
		if (name == L"opengl" || name == L"gl") return Isatronia::Rendering::BackendType::OpenGL;
		return Isatronia::Rendering::BackendType::Auto;
	}

	Isatronia::Rendering::BackendType parseCommandLine(const wchar_t* cmdLine)
	{
		if (cmdLine == nullptr)
		{
			return Isatronia::Rendering::BackendType::Auto;
		}

		const std::wstring_view line(cmdLine);
		constexpr std::wstring_view LongPrefix = L"--backend=";
		constexpr std::wstring_view ShortPrefix = L"/backend=";

		size_t start = std::wstring_view::npos;
		if (const auto pos = line.find(LongPrefix); pos != std::wstring_view::npos)
		{
			start = pos + LongPrefix.size();
		}
		else if (const auto pos = line.find(ShortPrefix); pos != std::wstring_view::npos)
		{
			start = pos + ShortPrefix.size();
		}

		if (start == std::wstring_view::npos)
		{
			return Isatronia::Rendering::BackendType::Auto;
		}

		const size_t end = line.find(L' ', start);
		const size_t length = (end == std::wstring_view::npos) ? line.size() - start : end - start;
		return parseBackendType(std::wstring(line.substr(start, length)));
	}

	Isatronia::Rendering::BackendType resolveBackend(Isatronia::Rendering::BackendType requested)
	{
		switch (requested)
		{
		case Isatronia::Rendering::BackendType::D2D:
			return Isatronia::Rendering::BackendType::D2D;
		case Isatronia::Rendering::BackendType::D3D12:
		case Isatronia::Rendering::BackendType::OpenGL:
		case Isatronia::Rendering::BackendType::Auto:
		default:
			return Isatronia::Rendering::BackendType::DDraw;
		}
	}

	const wchar_t* backendName(Isatronia::Rendering::BackendType type)
	{
		switch (type)
		{
		case Isatronia::Rendering::BackendType::DDraw: return L"DDraw";
		case Isatronia::Rendering::BackendType::D2D: return L"D2D";
		case Isatronia::Rendering::BackendType::D3D12: return L"D3D12";
		case Isatronia::Rendering::BackendType::OpenGL: return L"OpenGL";
		case Isatronia::Rendering::BackendType::Auto: return L"Auto";
		default: return L"Unknown";
		}
	}
}
