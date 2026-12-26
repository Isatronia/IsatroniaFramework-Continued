//--------------------------------------------------------------------------------------
// File: D3D12Device.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "D3D12Device.h"

#include <cstddef>
#include <vector>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")

namespace Isatronia::Rendering
{
	D3D12Device::D3D12Device()
		: _mRtvDescriptorSize(0),
		  _mWidth(0),
		  _mHeight(0),
		  _mInitialized(false),
		  _mDebugLayerEnabled(false)
	{
	}

	D3D12Device::~D3D12Device()
	{
		shutdown();
	}

	bool D3D12Device::initialize(HWND hWnd, unsigned __int32 width, unsigned __int32 height)
	{
		shutdown();

		if (nullptr == hWnd || 0 == width || 0 == height)
		{
			return false;
		}

		UINT factoryFlags = 0;
#ifdef _DEBUG
		Microsoft::WRL::ComPtr<ID3D12Debug> debugController;
		if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController))))
		{
			debugController->EnableDebugLayer();
			_mDebugLayerEnabled = true;
			factoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
		}
#endif

		if (FAILED(CreateDXGIFactory2(factoryFlags, IID_PPV_ARGS(&_mFactory))))
		{
			shutdown();
			return false;
		}

		for (UINT adapterIndex = 0; ; ++adapterIndex)
		{
			Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
			const HRESULT enumHr = _mFactory->EnumAdapterByGpuPreference(
				adapterIndex,
				DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
				IID_PPV_ARGS(&adapter));
			if (DXGI_ERROR_NOT_FOUND == enumHr)
			{
				break;
			}
			if (FAILED(enumHr))
			{
				shutdown();
				return false;
			}

			DXGI_ADAPTER_DESC1 desc{};
			if (FAILED(adapter->GetDesc1(&desc)))
			{
				continue;
			}
			if (0 != (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
			{
				continue;
			}

			Microsoft::WRL::ComPtr<ID3D12Device> candidateDevice;
			if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&candidateDevice))))
			{
				_mDevice = candidateDevice;
				_mAdapterInfo.description = desc.Description;
				_mAdapterInfo.vendorId = static_cast<unsigned __int32>(desc.VendorId);
				_mAdapterInfo.deviceId = static_cast<unsigned __int32>(desc.DeviceId);
				_mAdapterInfo.luid = desc.AdapterLuid;
				_mAdapterInfo.isHardware = true;
				break;
			}
		}

		if (nullptr == _mDevice)
		{
			Microsoft::WRL::ComPtr<IDXGIAdapter1> warpAdapter;
			if (FAILED(_mFactory->EnumWarpAdapter(IID_PPV_ARGS(&warpAdapter))))
			{
				shutdown();
				return false;
			}

			Microsoft::WRL::ComPtr<ID3D12Device> warpDevice;
			if (FAILED(D3D12CreateDevice(warpAdapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&warpDevice))))
			{
				shutdown();
				return false;
			}

			_mDevice = warpDevice;
			DXGI_ADAPTER_DESC1 desc{};
			if (SUCCEEDED(warpAdapter->GetDesc1(&desc)))
			{
				_mAdapterInfo.description = desc.Description;
				_mAdapterInfo.vendorId = static_cast<unsigned __int32>(desc.VendorId);
				_mAdapterInfo.deviceId = static_cast<unsigned __int32>(desc.DeviceId);
				_mAdapterInfo.luid = desc.AdapterLuid;
			}
			_mAdapterInfo.isHardware = false;
		}

#ifdef _DEBUG
		(void)_mDevice.As(&_mInfoQueue);
