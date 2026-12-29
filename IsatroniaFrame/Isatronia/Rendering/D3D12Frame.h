//--------------------------------------------------------------------------------------
// File: D3D12Frame.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Encapsulates per-frame D3D12 command allocators, a single graphics command list,
// fence synchronization, GPU idle waits, and deferred COM resource releases.
//--------------------------------------------------------------------------------------
#pragma once

#include <Windows.h>
#include <d3d12.h>
#include <wrl/client.h>

#include <atomic>
#include <optional>
#include <vector>

namespace Isatronia::Rendering
{
	/// Manages a ring of per-frame command allocators, fence tracking, and deferred COM releases.
	class D3D12FrameRing
	{
	public:
		using Signal = HRESULT (*)(ID3D12CommandQueue*, ID3D12Fence*, UINT64) noexcept;
		explicit D3D12FrameRing(Signal _SIGNAL = nullptr);
		~D3D12FrameRing();
		D3D12FrameRing(const D3D12FrameRing&) = delete;
		D3D12FrameRing& operator=(const D3D12FrameRing&) = delete;

		/// Re-calling initialize() invokes shutdown(nullptr) without waiting for GPU idle.
		bool initialize(ID3D12Device* device, unsigned __int32 frameCount);
		/// Fails after a Signal failure until waitForGpuIdle(queue) succeeds or shutdown()/initialize() runs.
		bool beginFrame(unsigned __int32 frameIndex);
		/// Closes and submits the open command list; frameIndex must match the frame opened by beginFrame().
		bool submitAndSignal(ID3D12CommandQueue* queue, unsigned __int32 frameIndex);
		/// Must be passed the same queue used with submitAndSignal().
		/// Calling while a command list is open clears all deferred releases, including any for the unsubmitted recording.
		bool waitForGpuIdle(ID3D12CommandQueue* queue);
		/// Out-of-range _FRAME_INDEX drops _RESOURCE immediately instead of deferring.
		void deferRelease(unsigned __int32 _FRAME_INDEX, Microsoft::WRL::ComPtr<IUnknown> _RESOURCE);
		void discardCurrentRecording();

		ID3D12GraphicsCommandList* commandList() const;
		unsigned __int32 frameCount() const;
		/// Returns raw GetCompletedValue(): UINT64_MAX indicates device removal, 0 when uninitialized/no fence.
		unsigned __int64 lastCompletedFence() const;
		/// Fence from the last successful submission in this slot, or zero before its first submission.
		[[nodiscard]] unsigned __int64 submittedFence(unsigned __int32 _INDEX) const
		{
			return _mFrames.at(_INDEX).fenceValue;
		}

		/// Wait only for a previously signaled value without draining the open recording's resources.
		bool waitForFenceValue(unsigned __int64 targetValue);
		bool isInitialized() const;
		/// Readback requests can observe a blocked submission concurrently with frame work.
		[[nodiscard]] bool requiresGpuIdle() const noexcept { return _mRequiresGpuIdle.load(); }

		/// If queue is non-null, it must be the same queue used with submitAndSignal().
		/// Waits for GPU idle if queue is non-null (ignoring wait failure during teardown), drains deferred releases, closes event, releases COM objects.
		void shutdown(ID3D12CommandQueue* queue = nullptr);

	private:
		struct FrameContext
		{
			Microsoft::WRL::ComPtr<ID3D12CommandAllocator> allocator;
			unsigned __int64 fenceValue = 0;
			std::vector<Microsoft::WRL::ComPtr<IUnknown>> deferredReleases;
		};

		bool closeCurrentRecording();

	private:
		std::vector<FrameContext> _mFrames;
		Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> _mCommandList;
		Microsoft::WRL::ComPtr<ID3D12Fence> _mFence;
		HANDLE _mFenceEvent;
		unsigned __int64 _mNextFenceValue;
		std::optional<unsigned __int32> _mActiveFrameIndex;
		bool _mCommandListOpen;
		bool _mInitialized;
		std::atomic<bool> _mRequiresGpuIdle;
		const Signal _mSignal;
	};
} // namespace Isatronia::Rendering
