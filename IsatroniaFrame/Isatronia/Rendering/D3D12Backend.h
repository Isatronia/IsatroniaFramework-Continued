//--------------------------------------------------------------------------------------
// File: D3D12Backend.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "D3D12Device.h"
#include "D3D12Frame.h"
#include "D3D12Renderer.h"
#include "IRenderBackend.h"

#include <atomic>

namespace Isatronia::Rendering
{
	class D3D12Backend : public IRenderBackend
	{
	public:
		D3D12Backend() = default;
		~D3D12Backend() override;
		void initialize(void* window, unsigned __int32 width, unsigned __int32 height) override;
		void resize(unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT) override;
		void stop() noexcept override;

		[[nodiscard]] BackendType backendType() const noexcept override { return BackendType::D3D12; }
		[[nodiscard]] bool supports(BackendCapability _CAP) const noexcept override;
		[[nodiscard]] bool isAvailable() const noexcept override
		{
			return _mAvailable.load() && !_mFrameRing.requiresGpuIdle();
		}

		[[nodiscard]] bool supportsReadback() const noexcept override { return true; }

		void beginFrame() override;
		[[nodiscard]] std::optional<BackendFrameResult> present(const RenderBatch& batch) override;
		[[nodiscard]] std::optional<BackendFrameResult> endFrame() override;

		[[nodiscard]] const D3D12AdapterInfo& adapterInfo() const { return _mDevice.adapterInfo(); }
		[[nodiscard]] unsigned __int64 imageUploadCount() const { return _mRenderer.imageUploadCount(); }
		[[nodiscard]] bool isDebugLayerEnabled() const { return _mDevice.isDebugLayerEnabled(); }
		[[nodiscard]] bool hasInfoQueue() const { return _mDevice.hasInfoQueue(); }
		[[nodiscard]] std::optional<unsigned __int64> debugLayerErrorCount() const { return _mDevice.debugLayerErrorCount(); }

	protected:
		explicit D3D12Backend(D3D12FrameRing::Signal _SIGNAL) : _mFrameRing(_SIGNAL) {}

		virtual HRESULT presentVSync();
		virtual bool consumeReadback(ReadbackImage& _OUT);
		[[nodiscard]] bool hasPendingReadback() const { return _mRenderer.hasPendingReadback(); }

	private:
		void checkDevice(HRESULT _HR);

		D3D12Device _mDevice;
		D3D12FrameRing _mFrameRing;
		D3D12Renderer _mRenderer;
		std::atomic<bool> _mAvailable{ false };
	};
}
