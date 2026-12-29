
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
#include <string>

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

	/// Application-facing frame submission and query interface.
	class IRenderingContext
	{
	public:
		virtual ~IRenderingContext() = default;

		/// Submit a 2D render command (thread-safe).
		virtual void submit(RenderCommand2D&& cmd) = 0;

		/// Queue one native-size draw. Return false without queuing if stopped, the images
		/// are invalid or differ in size, or progress is NaN. Clamp other progress to [0, 1].
		[[nodiscard]] virtual bool submit(Crossfade _EFFECT, RECT _DESTINATION) = 0;

		/// Called before a frame's commands are submitted.
		virtual void beginFrame() {}

		/// Flush all pending commands to the screen.
		virtual void present() = 0;

		/// Called after the frame has been presented.
		virtual void endFrame() {}

		/// Queue a debug text overlay for the current frame.
		virtual void drawDebugText(__int32 x, __int32 y, const std::wstring& text) {}

		/// Return the native window handle for the current platform.
		virtual void* nativeWindowHandle() const = 0;

		/// Return the concrete backend type implemented by this rendering context.
		virtual BackendType backendType() const = 0;

		/// Query whether the backend supports a given capability.
		virtual bool supports(BackendCapability cap) const = 0;

		/// Coalesce requests until present takes the batch. Unavailability takes priority over support.
		[[nodiscard]] virtual ReadbackRequestResult requestNextFrameReadback() = 0;

		/// Transfer the last successful capture once. On failure leave the destination unchanged.
		[[nodiscard]] virtual bool takeLastReadback(ReadbackImage& _OUT) = 0;

		/// Return the host software timing record from the most recent frame presentation attempt.
		virtual FrameTimingRecord lastFrameTiming() const = 0;
	};

} // namespace Isatronia::Rendering
