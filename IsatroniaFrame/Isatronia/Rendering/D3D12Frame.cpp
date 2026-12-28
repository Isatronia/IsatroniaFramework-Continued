//--------------------------------------------------------------------------------------
// File: D3D12Frame.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "D3D12Frame.h"

#include <cstdint>
#include <utility>

namespace Isatronia::Rendering
{
	D3D12FrameRing::D3D12FrameRing(Signal _SIGNAL)
		: _mFenceEvent(nullptr),
		  _mNextFenceValue(0),
		  _mActiveFrameIndex(std::nullopt),
		  _mCommandListOpen(false),
		  _mInitialized(false),
		  _mRequiresGpuIdle(false),
		  _mSignal(_SIGNAL)
	{
	}

	D3D12FrameRing::~D3D12FrameRing()
	{
		shutdown();
	}

	bool D3D12FrameRing::initialize(ID3D12Device* device, unsigned __int32 frameCount)
	{
		shutdown();

		if (nullptr == device || 0 == frameCount)
		{
			return false;
		}

		_mFrames.resize(frameCount);
		for (unsigned __int32 i = 0; i < frameCount; ++i)
		{
			if (FAILED(device->CreateCommandAllocator(
				D3D12_COMMAND_LIST_TYPE_DIRECT,
				IID_PPV_ARGS(&_mFrames[i].allocator))))
			{
				shutdown();
				return false;
			}
		}

		if (FAILED(device->CreateCommandList(
			0,
			D3D12_COMMAND_LIST_TYPE_DIRECT,
			_mFrames[0].allocator.Get(),
			nullptr,
			IID_PPV_ARGS(&_mCommandList))))
		{
			shutdown();
			return false;
		}

		if (FAILED(_mCommandList->Close()))
		{
			shutdown();
			return false;
		}
		_mCommandListOpen = false;

		if (FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&_mFence))))
		{
			shutdown();
			return false;
		}

		_mFenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
		if (nullptr == _mFenceEvent)
		{
			shutdown();
			return false;
		}

		_mNextFenceValue = 0;
		_mInitialized = true;
		return true;
	}

	bool D3D12FrameRing::beginFrame(unsigned __int32 frameIndex)
	{
		if (!_mInitialized || requiresGpuIdle() || _mFrames.size() <= static_cast<size_t>(frameIndex))
		{
			return false;
		}

		if (_mCommandListOpen && !closeCurrentRecording())
		{
			return false;
		}

		FrameContext& frame = _mFrames[frameIndex];
		if (!waitForFenceValue(frame.fenceValue))
		{
			return false;
		}

		frame.deferredReleases.clear();

		if (FAILED(frame.allocator->Reset()))
		{
			return false;
		}

		if (FAILED(_mCommandList->Reset(frame.allocator.Get(), nullptr)))
		{
			return false;
		}

		_mActiveFrameIndex = frameIndex;
		_mCommandListOpen = true;
		return true;
	}

	bool D3D12FrameRing::submitAndSignal(ID3D12CommandQueue* queue, unsigned __int32 frameIndex)
	{
		if (!_mInitialized
			|| nullptr == queue
			|| _mFrames.size() <= static_cast<size_t>(frameIndex)
			|| !_mCommandListOpen
			|| !_mActiveFrameIndex.has_value()
			|| frameIndex != *_mActiveFrameIndex)
		{
			return false;
		}

		if (!closeCurrentRecording())
		{
			return false;
		}

		ID3D12CommandList* const lists[] = { _mCommandList.Get() };
		queue->ExecuteCommandLists(1, lists);

		const unsigned __int64 fenceVal = ++_mNextFenceValue;
		const HRESULT hr = _mSignal ? _mSignal(queue, _mFence.Get(), fenceVal) : queue->Signal(_mFence.Get(), fenceVal);
		if (FAILED(hr))
		{
			// Do not record the unsignaled value on the frame; require an explicit GPU idle wait before reuse.
			_mRequiresGpuIdle = true;
			return false;
		}

		_mFrames[frameIndex].fenceValue = fenceVal;
		return true;
	}

	bool D3D12FrameRing::waitForGpuIdle(ID3D12CommandQueue* queue)
	{
		if (!_mInitialized || nullptr == queue)
		{
			return false;
		}

		const unsigned __int64 targetValue = ++_mNextFenceValue;
		if (FAILED(queue->Signal(_mFence.Get(), static_cast<UINT64>(targetValue))))
		{
			return false;
		}

		if (!waitForFenceValue(targetValue))
		{
			return false;
		}

		for (FrameContext& _FRAME : _mFrames)
		{
			_FRAME.deferredReleases.clear();
		}

		_mRequiresGpuIdle = false;
		return true;
	}

	void D3D12FrameRing::deferRelease(unsigned __int32 _FRAME_INDEX, Microsoft::WRL::ComPtr<IUnknown> _RESOURCE)
	{
		if (nullptr != _RESOURCE && static_cast<size_t>(_FRAME_INDEX) < _mFrames.size())
		{
			_mFrames[_FRAME_INDEX].deferredReleases.push_back(std::move(_RESOURCE));
		}
	}

	void D3D12FrameRing::discardCurrentRecording()
	{
		(void)closeCurrentRecording();
	}

	ID3D12GraphicsCommandList* D3D12FrameRing::commandList() const
	{
		return _mCommandList.Get();
	}

	unsigned __int32 D3D12FrameRing::frameCount() const
	{
		return static_cast<unsigned __int32>(_mFrames.size());
	}

	unsigned __int64 D3D12FrameRing::lastCompletedFence() const
	{
		if (nullptr == _mFence)
		{
			return 0;
		}

		return static_cast<unsigned __int64>(_mFence->GetCompletedValue());
	}

	bool D3D12FrameRing::isInitialized() const
	{
		return _mInitialized;
	}

	void D3D12FrameRing::shutdown(ID3D12CommandQueue* queue)
	{
		if (_mInitialized && nullptr != queue)
		{
			discardCurrentRecording();
			// Intentionally ignore waitForGpuIdle failure during teardown (e.g., device removal).
			(void)waitForGpuIdle(queue);
		}

		_mCommandList.Reset();
		_mFrames.clear();
		_mFence.Reset();

		if (nullptr != _mFenceEvent)
		{
			CloseHandle(_mFenceEvent);
			_mFenceEvent = nullptr;
		}

		_mNextFenceValue = 0;
		_mActiveFrameIndex.reset();
		_mCommandListOpen = false;
		_mInitialized = false;
		_mRequiresGpuIdle = false;
	}

	bool D3D12FrameRing::closeCurrentRecording()
	{
		if (!_mCommandListOpen)
		{
			return true;
		}

		if (nullptr == _mCommandList)
		{
			return false;
		}

		if (FAILED(_mCommandList->Close()))
		{
			return false;
		}

		_mCommandListOpen = false;
		_mActiveFrameIndex.reset();
		return true;
	}

	bool D3D12FrameRing::waitForFenceValue(unsigned __int64 targetValue)
	{
		if (nullptr == _mFence)
		{
			return false;
		}

		while (true)
		{
			const UINT64 completed = _mFence->GetCompletedValue();
			if (UINT64_MAX == completed)
			{
				return false;
			}

			if (0 == targetValue || completed >= static_cast<UINT64>(targetValue))
			{
				return true;
			}

			if (nullptr == _mFenceEvent)
			{
				return false;
			}

			if (FAILED(_mFence->SetEventOnCompletion(static_cast<UINT64>(targetValue), _mFenceEvent)))
			{
				return false;
			}

			if (WAIT_OBJECT_0 != WaitForSingleObject(_mFenceEvent, INFINITE))
			{
				return false;
			}
		}
	}
} // namespace Isatronia::Rendering
