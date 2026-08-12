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

namespace Isatronia::Windows::RenderingBackend
{
	/// Parse a single backend name (case-insensitive).
	Isatronia::Rendering::BackendType parseBackendType(const std::wstring& value);

	/// Find --backend=... or /backend=... on the command line.
	Isatronia::Rendering::BackendType parseCommandLine(const wchar_t* cmdLine);

	/// Resolve the effective backend; Auto currently falls back to DDraw.
	Isatronia::Rendering::BackendType resolveBackend(Isatronia::Rendering::BackendType requested);

	/// Human-readable backend name.
	const wchar_t* backendName(Isatronia::Rendering::BackendType type);
}
