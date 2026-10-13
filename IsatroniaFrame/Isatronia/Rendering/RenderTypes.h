
//--------------------------------------------------------------------------------------
// File: RenderTypes.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Platform-neutral rendering types.  No platform-specific headers.
// All rendering backends (DDraw, D2D, D3D12) consume these same types.
//--------------------------------------------------------------------------------------
#pragma once

#include "../Framework/IFMemory.h"
#include "../Resource/Image.h"
#include <string>

namespace Isatronia::Rendering {

	/// Render backends available for runtime selection.
	enum class BackendType
	{
		DDraw,
		D2D,
		D3D12,
		OpenGL,
		Auto
	};

	/// Scale / tiling mode for rendering a 2D image.
	enum class ScaleMode
	{
		Fixed,		// Native pixel size, positioned at (dest.x, dest.y)
		Repeat,		// Tile the image across the destination rect
		Stretch		// Stretch to fill the entire destination rect
	};

	/// A single 2D render command: what to draw, where, and how.
	struct RenderCommand2D
	{
		Framework::ObserverPtr<Resource::Image> image;
		RECT destination;
		ScaleMode scaleMode = ScaleMode::Fixed;
	};

	/// A platform-neutral debug text overlay entry.
	struct DebugText2D
	{
		__int32 x = 0;
		__int32 y = 0;
		std::wstring text;
	};

} // namespace Isatronia::Rendering
