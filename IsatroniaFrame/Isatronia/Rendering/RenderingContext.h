//--------------------------------------------------------------------------------------
// File: RenderingContext.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "IRenderBackend.h"

#include <functional>
#include <memory>
#include <mutex>

namespace Isatronia::Rendering
{
	class RenderingContext final : public IRenderingContext
	{
	public:
		/// Inject a monotonic, non-throwing host clock for deterministic tests.
		using ClockSource = std::function<Framework::TimePoint()>;

		explicit RenderingContext(std::unique_ptr<IRenderBackend> _BACKEND, ClockSource _NOW = Framework::Clock::now);
		~RenderingContext() override;

		void initialize(void* window, unsigned __int32 width, unsigned __int32 height);
		void resize(unsigned __int32 width, unsigned __int32 height);
		void stop() noexcept;

		void beginFrame() override;
		void submit(RenderCommand2D&& _CMD) override;
		[[nodiscard]] bool submit(Crossfade _EFFECT, RECT _DESTINATION) override;
		void drawDebugText(__int32 _X, __int32 _Y, const std::wstring& _TEXT) override;
		void present() override;
		void endFrame() override;

		[[nodiscard]] ReadbackRequestResult requestNextFrameReadback() noexcept override;
		[[nodiscard]] bool takeLastReadback(ReadbackImage& _OUT) override;
		[[nodiscard]] FrameTimingRecord lastFrameTiming() const override;
		[[nodiscard]] void* nativeWindowHandle() const override;
		[[nodiscard]] BackendType backendType() const override;
		[[nodiscard]] bool supports(BackendCapability _CAP) const override;

	private:
		enum class Phase { Idle, Begun, Presented, Deferred };

		void stopLocked(RenderBatch& _DISCARD) noexcept;
		void failAttempt();
		void finalize(BackendFrameResult&& _RESULT);

	private:
		std::unique_ptr<IRenderBackend> _mBackend;
		ClockSource _mNow;

		// Frame control holds this lock while calling the backend. Submissions never need it.
		std::mutex _mFrameMutex;
		Phase _mPhase = Phase::Idle;
		bool _mBackendBegun = false;
		unsigned __int32 _mWidth = 0;
		unsigned __int32 _mHeight = 0;
		Framework::TimePoint _mFrameStart{};
		unsigned __int64 _mFrameIndex = 0;
		bool _mCapture = false;

		// Lock order when both are needed: frame control, then submission and publication.
		mutable std::mutex _mMutex;
		bool _mRunning = false;
		void* _mWindow = nullptr;
		RenderBatch _mPending;
		FrameTimingRecord _mLastFrame;
		std::optional<ReadbackImage> _mReadback;
	};
}
