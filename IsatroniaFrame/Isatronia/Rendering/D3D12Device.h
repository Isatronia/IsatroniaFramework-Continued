//--------------------------------------------------------------------------------------
// File: D3D12Device.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Encapsulates the D3D12 device, DXGI factory and adapter selection, command queue,
// flip-discard swapchain, RTV descriptor heap, debug layer info queue, resize,
// VSync present, and clean shutdown.
//--------------------------------------------------------------------------------------
#pragma once

#include <Windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <array>
#include <optional>
#include <string>

namespace Isatronia::Rendering
{
	/// Metadata describing the DXGI adapter backing a D3D12Device.
	struct D3D12AdapterInfo
	{
		std::wstring description;
		unsigned __int32 vendorId = 0;
		unsigned __int32 deviceId = 0;
		LUID luid{};
		bool isHardware = false;
	};

	/// Owns the core D3D12 device, command queue, swapchain, and backbuffer RTV heap.
	class D3D12Device
	{
	public:
		static constexpr unsigned __int32 BufferCount = 2;
		static constexpr DXGI_FORMAT BackBufferFormat = DXGI_FORMAT_B8G8R8A8_UNORM;

		D3D12Device();
		~D3D12Device();
		D3D12Device(const D3D12Device&) = delete;
		D3D12Device& operator=(const D3D12Device&) = delete;

		bool initialize(HWND hWnd, unsigned __int32 width, unsigned __int32 height);
		/// Caller must wait for all in-flight GPU work referencing backbuffers to complete before calling resize().
		bool resize(unsigned __int32 width, unsigned __int32 height);
		HRESULT presentVSync();
		unsigned __int32 currentBackBufferIndex() const;
		ID3D12Resource* backBuffer(unsigned __int32 _INDEX) const;
		D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle(unsigned __int32 _INDEX) const;
		ID3D12Device* device() const;
		ID3D12CommandQueue* commandQueue() const;
		unsigned __int32 width() const;
		unsigned __int32 height() const;
		const D3D12AdapterInfo& adapterInfo() const;
		bool isInitialized() const;
		bool isDebugLayerEnabled() const;
		bool hasInfoQueue() const;
		std::optional<unsigned __int64> debugLayerErrorCount() const;
		/// Caller must wait for all in-flight GPU work to complete before calling shutdown().
		void shutdown();

	private:
		bool createBackBufferViews();

	private:
		Microsoft::WRL::ComPtr<IDXGIFactory6> _mFactory;
		Microsoft::WRL::ComPtr<ID3D12Device> _mDevice;
		Microsoft::WRL::ComPtr<ID3D12InfoQueue> _mInfoQueue;
		Microsoft::WRL::ComPtr<ID3D12CommandQueue> _mCommandQueue;
		Microsoft::WRL::ComPtr<IDXGISwapChain3> _mSwapChain;
		Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> _mRtvHeap;
		std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, BufferCount> _mBackBuffers;
		D3D12AdapterInfo _mAdapterInfo;
		unsigned __int32 _mRtvDescriptorSize;
		unsigned __int32 _mWidth;
		unsigned __int32 _mHeight;
		bool _mInitialized;
		bool _mDebugLayerEnabled;
	};
} // namespace Isatronia::Rendering
