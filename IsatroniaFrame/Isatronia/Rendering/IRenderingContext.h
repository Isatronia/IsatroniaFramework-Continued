
//--------------------------------------------------------------------------------------
// File: IRenderingContext.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Abstract rendering-backend interface.
// Game-layer code (Stage, GameObjectSprite, etc.) talks only to this interface,
// never to a concrete App subclass.
//--------------------------------------------------------------------------------------
#pragma once

#include "RenderTypes.h"

namespace Isatronia::Rendering {

	/// Capabilities a backend may optionally support.
	enum class BackendCapability
	{
		HardwareAcceleration,
		AlphaBlending,
		MSAA,
		ShaderSupport,
		D3D12Support,
		FrameBufferFetch,
	};

	/// Abstract rendering context.  Each concrete backend (DDApp, D2DApp, D3DApp)
	/// implements this interface.
	class IRenderingContext
	{
	public:
		virtual ~IRenderingContext() = default;

		/// Submit a 2D render command (thread-safe).
		virtual void submit(RenderCommand2D&& cmd) = 0;

		/// Flush all pending commands to the screen.
		virtual void present() = 0;

		/// Return the native window handle for the current platform.
		virtual void* nativeWindowHandle() const = 0;

		/// Query whether the backend supports a given capability.
		virtual bool supports(BackendCapability cap) const = 0;
	};

} // namespace Isatronia::Rendering
