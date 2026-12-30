
//--------------------------------------------------------------------------------------
// File: RenderTypes.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Shared rendering types independent of concrete graphics backends.
// All rendering backends consume these shared types.
//--------------------------------------------------------------------------------------
#pragma once

#include "../Framework/IFMemory.h"
#include "../Framework/Timer.h"
#include "../Memory/IFMemory.h"
#include "../Resource/Image.h"
#include <string>
#include <utility>
#include <vector>

namespace Isatronia::Rendering {

	/// Render backends available for runtime selection.
	enum class BackendType
	{
		DDraw,
		D2D, // Legacy backend identifier for command-line compatibility.
		D3D12,
		OpenGL,
		Auto
	};

	/// Scale / tiling mode for rendering a 2D image.
	enum class ScaleMode
	{
		Fixed,		// Native pixel size, positioned at (dest.x, dest.y)
		Repeat,		// Tile the image across the destination rect
		Stretch		// Stretch to fill the entire destination rect
	};

	/// One strong reference per managed input. External images must stay alive at a stable address.
	class ImageInput final
	{
	public:
		ImageInput() noexcept = default;

		ImageInput(Memory::Handle<const Resource::Image> _IMAGE) noexcept : _mOwner(std::move(_IMAGE)) {}

		ImageInput(Memory::Handle<Resource::Image> _IMAGE) noexcept : _mOwner(std::move(_IMAGE)) {}

		// Compatibility for existing borrowed submissions.
		ImageInput(const Framework::ObserverPtr<Resource::Image>& _IMAGE) : _mExternal(_IMAGE.get()) {}

		[[nodiscard]] static ImageInput borrow(const Resource::Image& _IMAGE) noexcept
		{
			ImageInput input;
			input._mExternal = &_IMAGE;
			return input;
		}

		static ImageInput borrow(const Resource::Image&&) = delete;

		[[nodiscard]] Memory::ObjectID managedId() const noexcept { return _mOwner.id(); }

		[[nodiscard]] const Resource::Image* get() const noexcept
		{
			return _mOwner ? _mOwner.operator->() : _mExternal;
		}

		const Resource::Image* operator->() const noexcept { return get(); }

		const Resource::Image& operator*() const noexcept { return *get(); }

	private:
		Memory::Handle<const Resource::Image> _mOwner;
		const Resource::Image* _mExternal = nullptr;
	};

	/// A single 2D render command: what to draw, where, and how.
	struct RenderCommand2D
	{
		ImageInput image;
		RECT destination;
		ScaleMode scaleMode = ScaleMode::Fixed;
	};

	/// Each input independently owns or borrows its image. Placement is supplied separately.
	struct Crossfade
	{
		ImageInput first;
		ImageInput second;
		double progress = 0.0;
	};

	/// A platform-neutral debug text overlay entry.
	struct DebugText2D
	{
		__int32 x = 0;
		__int32 y = 0;
		std::wstring text;
	};

	enum class ReadbackRequestResult
	{
		Accepted,
		Unsupported,
		Unavailable
	};

	/// Tightly packed RGBA8, left to right within each row, top row first.
	struct ReadbackImage
	{
		unsigned __int32 width = 0;
		unsigned __int32 height = 0;
		std::vector<unsigned __int8> rgbaPixels;
		unsigned __int64 frameIndex = 0; // Logical presentation attempt, independent of swapchain slot.
	};

	/// Host software presentation outcome for a frame timing record.
	enum class FramePresentStatus
	{
		NotPresented,
		Succeeded,
		Failed
	};

	/// Software API timing record captured using Framework::Clock (steady_clock).
	/// These timestamps measure host API calls, NOT physical display scanout or photon emission time.
	struct FrameTimingRecord
	{
		unsigned __int64 frameIndex = 0;
		Framework::TimePoint frameStartTime{};
		Framework::TimePoint presentCallStartTime{};
		Framework::TimePoint presentCallEndTime{};
		FramePresentStatus status = FramePresentStatus::NotPresented;
		__int32 errorCode = 0;
	};

} // namespace Isatronia::Rendering
