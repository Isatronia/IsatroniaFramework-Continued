//--------------------------------------------------------------------------------------
// File: DDBackend.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include "IRenderBackend.h"

#include <Windows.h>
#include <ddraw.h>
#include <wrl/client.h>

#include <atomic>

namespace Isatronia::Rendering
{
	class DDBackend : public IRenderBackend
	{
	public:
		explicit DDBackend(bool _FULL_SCREEN = false) : _mFullScreen(_FULL_SCREEN) {}
		~DDBackend() override;
		void initialize(void* window, unsigned __int32 width, unsigned __int32 height) override;
		void resize(unsigned __int32 width, unsigned __int32 height) override;
		void stop() noexcept override;

		[[nodiscard]] BackendType backendType() const noexcept override { return BackendType::DDraw; }
		[[nodiscard]] bool supports(BackendCapability) const noexcept override { return false; }
		[[nodiscard]] bool isAvailable() const noexcept override { return _mAvailable.load(); }
		[[nodiscard]] bool supportsReadback() const noexcept override { return true; }

		void beginFrame() override;
		[[nodiscard]] std::optional<BackendFrameResult> present(const RenderBatch& batch) override;
		[[nodiscard]] std::optional<BackendFrameResult> endFrame() override;

	protected:
		virtual HRESULT lockSurface(DDSURFACEDESC2& _DESC);
		virtual HRESULT unlockSurface() noexcept;
		virtual std::optional<ReadbackImage> captureReadback() const;
		virtual HRESULT presentSurface(IDirectDrawSurface7& _TARGET, RECT _DEST, IDirectDrawSurface7& _SOURCE, RECT _SRC);

	private:
		void createSurfaces();
		HRESULT createBackBuffer(DWORD _WIDTH, DWORD _HEIGHT);
		HRESULT discardFrame() noexcept;
		void checkSurface(HRESULT _HR);
		void drawOverlay();
		void renderTargetWithTiling(const RenderCommand2D& target);
		void drawImageToDDSurface(Resource::Image& image, const RECT& srcRect, const RECT& destRect, ScaleMode mode);
		void plotPixel(__int32 _X, __int32 _Y, const Resource::RGBAInfo& _COLOR);

	private:
		const bool _mFullScreen;
		HWND _mWindow = nullptr;
		std::atomic<bool> _mAvailable{ false };
		Microsoft::WRL::ComPtr<IDirectDraw7> _mDD;
		Microsoft::WRL::ComPtr<IDirectDrawSurface7> _mPrimary;
		Microsoft::WRL::ComPtr<IDirectDrawSurface7> _mBackBuffer;
		RECT _mBounds{};
		DDSURFACEDESC2 _mSurface{};
		std::optional<ReadbackImage> _mCapture;
		std::optional<BackendFrameResult> _mLockFailure;
		bool _mLocked = false;
		bool _mDeferred = false;
		std::vector<DebugText2D> _mOverlay;
	};
}
