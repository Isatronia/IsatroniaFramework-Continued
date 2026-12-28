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
		void resize(unsigned __int32 _WIDTH, unsigned __int32 _HEIGHT) override;
		void stop() noexcept override;

		[[nodiscard]] BackendType backendType() const noexcept override { return BackendType::DDraw; }
		[[nodiscard]] bool supports(BackendCapability) const noexcept override { return false; }
		[[nodiscard]] bool isAvailable() const noexcept override { return _mAvailable.load(); }
		[[nodiscard]] bool supportsReadback() const noexcept override { return false; }

		void beginFrame() override;
		[[nodiscard]] std::optional<BackendFrameResult> present(const RenderBatch& batch) override;
		[[nodiscard]] std::optional<BackendFrameResult> endFrame() override;

	protected:
		virtual HRESULT lockSurface(DDSURFACEDESC2& _DESC);
		virtual HRESULT unlockSurface() noexcept;
		virtual HRESULT presentSurface();

	private:
		void createSurfaces();
		void attachClipper();
		void checkSurface(HRESULT _HR);
		void drawOverlay();
		void renderTargetWithTiling(const RenderCommand2D& target);
		void drawImageToDDSurface(Resource::Image& image, const RECT& srcRect, const RECT& destRect, ScaleMode mode);
		void plotPixel(__int32 x, __int32 y, __int32 r, __int32 g, __int32 b, __int32 a);

		const bool _mFullScreen;
		std::atomic<bool> _mAvailable{ false };
		Microsoft::WRL::ComPtr<IDirectDraw7> _mDD;
		Microsoft::WRL::ComPtr<IDirectDrawSurface7> _mPrimary;
		Microsoft::WRL::ComPtr<IDirectDrawSurface7> _mBackBuffer;
		Microsoft::WRL::ComPtr<IDirectDrawClipper> _mClipper;
		RECT _mBounds{};
		DDSURFACEDESC2 _mSurface{};
		DDPIXELFORMAT _mPixelFormat{};
		std::optional<BackendFrameResult> _mLockFailure;
		bool _mLocked = false;
		bool _mDeferred = false;
		std::vector<DebugText2D> _mOverlay;
	};
}
