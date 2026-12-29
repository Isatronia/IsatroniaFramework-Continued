//--------------------------------------------------------------------------------------
// File: IRenderBackend.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "IRenderingContext.h"

#include <optional>
#include <variant>
#include <vector>

namespace Isatronia::Rendering
{
	struct CrossfadeCommand
	{
		Crossfade effect;
		RECT destination;
	};

	using ImageCommand = std::variant<RenderCommand2D, CrossfadeCommand>;

	/// The context detaches one batch at present. Image observers borrow their targets.
	struct RenderBatch
	{
		std::vector<ImageCommand> commands;
		std::vector<DebugText2D> debugTexts;
		bool captureReadback = false;
	};

	/// Zero means success. A failure before the presentation call uses its failure time for both stamps.
	/// Only the context assigns a logical frame index and publishes pixels after successful presentation.
	struct BackendFrameResult
	{
		Framework::TimePoint presentCallStartTime{};
		Framework::TimePoint presentCallEndTime{};
		__int32 errorCode = 0;
		std::optional<ReadbackImage> readback;
	};

	/// Internal. RenderingContext exclusively owns the backend and serializes lifecycle and frame calls.
	class IRenderBackend
	{
	public:
		virtual ~IRenderBackend() = default;

		/// Borrow the host window until stop. On failure release partial resources and throw std::runtime_error.
		virtual void initialize(void* _WINDOW, unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT) = 0;
		virtual void resize(unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT) = 0;
		/// Release held locks, pending results and device resources. Safe to repeat after partial initialization.
		virtual void stop() noexcept = 0;

		[[nodiscard]] virtual BackendType backendType() const noexcept = 0;
		[[nodiscard]] virtual bool supports(BackendCapability _CAP) const noexcept = 0;
		/// Readback queries may race frame work. Inspect cached state without waiting on the GPU.
		[[nodiscard]] virtual bool isAvailable() const noexcept = 0;
		[[nodiscard]] virtual bool supportsReadback() const noexcept = 0;

		/// Retain any surface lock failure for present.
		virtual void beginFrame() = 0;
		/// Consume or discard all borrowed inputs before returning. Return nullopt only for deferred presentation.
		[[nodiscard]] virtual std::optional<BackendFrameResult> present(const RenderBatch& _BATCH) = 0;
		/// Always release held locks. Return exactly one result for a deferred attempt, otherwise nullopt.
		[[nodiscard]] virtual std::optional<BackendFrameResult> endFrame() = 0;
	};

	/// Called under the context's submission lock. Multiple callers share the same pending capture.
	[[nodiscard]] inline ReadbackRequestResult RequestReadback(const IRenderBackend& _BACKEND, RenderBatch& _BATCH) noexcept
	{
		if (!_BACKEND.isAvailable())
		{
			return ReadbackRequestResult::Unavailable;
		}
		if (!_BACKEND.supportsReadback())
		{
			return ReadbackRequestResult::Unsupported;
		}
		_BATCH.captureReadback = true;
		return ReadbackRequestResult::Accepted;
	}
}