#endif

		D3D12_COMMAND_QUEUE_DESC queueDesc{};
		queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
		queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
		if (FAILED(_mDevice->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&_mCommandQueue))))
		{
			shutdown();
			return false;
		}

		DXGI_SWAP_CHAIN_DESC1 swapChainDesc{};
		swapChainDesc.Width = width;
		swapChainDesc.Height = height;
		swapChainDesc.Format = BackBufferFormat;
		swapChainDesc.Stereo = FALSE;
		swapChainDesc.SampleDesc.Count = 1;
		swapChainDesc.SampleDesc.Quality = 0;
		swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		swapChainDesc.BufferCount = BufferCount;
		swapChainDesc.Scaling = DXGI_SCALING_STRETCH;
		swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		swapChainDesc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
		swapChainDesc.Flags = 0;

		DXGI_SWAP_CHAIN_FULLSCREEN_DESC fullscreenDesc{};
		fullscreenDesc.Windowed = TRUE;

		Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain1;
		if (FAILED(_mFactory->CreateSwapChainForHwnd(
			_mCommandQueue.Get(),
			hWnd,
			&swapChainDesc,
			&fullscreenDesc,
			nullptr,
			&swapChain1)))
		{
			shutdown();
			return false;
		}

		if (FAILED(_mFactory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER)))
		{
			shutdown();
			return false;
		}

		if (FAILED(swapChain1.As(&_mSwapChain)))
		{
			shutdown();
			return false;
		}

		D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc{};
		rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
		rtvHeapDesc.NumDescriptors = BufferCount;
		rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
		if (FAILED(_mDevice->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&_mRtvHeap))))
		{
			shutdown();
			return false;
		}
		_mRtvDescriptorSize = static_cast<unsigned __int32>(
			_mDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV));

		if (!createBackBufferViews())
		{
			shutdown();
			return false;
		}

		_mWidth = width;
		_mHeight = height;
		_mInitialized = true;
		return true;
	}

	bool D3D12Device::resize(unsigned __int32 width, unsigned __int32 height)
	{
		if (!_mInitialized || nullptr == _mSwapChain)
		{
			return false;
		}
		if (0 == width || 0 == height)
		{
			return true;
		}

		for (unsigned __int32 i = 0; i < BufferCount; ++i)
		{
			_mBackBuffers[i].Reset();
		}

		if (FAILED(_mSwapChain->ResizeBuffers(BufferCount, width, height, BackBufferFormat, 0)))
		{
			shutdown();
			return false;
		}

		if (!createBackBufferViews())
		{
			shutdown();
			return false;
		}

		_mWidth = width;
		_mHeight = height;
		return true;
	}

	HRESULT D3D12Device::presentVSync()
	{
		if (!_mInitialized || nullptr == _mSwapChain)
		{
			return E_FAIL;
		}
		return _mSwapChain->Present(1, 0);
	}

	unsigned __int32 D3D12Device::currentBackBufferIndex() const
	{
		if (nullptr == _mSwapChain)
		{
			return 0;
		}
		return static_cast<unsigned __int32>(_mSwapChain->GetCurrentBackBufferIndex());
	}

	ID3D12Resource* D3D12Device::backBuffer(unsigned __int32 _INDEX) const
	{
		if (BufferCount <= _INDEX)
		{
			return nullptr;
		}
		return _mBackBuffers[_INDEX].Get();
	}

	D3D12_CPU_DESCRIPTOR_HANDLE D3D12Device::rtvHandle(unsigned __int32 _INDEX) const
	{
		D3D12_CPU_DESCRIPTOR_HANDLE handle{};
		if (nullptr == _mRtvHeap || BufferCount <= _INDEX)
		{
			return handle;
		}
		handle = _mRtvHeap->GetCPUDescriptorHandleForHeapStart();
		handle.ptr += static_cast<SIZE_T>(_INDEX) * static_cast<SIZE_T>(_mRtvDescriptorSize);
		return handle;
	}

	ID3D12Device* D3D12Device::device() const
	{
		return _mDevice.Get();
	}

	ID3D12CommandQueue* D3D12Device::commandQueue() const
	{
		return _mCommandQueue.Get();
	}

	unsigned __int32 D3D12Device::width() const
	{
		return _mWidth;
	}

	unsigned __int32 D3D12Device::height() const
	{
		return _mHeight;
	}

	const D3D12AdapterInfo& D3D12Device::adapterInfo() const
	{
		return _mAdapterInfo;
	}

	bool D3D12Device::isInitialized() const
	{
		return _mInitialized;
	}

	bool D3D12Device::isDebugLayerEnabled() const
	{
		return _mDebugLayerEnabled;
	}

	bool D3D12Device::hasInfoQueue() const
	{
		return nullptr != _mInfoQueue;
	}

	std::optional<unsigned __int64> D3D12Device::debugLayerErrorCount() const
	{
#ifdef _DEBUG
		if (nullptr == _mInfoQueue)
		{
			return std::nullopt;
		}

		const UINT64 messageCount = _mInfoQueue->GetNumStoredMessagesAllowedByRetrievalFilter();
		unsigned __int64 errorCount = 0;
		static_assert(alignof(std::max_align_t) >= alignof(D3D12_MESSAGE), "Expected max_align_t alignment for D3D12_MESSAGE.");
		constexpr SIZE_T blockSize = sizeof(std::max_align_t);

		for (UINT64 i = 0; i < messageCount; ++i)
		{
			SIZE_T messageLength = 0;
			if (FAILED(_mInfoQueue->GetMessage(i, nullptr, &messageLength)) || sizeof(D3D12_MESSAGE) > messageLength)
			{
				return std::nullopt;
			}

			const SIZE_T blockCount = (messageLength / blockSize) + ((0 != (messageLength % blockSize)) ? 1 : 0);
			std::vector<std::max_align_t> messageBuffer(blockCount);
			D3D12_MESSAGE* pMessage = reinterpret_cast<D3D12_MESSAGE*>(messageBuffer.data());
			if (FAILED(_mInfoQueue->GetMessage(i, pMessage, &messageLength)) || sizeof(D3D12_MESSAGE) > messageLength)
			{
				return std::nullopt;
			}

			if (D3D12_MESSAGE_SEVERITY_CORRUPTION == pMessage->Severity
				|| D3D12_MESSAGE_SEVERITY_ERROR == pMessage->Severity)
			{
				++errorCount;
			}
		}

		return errorCount;
#else
		return std::nullopt;
#endif
	}

	void D3D12Device::shutdown()
	{
		for (unsigned __int32 i = 0; i < BufferCount; ++i)
		{
			_mBackBuffers[i].Reset();
		}
		_mRtvHeap.Reset();
		_mSwapChain.Reset();
		_mCommandQueue.Reset();
		_mInfoQueue.Reset();
		_mDevice.Reset();
		_mFactory.Reset();
		_mAdapterInfo = D3D12AdapterInfo{};
		_mRtvDescriptorSize = 0;
		_mWidth = 0;
		_mHeight = 0;
		_mInitialized = false;
		_mDebugLayerEnabled = false;
	}

	bool D3D12Device::createBackBufferViews()
	{
		if (nullptr == _mDevice || nullptr == _mSwapChain || nullptr == _mRtvHeap)
		{
			return false;
		}

		D3D12_CPU_DESCRIPTOR_HANDLE rtvCpuHandle = _mRtvHeap->GetCPUDescriptorHandleForHeapStart();
		for (unsigned __int32 i = 0; i < BufferCount; ++i)
		{
			if (FAILED(_mSwapChain->GetBuffer(i, IID_PPV_ARGS(&_mBackBuffers[i]))))
			{
				return false;
			}
			_mDevice->CreateRenderTargetView(_mBackBuffers[i].Get(), nullptr, rtvCpuHandle);
			rtvCpuHandle.ptr += static_cast<SIZE_T>(_mRtvDescriptorSize);
		}
		return true;
	}
} // namespace Isatronia::Rendering
