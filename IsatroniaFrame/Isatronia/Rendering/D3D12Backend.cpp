//--------------------------------------------------------------------------------------
// File: D3D12Backend.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "D3D12Backend.h"

#include <stdexcept>
#include <utility>

namespace Isatronia::Rendering
{
	D3D12Backend::~D3D12Backend()
	{
		stop();
	}

	void D3D12Backend::initialize(void* window, unsigned __int32 width, unsigned __int32 height)
	{
		stop();
		try
		{
			if (!_mDevice.initialize(static_cast<HWND>(window), width, height))
			{
				throw std::runtime_error("Failed to initialize D3D12 device.");
			}
			if (!_mFrameRing.initialize(_mDevice.device(), D3D12Device::BufferCount))
			{
				throw std::runtime_error("Failed to initialize D3D12 frame ring.");
			}
			if (!_mRenderer.initialize(_mDevice, _mFrameRing))
			{
				throw std::runtime_error("Failed to initialize D3D12 renderer.");
			}
			_mAvailable.store(true);
		}
		catch (...)
		{
			stop();
			throw;
		}
	}

	void D3D12Backend::resize(unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT)
	{
		// A blocked frame ring can recover through the existing resize synchronization.
		if (!_mAvailable.load() || 0 == _WIDTH || 0 == _HEIGHT
			|| (_WIDTH == _mDevice.width() && _HEIGHT == _mDevice.height()))
		{
			return;
		}
		_mAvailable.store(false);
		_mAvailable.store(_mFrameRing.waitForGpuIdle(_mDevice.commandQueue()) && _mDevice.resize(_WIDTH, _HEIGHT));
	}

	void D3D12Backend::stop() noexcept
	{
		_mAvailable.store(false);
		_mFrameRing.shutdown(_mDevice.commandQueue());
		_mRenderer.shutdown();
		_mDevice.shutdown();
	}

	bool D3D12Backend::supports(BackendCapability _CAP) const noexcept
	{
		switch (_CAP)
		{
		case BackendCapability::HardwareAcceleration:
		case BackendCapability::AlphaBlending:
		case BackendCapability::ShaderSupport:
		case BackendCapability::D3D12Support:
			return true;
		default:
			return false;
		}
	}

	void D3D12Backend::beginFrame()
	{
	}

	void D3D12Backend::checkDevice(HRESULT _HR)
	{
		if (DXGI_ERROR_DEVICE_REMOVED == _HR || DXGI_ERROR_DEVICE_RESET == _HR || DXGI_ERROR_DEVICE_HUNG == _HR
			|| nullptr == _mDevice.device() || FAILED(_mDevice.device()->GetDeviceRemovedReason()))
		{
			_mAvailable.store(false);
		}
	}

	HRESULT D3D12Backend::presentVSync()
	{
		return _mDevice.presentVSync();
	}

	bool D3D12Backend::consumeReadback(ReadbackImage& _OUT)
	{
		return _mRenderer.consumeReadback(_mDevice, _mFrameRing, _OUT);
	}

	std::optional<BackendFrameResult> D3D12Backend::present(const RenderBatch& batch)
	{
		if (!isAvailable() || !_mRenderer.renderFrame(_mDevice, _mFrameRing, _mDevice.currentBackBufferIndex(),
			batch.commands, batch.debugTexts, batch.captureReadback))
		{
			const Framework::TimePoint failure = Framework::Clock::now();
			_mRenderer.discardReadback();
			checkDevice(E_FAIL);
			return BackendFrameResult{ failure, failure, static_cast<__int32>(E_FAIL), std::nullopt };
		}

		BackendFrameResult result;
		result.presentCallStartTime = Framework::Clock::now();
		const HRESULT hr = presentVSync();
		result.presentCallEndTime = Framework::Clock::now();
		if (FAILED(hr))
		{
			_mRenderer.discardReadback();
			result.errorCode = static_cast<__int32>(hr);
			checkDevice(hr);
		}
		else if (batch.captureReadback)
		{
			ReadbackImage image;
			if (hasPendingReadback() && consumeReadback(image))
			{
				result.readback = std::move(image);
			}
			else
			{
				_mRenderer.discardReadback();
				checkDevice(E_FAIL);
			}
		}
		return result;
	}

	std::optional<BackendFrameResult> D3D12Backend::endFrame()
	{
		return std::nullopt;
	}
}
