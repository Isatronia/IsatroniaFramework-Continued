//--------------------------------------------------------------------------------------
// File: RenderingContext.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "RenderingContext.h"
#include "Effects/Crossfade/CrossfadePixel.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace Isatronia::Rendering
{
	namespace
	{
		bool ValidImage(const Resource::Image* _IMAGE)
		{
			if (nullptr == _IMAGE || !_IMAGE->isLoaded())
			{
				return false;
			}
			const Resource::ImageInfo& info = _IMAGE->getImageInfo();
			const __int32 width = info.getWidth();
			const __int32 height = info.getHeight();
			return 0 < width && 0 < height
				&& _IMAGE->getImage().size() >= static_cast<unsigned __int64>(width) * height;
		}

		bool ValidPair(const Crossfade& _EFFECT)
		{
			if (!ValidImage(_EFFECT.first.get()) || !ValidImage(_EFFECT.second.get()))
			{
				return false;
			}
			const Resource::ImageInfo& first = _EFFECT.first->getImageInfo();
			const Resource::ImageInfo& second = _EFFECT.second->getImageInfo();
			return first.getWidth() == second.getWidth() && first.getHeight() == second.getHeight();
		}

		bool InvalidCommand(const ImageCommand& _COMMAND)
		{
			if (const CrossfadeCommand* pair = std::get_if<CrossfadeCommand>(&_COMMAND))
			{
				return !ValidPair(pair->effect);
			}
			const RenderCommand2D& single = std::get<RenderCommand2D>(_COMMAND);
			const RECT& rect = single.destination;
			return !ValidImage(single.image.get())
				|| (ScaleMode::Fixed != single.scaleMode && (rect.right <= rect.left || rect.bottom <= rect.top));
		}
	}

	RenderingContext::RenderingContext(std::unique_ptr<IRenderBackend> _BACKEND, ClockSource _NOW)
		: _mBackend(std::move(_BACKEND)), _mNow(std::move(_NOW))
	{
		if (!_mBackend || !_mNow)
		{
			throw std::invalid_argument("RenderingContext requires a backend and a clock.");
		}
	}

	RenderingContext::~RenderingContext()
	{
		stop();
	}

	void RenderingContext::initialize(void* window, unsigned __int32 width, unsigned __int32 height)
	{
		std::lock_guard frameLock(_mFrameMutex);
		if (_mRunning)
		{
			throw std::logic_error("Stop the rendering context before reinitializing.");
		}
		try
		{
			_mBackend->initialize(window, width, height);
		}
		catch (...)
		{
			_mBackend->stop();
			throw;
		}
		std::lock_guard lock(_mMutex);
		_mWindow = window;
		_mWidth = width;
		_mHeight = height;
		_mRunning = true;
	}

	void RenderingContext::resize(unsigned __int32 width, unsigned __int32 height)
	{
		RenderBatch discard;
		std::lock_guard frameLock(_mFrameMutex);
		if (!_mRunning || 0 == width || 0 == height)
		{
			return;
		}
		// An ignored resize must not turn a blocked ring into a stopped context.
		if (width == _mWidth && height == _mHeight && !_mBackend->isAvailable())
		{
			return;
		}
		_mBackend->resize(width, height);
		if (!_mBackend->isAvailable())
		{
			stopLocked(discard);
			return;
		}
		_mWidth = width;
		_mHeight = height;
	}

	void RenderingContext::stop() noexcept
	{
		RenderBatch discard;
		std::lock_guard frameLock(_mFrameMutex);
		stopLocked(discard);
	}

	void RenderingContext::stopLocked(RenderBatch& _DISCARD) noexcept
	{
		{
			std::lock_guard lock(_mMutex);
			_mRunning = false;
			_mWindow = nullptr;
			std::swap(_DISCARD, _mPending);
			_mReadback.reset();
		}
		if (Phase::Deferred == _mPhase)
		{
			failAttempt();
		}
		_mPhase = Phase::Idle;
		_mBackendBegun = false;
		_mCapture = false;
		_mBackend->stop();
	}

	void RenderingContext::beginFrame()
	{
		std::lock_guard frameLock(_mFrameMutex);
		if (Phase::Idle != _mPhase)
		{
			throw std::logic_error("Finish the current frame before beginning another.");
		}
		_mFrameStart = _mNow();
		_mBackendBegun = _mRunning && _mBackend->isAvailable();
		if (_mBackendBegun)
		{
			_mBackend->beginFrame();
		}
		_mPhase = Phase::Begun;
	}

	void RenderingContext::submit(RenderCommand2D&& _CMD)
	{
		std::lock_guard lock(_mMutex);
		if (_mRunning)
		{
			_mPending.commands.emplace_back(std::move(_CMD));
		}
	}

	bool RenderingContext::submit(Crossfade _EFFECT, RECT _DESTINATION)
	{
		CrossfadeCommand command{ std::move(_EFFECT), _DESTINATION };
		std::lock_guard lock(_mMutex);
		if (!_mRunning || std::isnan(command.effect.progress) || !ValidPair(command.effect))
		{
			return false;
		}
		command.effect.progress = CrossfadeWeight(command.effect.progress);
		_mPending.commands.emplace_back(std::move(command));
		return true;
	}

	void RenderingContext::drawDebugText(__int32 _X, __int32 _Y, const std::wstring& _TEXT)
	{
		std::lock_guard lock(_mMutex);
		if (_mRunning)
		{
			_mPending.debugTexts.push_back({ _X, _Y, _TEXT });
		}
	}

	void RenderingContext::present()
	{
		// Destroy every input after unlocking, including rejected commands and exceptional exits.
		RenderBatch batch;
		std::vector<ImageCommand> rejected;
		std::lock_guard frameLock(_mFrameMutex);
		if (Phase::Presented == _mPhase || Phase::Deferred == _mPhase)
		{
			throw std::logic_error("A frame can only be presented once.");
		}
		if (Phase::Idle == _mPhase)
		{
			_mFrameStart = _mNow();
		}

		// Detach the producer batch under one lock. Validation and device work run after the cutoff.
		{
			std::lock_guard lock(_mMutex);
			std::swap(batch, _mPending);
			_mCapture = batch.captureReadback;
			if (_mCapture)
			{
				_mReadback.reset();
			}
		}
		++_mFrameIndex;
		_mPhase = Phase::Presented;
		if (!_mBackendBegun)
		{
			failAttempt();
		}
		else
		{
			const bool available = _mBackend->isAvailable();
			std::optional<BackendFrameResult> result;
			try
			{
				if (available)
				{
					size_t kept = 0;
					for (ImageCommand& _COMMAND : batch.commands)
					{
						if (InvalidCommand(_COMMAND))
						{
							rejected.emplace_back(std::move(_COMMAND));
							continue;
						}
						if (&batch.commands[kept] != &_COMMAND)
							batch.commands[kept] = std::move(_COMMAND);
						++kept;
					}
					batch.commands.resize(kept);
				}
				// Preserve a beginFrame lock error without forwarding commands or a capture.
				const RenderBatch empty;
				result = _mBackend->present(available ? batch : empty);
			}
			catch (...)
			{
				failAttempt();
				throw;
			}
			if (!available && (!result || 0 == result->errorCode))
			{
				failAttempt();
			}
			else if (result)
			{
				finalize(std::move(*result));
			}
			else
			{
				_mPhase = Phase::Deferred;
			}
		}
	}

	void RenderingContext::endFrame()
	{
		std::lock_guard frameLock(_mFrameMutex);
		if (_mBackendBegun)
		{
			std::optional<BackendFrameResult> result;
			try
			{
				result = _mBackend->endFrame();
			}
			catch (...)
			{
				if (Phase::Deferred == _mPhase)
				{
					failAttempt();
				}
				_mBackendBegun = false;
				_mPhase = Phase::Idle;
				_mCapture = false;
				throw;
			}
			if (Phase::Deferred == _mPhase)
			{
				if (result)
				{
					finalize(std::move(*result));
				}
				else
				{
					failAttempt();
				}
			}
		}
		_mBackendBegun = false;
		_mPhase = Phase::Idle;
		_mCapture = false;
	}

	void RenderingContext::failAttempt()
	{
		const Framework::TimePoint failure = _mNow();
		finalize({ failure, failure, static_cast<__int32>(E_FAIL), std::nullopt });
	}

	void RenderingContext::finalize(BackendFrameResult&& _RESULT)
	{
		const bool succeeded = 0 == _RESULT.errorCode;
		std::lock_guard lock(_mMutex);
		_mLastFrame = {
			_mFrameIndex, _mFrameStart, _RESULT.presentCallStartTime, _RESULT.presentCallEndTime,
			succeeded ? FramePresentStatus::Succeeded : FramePresentStatus::Failed, _RESULT.errorCode
		};
		if (succeeded && _mCapture && _RESULT.readback)
		{
			_RESULT.readback->frameIndex = _mFrameIndex;
			_mReadback = std::move(_RESULT.readback);
		}
	}

	ReadbackRequestResult RenderingContext::requestNextFrameReadback() noexcept
	{
		std::lock_guard lock(_mMutex);
		return _mRunning ? RequestReadback(*_mBackend, _mPending) : ReadbackRequestResult::Unavailable;
	}

	bool RenderingContext::takeLastReadback(ReadbackImage& _OUT)
	{
		std::lock_guard lock(_mMutex);
		if (!_mReadback)
		{
			return false;
		}
		_OUT = std::move(*_mReadback);
		_mReadback.reset();
		return true;
	}

	FrameTimingRecord RenderingContext::lastFrameTiming() const
	{
		std::lock_guard lock(_mMutex);
		return _mLastFrame;
	}

	void* RenderingContext::nativeWindowHandle() const
	{
		std::lock_guard lock(_mMutex);
		return _mWindow;
	}

	BackendType RenderingContext::backendType() const
	{
		return _mBackend->backendType();
	}

	bool RenderingContext::supports(BackendCapability _CAP) const
	{
		return _mBackend->supports(_CAP);
	}
}
