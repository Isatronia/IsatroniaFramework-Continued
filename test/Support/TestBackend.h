//--------------------------------------------------------------------------------------
// File: TestBackend.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "Isatronia/Rendering/IRenderBackend.h"

#include <atomic>
#include <functional>
#include <new>
#include <utility>

namespace Isatronia::TestSupport
{
	/// Script device outcomes on the frame thread. No window, driver or external asset is used.
	class TestBackend final : public Rendering::IRenderBackend
	{
	public:
		void initialize(void*, unsigned __int32, unsigned __int32) override
		{
			stop();
			mAvailable.store(true);
		}

		void resize(unsigned __int32, unsigned __int32) override
		{
		}

		void stop() noexcept override
		{
			mAvailable.store(false);
			_mPending.reset();
			_mBeginError = 0;
		}

		[[nodiscard]] Rendering::BackendType backendType() const noexcept override
		{
			return mType;
		}

		[[nodiscard]] bool supports(Rendering::BackendCapability) const noexcept override
		{
			return false;
		}

		[[nodiscard]] bool isAvailable() const noexcept override
		{
			return mAvailable.load();
		}

		[[nodiscard]] bool supportsReadback() const noexcept override
		{
			return mReadbackSupported.load();
		}

		void beginFrame() override
		{
			_mBeginError = mBeginError;
		}

		[[nodiscard]] std::optional<Rendering::BackendFrameResult> present(const Rendering::RenderBatch& batch) override
		{
			if (!isAvailable() || 0 != _mBeginError)
			{
				const __int32 error = 0 != _mBeginError ? _mBeginError : static_cast<__int32>(E_FAIL);
				return Rendering::BackendFrameResult{ mFailureTime, mFailureTime, error, std::nullopt };
			}

			if (mOnBatch)
			{
				mOnBatch(batch);
			}

			Rendering::BackendFrameResult result{ mCallStart, mCallEnd, mPresentError, std::nullopt };
			if (batch.captureReadback && supportsReadback())
			{
				++mCaptureCount;
				if (mCaptureSucceeds)
				{
					result.readback = mImage;
				}
			}
			if (mDeferPresentation)
			{
				_mPending = std::move(result);
				return std::nullopt;
			}
			++mPresentationCount;
			return result;
		}

		[[nodiscard]] std::optional<Rendering::BackendFrameResult> endFrame() override
		{
			if (std::exchange(mThrowOnEnd, false))
			{
				_mPending.reset();
				throw std::bad_alloc();
			}
			if (_mPending)
			{
				++mPresentationCount;
			}
			return std::exchange(_mPending, std::nullopt);
		}

	public:
		// Observe borrowed inputs only during consumption, before any simulated presentation.
		std::function<void(const Rendering::RenderBatch&)> mOnBatch;
		Rendering::BackendType mType = Rendering::BackendType::D3D12;
		std::atomic<bool> mAvailable{ false };
		std::atomic<bool> mReadbackSupported{ true };
		bool mDeferPresentation = false;
		bool mThrowOnEnd = false;
		bool mCaptureSucceeds = true;
		__int32 mBeginError = 0;
		__int32 mPresentError = 0;
		Framework::TimePoint mFailureTime{};
		Framework::TimePoint mCallStart{};
		Framework::TimePoint mCallEnd{};
		Rendering::ReadbackImage mImage{ 1, 1, { 20, 40, 60, 255 }, 0 };
		unsigned __int32 mCaptureCount = 0;
		unsigned __int32 mPresentationCount = 0;

	private:
		__int32 _mBeginError = 0;
		std::optional<Rendering::BackendFrameResult> _mPending;
	};
}
