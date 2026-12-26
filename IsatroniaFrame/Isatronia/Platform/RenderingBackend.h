//--------------------------------------------------------------------------------------
// File: RenderingBackend.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Runtime backend selection helpers used by application entry points.
//--------------------------------------------------------------------------------------
#pragma once

#include "../Rendering/RenderTypes.h"
#include <string>
#include <vector>

namespace Isatronia::Windows::RenderingBackend
{
	/// Parse a single backend name (case-insensitive).
	Isatronia::Rendering::BackendType ParseBackendType(const std::wstring& value);

	/// Find --backend=... or /backend=... on the command line.
	Isatronia::Rendering::BackendType ParseCommandLine(const wchar_t* cmdLine);

	/// Return true for backends implemented in this build (D3D12, D2D, DDraw).
	bool IsBackendSupported(Isatronia::Rendering::BackendType _TYPE);

	/// Build the candidate fallback chain for the requested backend.
	std::vector<Isatronia::Rendering::BackendType> BuildFallbackChain(Isatronia::Rendering::BackendType _REQUESTED);

	/// Resolve the effective backend; returns BuildFallbackChain(requested).front().
	Isatronia::Rendering::BackendType ResolveBackend(Isatronia::Rendering::BackendType _REQUESTED);

	/// Human-readable backend name.
	const wchar_t* BackendName(Isatronia::Rendering::BackendType type);
}
