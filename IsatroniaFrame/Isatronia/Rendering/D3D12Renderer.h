//--------------------------------------------------------------------------------------
// File: D3D12Renderer.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// D3D12 2D sprite renderer with revision-keyed texture caching, deferred descriptor
// slot reclamation, built-in 8x8 ASCII bitmap font atlas, and optional RGBA8 readback.
//--------------------------------------------------------------------------------------
#pragma once

#include <Windows.h>
#include <d3d12.h>
#include <wrl/client.h>

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "D3D12Device.h"
#include "D3D12Frame.h"
#include "IRenderBackend.h"

namespace Isatronia::Rendering
{
	/// Renders 2D Image commands and bitmap debug text through D3D12Device and D3D12FrameRing.
	class D3D12Renderer
	{
	public:
		static constexpr unsigned __int32 MaxDescriptors = 1024;

		D3D12Renderer();
		~D3D12Renderer();
		D3D12Renderer(const D3D12Renderer&) = delete;
		D3D12Renderer& operator=(const D3D12Renderer&) = delete;

		/// Caller must wait for all in-flight GPU work to complete before re-initializing.
		bool initialize(D3D12Device& device, D3D12FrameRing& frameRing);
		/// Records and submits one frame of 2D sprites, debug text, and optional backbuffer readback.
		/// Returns false without committing unsubmitted texture cache updates on recording, submission, or descriptor exhaustion failure.
		bool renderFrame(
			D3D12Device& device,
			D3D12FrameRing& frameRing,
			unsigned __int32 frameIndex,
			const std::vector<ImageCommand>& commands,
			const std::vector<DebugText2D>& debugTexts,
			bool captureReadback = false);
		/// Waits for GPU idle, converts the pending BGRA8 readback into RGBA8, and clears pending state.
		bool consumeReadback(D3D12Device& device, D3D12FrameRing& frameRing, ReadbackImage& outImage);
		bool hasPendingReadback() const;
		void discardReadback() noexcept;
		bool isInitialized() const;
		/// Image copies submitted successfully since initialization, excluding the font atlas.
		[[nodiscard]] unsigned __int64 imageUploadCount() const { return _mImageUploadCount; }
		/// Caller must wait for all in-flight GPU work to complete before calling shutdown().
		void shutdown();

	private:
		// Managed IDs start at one. Distinguish simultaneous unmanaged images (ID zero)
		// without retaining a borrowed pointer. A revision check still guards address reuse.
		struct TextureKey
		{
			bool operator==(const TextureKey&) const = default;

			size_t mId;
			std::uintptr_t mLocalAddress;
		};

		struct TextureKeyHash
		{
			size_t operator()(const TextureKey& _KEY) const noexcept
			{
				return _KEY.mId ^ _KEY.mLocalAddress;
			}
		};

		struct CachedTexture
		{
			unsigned __int64 revision = 0;
			unsigned __int32 width = 0;
			unsigned __int32 height = 0;
			unsigned __int32 descriptorSlot = 0;
			Microsoft::WRL::ComPtr<ID3D12Resource> texture;
			unsigned __int64 lastUsedStamp = 0;
		};

		struct FrameVertexBuffer
		{
			Microsoft::WRL::ComPtr<ID3D12Resource> resource;
			unsigned __int64 capacityBytes = 0;
		};

		bool createRootSignature(ID3D12Device* device);
		bool createPipelineState(ID3D12Device* device);
		bool createFontAtlas(D3D12Device& device, D3D12FrameRing& frameRing);
		void createTextureSrv(ID3D12Device* device, ID3D12Resource* texture, unsigned __int32 descriptorSlot);
		D3D12_CPU_DESCRIPTOR_HANDLE srvCpuHandle(unsigned __int32 _SLOT) const;
		D3D12_GPU_DESCRIPTOR_HANDLE srvGpuHandle(unsigned __int32 _SLOT) const;

	private:
		Microsoft::WRL::ComPtr<ID3D12RootSignature> _mRootSignature;
		Microsoft::WRL::ComPtr<ID3D12PipelineState> _mPipelineState;
		Microsoft::WRL::ComPtr<ID3D12PipelineState> _mCrossfadePipeline;
		Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> _mSrvHeap;
		Microsoft::WRL::ComPtr<ID3D12Resource> _mFontAtlasTexture;
		Microsoft::WRL::ComPtr<ID3D12Resource> _mReadbackBuffer;
		std::unordered_map<TextureKey, CachedTexture, TextureKeyHash> _mTextureCache;
		std::vector<unsigned __int32> _mFreeDescriptorSlots;
		std::vector<std::vector<unsigned __int32>> _mPendingFreeSlots;
		std::vector<FrameVertexBuffer> _mPerFrameVertexBuffers;
		unsigned __int64 _mImageUploadCount = 0;
		unsigned __int64 _mFrameStamp;
		std::vector<unsigned __int64> _mFrameSlotStamps;
		unsigned __int32 _mSrvDescriptorSize;
		unsigned __int64 _mReadbackCapacityBytes;
		unsigned __int32 _mPendingReadbackWidth;
		unsigned __int32 _mPendingReadbackHeight;
		unsigned __int32 _mPendingReadbackRowPitch;
		bool _mHasPendingReadback;
		bool _mInitialized;
	};
} // namespace Isatronia::Rendering
