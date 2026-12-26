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
			for (auto& _CH : value)
			{
				_CH = static_cast<wchar_t>(std::towlower(_CH));
			}
			return value;
		}
	}

	Isatronia::Rendering::BackendType ParseBackendType(const std::wstring& value)
	{
		const std::wstring name = Lowercase(value);
		if (L"ddraw" == name) return Isatronia::Rendering::BackendType::DDraw;
		if (L"d2d" == name) return Isatronia::Rendering::BackendType::D2D;
		if (L"d3d12" == name) return Isatronia::Rendering::BackendType::D3D12;
		if (L"opengl" == name || L"gl" == name) return Isatronia::Rendering::BackendType::OpenGL;
		return Isatronia::Rendering::BackendType::Auto;
	}

	Isatronia::Rendering::BackendType ParseCommandLine(const wchar_t* cmdLine)
	{
		if (nullptr == cmdLine)
		{
			return Isatronia::Rendering::BackendType::Auto;
		}

		const std::wstring_view line(cmdLine);
		constexpr std::wstring_view LongPrefix = L"--backend=";
		constexpr std::wstring_view ShortPrefix = L"/backend=";

		size_t start = std::wstring_view::npos;
		if (const size_t pos = line.find(LongPrefix); pos != std::wstring_view::npos)
		{
			start = pos + LongPrefix.size();
		}
		else if (const size_t pos = line.find(ShortPrefix); pos != std::wstring_view::npos)
		{
			start = pos + ShortPrefix.size();
		}

		if (start == std::wstring_view::npos)
		{
			return Isatronia::Rendering::BackendType::Auto;
		}

		const size_t end = line.find(L' ', start);
		const size_t length = (end == std::wstring_view::npos) ? line.size() - start : end - start;
		return ParseBackendType(std::wstring(line.substr(start, length)));
	}

	bool IsBackendSupported(Isatronia::Rendering::BackendType _TYPE)
	{
		switch (_TYPE)
		{
		case Isatronia::Rendering::BackendType::D3D12:
		case Isatronia::Rendering::BackendType::DDraw:
			return true;
		case Isatronia::Rendering::BackendType::D2D:
		case Isatronia::Rendering::BackendType::OpenGL:
		case Isatronia::Rendering::BackendType::Auto:
		default:
			return false;
		}
	}

	std::vector<Isatronia::Rendering::BackendType> BuildFallbackChain(
		Isatronia::Rendering::BackendType _REQUESTED)
	{
		if (IsBackendSupported(_REQUESTED))
		{
			return { _REQUESTED };
		}

		// Legacy d2d, Auto, OpenGL, and unknown backends fall back to DDraw.
		// Future expansion: expand fallback chain to D3D12 -> OpenGL -> DDraw.
		return { Isatronia::Rendering::BackendType::DDraw };
	}

	Isatronia::Rendering::BackendType ResolveBackend(Isatronia::Rendering::BackendType _REQUESTED)
	{
		return BuildFallbackChain(_REQUESTED).front();
	}

	const wchar_t* BackendName(Isatronia::Rendering::BackendType type)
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
