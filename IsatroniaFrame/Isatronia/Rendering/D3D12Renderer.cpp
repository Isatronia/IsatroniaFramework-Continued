//--------------------------------------------------------------------------------------
// File: D3D12Renderer.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "D3D12Renderer.h"
#include "SpriteShaderSource.h"

#include <d3dcompiler.h>

#include <array>
#include <cstddef>
#include <cstring>
#include <limits>
#include <new>
#include <unordered_set>

namespace Isatronia::Rendering
{
	namespace
	{
		constexpr unsigned __int32 kFontAtlasDescriptorSlot = 0;
		constexpr unsigned __int32 kFontAtlasCols = 16;
		constexpr unsigned __int32 kFontAtlasRows = 6;
		constexpr unsigned __int32 kFontGlyphSize = 8;
		constexpr unsigned __int32 kFontAtlasWidth = kFontAtlasCols * kFontGlyphSize;
		constexpr unsigned __int32 kFontAtlasHeight = kFontAtlasRows * kFontGlyphSize;
		constexpr unsigned __int32 kFontGlyphCount = kFontAtlasCols * kFontAtlasRows;
		constexpr unsigned __int32 kFallbackGlyphIndex = 95;
		constexpr float kDebugGlyphScreenSize = 16.0f;
		constexpr unsigned __int64 kInitialVertexBufferBytes = 4096;

		struct SpriteVertex
		{
			float posPx[2];
			float uv[2];
			float tint[4];
		};

		static_assert(32 == sizeof(SpriteVertex), "SpriteVertex must be 32 bytes.");

		struct SpriteRootConstants
		{
			float viewportWidth;
			float viewportHeight;
			unsigned __int32 samplerMode;
			float progress;
		};

		static_assert(16 == sizeof(SpriteRootConstants), "SpriteRootConstants must be 4 DWORDs.");

		struct DrawBatchItem
		{
			unsigned __int32 vertexOffset = 0;
			unsigned __int32 descriptorSlot = 0;
			unsigned __int32 samplerMode = 0;
			unsigned __int32 secondSlot = 0; // Slot zero is reserved for the font atlas.
			float progress = 0.0f;
		};

		// 96 8x8 bitmap glyphs: indices 0..94 cover ASCII 0x20..0x7E, index 95 is the fallback box.
		// MSB (0x80) is the leftmost pixel column; row 0 is the top scanline.
		constexpr std::array<std::array<unsigned __int8, kFontGlyphSize>, kFontGlyphCount> kAsciiFont8x8 = { {
			{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, // 0x20 ' '
			{ 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18, 0x00 }, // 0x21 '!'
			{ 0x66, 0x66, 0x24, 0x00, 0x00, 0x00, 0x00, 0x00 }, // 0x22 '"'
			{ 0x6C, 0x6C, 0xFE, 0x6C, 0xFE, 0x6C, 0x6C, 0x00 }, // 0x23 '#'
			{ 0x18, 0x3E, 0x60, 0x3C, 0x06, 0x7C, 0x18, 0x00 }, // 0x24 '$'
			{ 0x00, 0xC6, 0xCC, 0x18, 0x30, 0x66, 0xC6, 0x00 }, // 0x25 '%'
			{ 0x38, 0x6C, 0x38, 0x76, 0xDC, 0xCC, 0x76, 0x00 }, // 0x26 '&'
			{ 0x18, 0x18, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00 }, // 0x27 '''
			{ 0x0C, 0x18, 0x30, 0x30, 0x30, 0x18, 0x0C, 0x00 }, // 0x28 '('
			{ 0x30, 0x18, 0x0C, 0x0C, 0x0C, 0x18, 0x30, 0x00 }, // 0x29 ')'
			{ 0x00, 0x66, 0x3C, 0xFF, 0x3C, 0x66, 0x00, 0x00 }, // 0x2A '*'
			{ 0x00, 0x18, 0x18, 0x7E, 0x18, 0x18, 0x00, 0x00 }, // 0x2B '+'
			{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x30 }, // 0x2C ','
			{ 0x00, 0x00, 0x00, 0x7E, 0x00, 0x00, 0x00, 0x00 }, // 0x2D '-'
			{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00 }, // 0x2E '.'
			{ 0x02, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x40, 0x00 }, // 0x2F '/'
			{ 0x7C, 0xC6, 0xCE, 0xD6, 0xE6, 0xC6, 0x7C, 0x00 }, // 0x30 '0'
			{ 0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00 }, // 0x31 '1'
			{ 0x7C, 0xC6, 0x0C, 0x18, 0x30, 0x66, 0xFE, 0x00 }, // 0x32 '2'
			{ 0x7C, 0xC6, 0x06, 0x3C, 0x06, 0xC6, 0x7C, 0x00 }, // 0x33 '3'
			{ 0x0C, 0x1C, 0x3C, 0x6C, 0xFE, 0x0C, 0x0C, 0x00 }, // 0x34 '4'
			{ 0xFE, 0xC0, 0xFC, 0x06, 0x06, 0xC6, 0x7C, 0x00 }, // 0x35 '5'
			{ 0x3C, 0x60, 0xC0, 0xFC, 0xC6, 0xC6, 0x7C, 0x00 }, // 0x36 '6'
			{ 0xFE, 0xC6, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x00 }, // 0x37 '7'
			{ 0x7C, 0xC6, 0xC6, 0x7C, 0xC6, 0xC6, 0x7C, 0x00 }, // 0x38 '8'
			{ 0x7C, 0xC6, 0xC6, 0x7E, 0x06, 0x0C, 0x78, 0x00 }, // 0x39 '9'
			{ 0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x00 }, // 0x3A ':'
			{ 0x00, 0x18, 0x18, 0x00, 0x00, 0x18, 0x18, 0x30 }, // 0x3B ';'
			{ 0x06, 0x0C, 0x18, 0x30, 0x18, 0x0C, 0x06, 0x00 }, // 0x3C '<'
			{ 0x00, 0x00, 0x7E, 0x00, 0x00, 0x7E, 0x00, 0x00 }, // 0x3D '='
			{ 0x60, 0x30, 0x18, 0x0C, 0x18, 0x30, 0x60, 0x00 }, // 0x3E '>'
			{ 0x7C, 0xC6, 0x0C, 0x18, 0x18, 0x00, 0x18, 0x00 }, // 0x3F '?'
			{ 0x7C, 0xC6, 0xDE, 0xD6, 0xDE, 0xC0, 0x7C, 0x00 }, // 0x40 '@'
			{ 0x38, 0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0x00 }, // 0x41 'A'
			{ 0xFC, 0xC6, 0xC6, 0xFC, 0xC6, 0xC6, 0xFC, 0x00 }, // 0x42 'B'
			{ 0x3C, 0x66, 0xC0, 0xC0, 0xC0, 0x66, 0x3C, 0x00 }, // 0x43 'C'
			{ 0xF8, 0xCC, 0xC6, 0xC6, 0xC6, 0xCC, 0xF8, 0x00 }, // 0x44 'D'
			{ 0xFE, 0xC0, 0xC0, 0xF8, 0xC0, 0xC0, 0xFE, 0x00 }, // 0x45 'E'
			{ 0xFE, 0xC0, 0xC0, 0xF8, 0xC0, 0xC0, 0xC0, 0x00 }, // 0x46 'F'
			{ 0x3C, 0x66, 0xC0, 0xCE, 0xC6, 0x66, 0x3E, 0x00 }, // 0x47 'G'
			{ 0xC6, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0x00 }, // 0x48 'H'
			{ 0x3C, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00 }, // 0x49 'I'
			{ 0x1E, 0x0C, 0x0C, 0x0C, 0xCC, 0xCC, 0x78, 0x00 }, // 0x4A 'J'
			{ 0xC6, 0xCC, 0xD8, 0xF0, 0xD8, 0xCC, 0xC6, 0x00 }, // 0x4B 'K'
			{ 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xFE, 0x00 }, // 0x4C 'L'
			{ 0xC6, 0xEE, 0xFE, 0xFE, 0xD6, 0xC6, 0xC6, 0x00 }, // 0x4D 'M'
			{ 0xC6, 0xE6, 0xF6, 0xDE, 0xCE, 0xC6, 0xC6, 0x00 }, // 0x4E 'N'
			{ 0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00 }, // 0x4F 'O'
			{ 0xFC, 0xC6, 0xC6, 0xFC, 0xC0, 0xC0, 0xC0, 0x00 }, // 0x50 'P'
			{ 0x7C, 0xC6, 0xC6, 0xC6, 0xD6, 0xDE, 0x7C, 0x06 }, // 0x51 'Q'
			{ 0xFC, 0xC6, 0xC6, 0xFC, 0xD8, 0xCC, 0xC6, 0x00 }, // 0x52 'R'
			{ 0x7C, 0xC6, 0xC0, 0x7C, 0x06, 0xC6, 0x7C, 0x00 }, // 0x53 'S'
			{ 0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x00 }, // 0x54 'T'
			{ 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00 }, // 0x55 'U'
			{ 0xC6, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x10, 0x00 }, // 0x56 'V'
			{ 0xC6, 0xC6, 0xC6, 0xD6, 0xFE, 0xEE, 0xC6, 0x00 }, // 0x57 'W'
			{ 0xC6, 0x6C, 0x38, 0x10, 0x38, 0x6C, 0xC6, 0x00 }, // 0x58 'X'
			{ 0xC6, 0xC6, 0x6C, 0x38, 0x10, 0x10, 0x10, 0x00 }, // 0x59 'Y'
			{ 0xFE, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xFE, 0x00 }, // 0x5A 'Z'
			{ 0x3C, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3C, 0x00 }, // 0x5B '['
			{ 0x40, 0x60, 0x30, 0x18, 0x0C, 0x06, 0x02, 0x00 }, // 0x5C '\'
			{ 0x3C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x3C, 0x00 }, // 0x5D ']'
			{ 0x10, 0x38, 0x6C, 0xC6, 0x00, 0x00, 0x00, 0x00 }, // 0x5E '^'
			{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFE }, // 0x5F '_'
			{ 0x30, 0x18, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x00 }, // 0x60 '`'
			{ 0x00, 0x00, 0x78, 0x0C, 0x7C, 0xCC, 0x76, 0x00 }, // 0x61 'a'
			{ 0xC0, 0xC0, 0xF8, 0xCC, 0xC6, 0xC6, 0xFC, 0x00 }, // 0x62 'b'
			{ 0x00, 0x00, 0x7C, 0xC6, 0xC0, 0xC6, 0x7C, 0x00 }, // 0x63 'c'
			{ 0x06, 0x06, 0x3E, 0x66, 0xC6, 0xC6, 0x7E, 0x00 }, // 0x64 'd'
			{ 0x00, 0x00, 0x7C, 0xC6, 0xFE, 0xC0, 0x7C, 0x00 }, // 0x65 'e'
			{ 0x1C, 0x36, 0x30, 0x7C, 0x30, 0x30, 0x30, 0x00 }, // 0x66 'f'
			{ 0x00, 0x00, 0x76, 0xCC, 0xCC, 0x7C, 0x0C, 0x78 }, // 0x67 'g'
			{ 0xC0, 0xC0, 0xF8, 0xCC, 0xC6, 0xC6, 0xC6, 0x00 }, // 0x68 'h'
			{ 0x18, 0x00, 0x38, 0x18, 0x18, 0x18, 0x3C, 0x00 }, // 0x69 'i'
			{ 0x0C, 0x00, 0x1C, 0x0C, 0x0C, 0x0C, 0xCC, 0x78 }, // 0x6A 'j'
			{ 0xC0, 0xC0, 0xCC, 0xD8, 0xF0, 0xD8, 0xCC, 0x00 }, // 0x6B 'k'
			{ 0x38, 0x18, 0x18, 0x18, 0x18, 0x18, 0x3C, 0x00 }, // 0x6C 'l'
			{ 0x00, 0x00, 0xEC, 0xFE, 0xD6, 0xD6, 0xC6, 0x00 }, // 0x6D 'm'
			{ 0x00, 0x00, 0xDC, 0xF6, 0xC6, 0xC6, 0xC6, 0x00 }, // 0x6E 'n'
			{ 0x00, 0x00, 0x7C, 0xC6, 0xC6, 0xC6, 0x7C, 0x00 }, // 0x6F 'o'
			{ 0x00, 0x00, 0xFC, 0xC6, 0xC6, 0xFC, 0xC0, 0xC0 }, // 0x70 'p'
			{ 0x00, 0x00, 0x7E, 0xC6, 0xC6, 0x7E, 0x06, 0x06 }, // 0x71 'q'
			{ 0x00, 0x00, 0xDC, 0xF6, 0xC0, 0xC0, 0xC0, 0x00 }, // 0x72 'r'
			{ 0x00, 0x00, 0x7E, 0xC0, 0x7C, 0x06, 0xFC, 0x00 }, // 0x73 's'
			{ 0x30, 0x30, 0x7C, 0x30, 0x30, 0x36, 0x1C, 0x00 }, // 0x74 't'
			{ 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0xCE, 0x76, 0x00 }, // 0x75 'u'
			{ 0x00, 0x00, 0xC6, 0xC6, 0x6C, 0x38, 0x10, 0x00 }, // 0x76 'v'
			{ 0x00, 0x00, 0xC6, 0xD6, 0xD6, 0xFE, 0x6C, 0x00 }, // 0x77 'w'
			{ 0x00, 0x00, 0xC6, 0x6C, 0x38, 0x6C, 0xC6, 0x00 }, // 0x78 'x'
			{ 0x00, 0x00, 0xC6, 0xC6, 0xC6, 0x7E, 0x06, 0x7C }, // 0x79 'y'
			{ 0x00, 0x00, 0xFE, 0x0C, 0x38, 0x60, 0xFE, 0x00 }, // 0x7A 'z'
			{ 0x0E, 0x18, 0x18, 0x70, 0x18, 0x18, 0x0E, 0x00 }, // 0x7B '{'
			{ 0x18, 0x18, 0x18, 0x00, 0x18, 0x18, 0x18, 0x00 }, // 0x7C '|'
			{ 0x70, 0x18, 0x18, 0x0E, 0x18, 0x18, 0x70, 0x00 }, // 0x7D '}'
			{ 0x76, 0xDC, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, // 0x7E '~'
			{ 0xFF, 0x81, 0x81, 0x99, 0x99, 0x81, 0x81, 0xFF }  // 95 fallback box
		} };

		bool ComputeTextureCopyLayout(
			unsigned __int32 width,
			unsigned __int32 height,
			unsigned __int32& outRowPitch,
			unsigned __int64& outTotalBytes)
		{
			const unsigned __int64 rowBytes = static_cast<unsigned __int64>(width) * 4u;
			const unsigned __int64 alignment = static_cast<unsigned __int64>(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT);
			if (rowBytes > (std::numeric_limits<unsigned __int64>::max)() - (alignment - 1))
			{
				return false;
			}

			const unsigned __int64 alignedRowPitch = (rowBytes + alignment - 1) & ~(alignment - 1);
			if (alignedRowPitch > static_cast<unsigned __int64>((std::numeric_limits<UINT>::max)()))
			{
				return false;
			}

			if (0 != height && alignedRowPitch > (std::numeric_limits<unsigned __int64>::max)() / static_cast<unsigned __int64>(height))
			{
				return false;
			}

			const unsigned __int64 totalBytes = alignedRowPitch * static_cast<unsigned __int64>(height);
			if (totalBytes > static_cast<unsigned __int64>((std::numeric_limits<size_t>::max)()))
			{
				return false;
			}

			outRowPitch = static_cast<unsigned __int32>(alignedRowPitch);
			outTotalBytes = totalBytes;
			return true;
		}

		D3D12_RESOURCE_BARRIER MakeTransitionBarrier(
			ID3D12Resource* _RESOURCE,
			D3D12_RESOURCE_STATES _BEFORE,
			D3D12_RESOURCE_STATES _AFTER)
		{
			D3D12_RESOURCE_BARRIER barrier{};
			barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
			barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
			barrier.Transition.pResource = _RESOURCE;
			barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
			barrier.Transition.StateBefore = _BEFORE;
			barrier.Transition.StateAfter = _AFTER;
			return barrier;
		}

		bool CreateBufferResource(
			ID3D12Device* device,
			D3D12_HEAP_TYPE heapType,
			unsigned __int64 byteSize,
			D3D12_RESOURCE_STATES initialState,
			Microsoft::WRL::ComPtr<ID3D12Resource>& outResource)
		{
			D3D12_HEAP_PROPERTIES heapProps{};
			heapProps.Type = heapType;
			heapProps.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
			heapProps.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
			heapProps.CreationNodeMask = 1;
			heapProps.VisibleNodeMask = 1;

			D3D12_RESOURCE_DESC desc{};
			desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
			desc.Alignment = 0;
			desc.Width = static_cast<UINT64>(byteSize);
			desc.Height = 1;
			desc.DepthOrArraySize = 1;
			desc.MipLevels = 1;
			desc.Format = DXGI_FORMAT_UNKNOWN;
			desc.SampleDesc.Count = 1;
			desc.SampleDesc.Quality = 0;
			desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
			desc.Flags = D3D12_RESOURCE_FLAG_NONE;

			return SUCCEEDED(device->CreateCommittedResource(
				&heapProps,
				D3D12_HEAP_FLAG_NONE,
				&desc,
				initialState,
				nullptr,
				IID_PPV_ARGS(&outResource)));
		}

		bool CreateTexture2DResource(
			ID3D12Device* device,
			unsigned __int32 width,
			unsigned __int32 height,
			Microsoft::WRL::ComPtr<ID3D12Resource>& outResource)
		{
			D3D12_HEAP_PROPERTIES heapProps{};
			heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;
			heapProps.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
			heapProps.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
			heapProps.CreationNodeMask = 1;
			heapProps.VisibleNodeMask = 1;

			D3D12_RESOURCE_DESC desc{};
			desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
			desc.Alignment = 0;
			desc.Width = static_cast<UINT64>(width);
			desc.Height = static_cast<UINT>(height);
			desc.DepthOrArraySize = 1;
			desc.MipLevels = 1;
			desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			desc.SampleDesc.Count = 1;
			desc.SampleDesc.Quality = 0;
			desc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
			desc.Flags = D3D12_RESOURCE_FLAG_NONE;

			return SUCCEEDED(device->CreateCommittedResource(
				&heapProps,
				D3D12_HEAP_FLAG_NONE,
				&desc,
				D3D12_RESOURCE_STATE_COPY_DEST,
				nullptr,
				IID_PPV_ARGS(&outResource)));
		}

		bool CompileSpriteShader(
			const char* entryPoint,
			const char* target,
			Microsoft::WRL::ComPtr<ID3DBlob>& outBlob)
		{
			UINT compileFlags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
#ifdef _DEBUG
			compileFlags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
			Microsoft::WRL::ComPtr<ID3DBlob> errorBlob;
			const HRESULT hr = D3DCompile(
				Shaders::kSpriteHlslSource,
				sizeof(Shaders::kSpriteHlslSource) - 1,
				"Sprite.hlsl",
				nullptr,
				nullptr,
				entryPoint,
				target,
				compileFlags,
				0,
				&outBlob,
				&errorBlob);
			if (FAILED(hr))
			{
				if (nullptr != errorBlob && nullptr != errorBlob->GetBufferPointer())
				{
					OutputDebugStringA(static_cast<const char*>(errorBlob->GetBufferPointer()));
				}
				return false;
			}
			return true;
		}

		void AppendQuad(
			std::vector<SpriteVertex>& vertices,
			float left,
			float top,
			float right,
			float bottom,
			float u0,
			float v0,
			float u1,
			float v1,
			const float (&tint)[4])
		{
			const SpriteVertex topLeft{ { left, top }, { u0, v0 }, { tint[0], tint[1], tint[2], tint[3] } };
			const SpriteVertex topRight{ { right, top }, { u1, v0 }, { tint[0], tint[1], tint[2], tint[3] } };
			const SpriteVertex bottomRight{ { right, bottom }, { u1, v1 }, { tint[0], tint[1], tint[2], tint[3] } };
			const SpriteVertex bottomLeft{ { left, bottom }, { u0, v1 }, { tint[0], tint[1], tint[2], tint[3] } };
			vertices.push_back(topLeft);
			vertices.push_back(topRight);
			vertices.push_back(bottomRight);
			vertices.push_back(topLeft);
			vertices.push_back(bottomRight);
			vertices.push_back(bottomLeft);
		}
	} // namespace

	D3D12Renderer::D3D12Renderer()
		: _mSrvDescriptorSize(0),
		  _mReadbackCapacityBytes(0),
		  _mPendingReadbackWidth(0),
		  _mPendingReadbackHeight(0),
		  _mPendingReadbackRowPitch(0),
		  _mHasPendingReadback(false),
		  _mInitialized(false)
	{
	}

	D3D12Renderer::~D3D12Renderer()
	{
		shutdown();
	}

	bool D3D12Renderer::initialize(D3D12Device& device, D3D12FrameRing& frameRing)
	{
		shutdown();

		if (!device.isInitialized()
			|| !frameRing.isInitialized()
			|| nullptr == device.device()
			|| nullptr == device.commandQueue()
			|| 0 == frameRing.frameCount())
		{
			return false;
		}

		ID3D12Device* const pDevice = device.device();
		if (!createRootSignature(pDevice))
		{
			shutdown();
			return false;
		}

		if (!createPipelineState(pDevice))
		{
			shutdown();
			return false;
		}

		D3D12_DESCRIPTOR_HEAP_DESC srvHeapDesc{};
		srvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
		srvHeapDesc.NumDescriptors = MaxDescriptors;
		srvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
		srvHeapDesc.NodeMask = 0;
		if (FAILED(pDevice->CreateDescriptorHeap(&srvHeapDesc, IID_PPV_ARGS(&_mSrvHeap))))
		{
			shutdown();
			return false;
		}

		_mSrvDescriptorSize = static_cast<unsigned __int32>(
			pDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV));

		_mFreeDescriptorSlots.reserve(MaxDescriptors - 1);
		for (unsigned __int32 slot = MaxDescriptors - 1; slot > kFontAtlasDescriptorSlot; --slot)
		{
			_mFreeDescriptorSlots.push_back(slot);
		}

		if (!createFontAtlas(device, frameRing))
		{
			shutdown();
			return false;
		}

		const unsigned __int32 frameCount = frameRing.frameCount();
		_mPerFrameVertexBuffers.resize(frameCount);
		_mPendingFreeSlots.resize(frameCount);
		_mInitialized = true;
		return true;
	}

	bool D3D12Renderer::renderFrame(
		D3D12Device& device,
		D3D12FrameRing& frameRing,
		unsigned __int32 frameIndex,
		const std::vector<ImageCommand>& commands,
		const std::vector<DebugText2D>& debugTexts,
		bool captureReadback)
	{
		if (!_mInitialized
			|| !device.isInitialized()
			|| !frameRing.isInitialized()
			|| nullptr == device.device()
			|| nullptr == device.commandQueue()
			|| _mPerFrameVertexBuffers.size() <= static_cast<size_t>(frameIndex)
			|| 0 == device.width()
			|| 0 == device.height())
		{
			return false;
		}

		const unsigned __int32 backBufferIndex = device.currentBackBufferIndex();
		ID3D12Resource* const pBackBuffer = device.backBuffer(backBufferIndex);
		if (nullptr == pBackBuffer)
		{
			return false;
		}

		if (!frameRing.beginFrame(frameIndex))
		{
			return false;
		}

		const auto releaseSlots = [&](unsigned __int32 _INDEX)
		{
			std::vector<unsigned __int32>& slots = _mPendingFreeSlots[_INDEX];
			_mFreeDescriptorSlots.insert(_mFreeDescriptorSlots.end(), slots.begin(), slots.end());
			slots.clear();
		};
		// beginFrame also blocks reuse after a failed Signal until GPU idle is confirmed.
		releaseSlots(frameIndex);

		ID3D12GraphicsCommandList* const pCmdList = frameRing.commandList();
		if (nullptr == pCmdList)
		{
			frameRing.discardCurrentRecording();
			return false;
		}

		decltype(_mTextureCache) stagedUpdates;
		std::vector<unsigned __int32> allocatedSlots;
		std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> stagedUploadBuffers;
		std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> stagedNewTextures;
		std::vector<Microsoft::WRL::ComPtr<ID3D12Resource>> retiredTextures;
		std::vector<unsigned __int32> retiredSlots;
		std::unordered_set<TextureKey, TextureKeyHash> usedThisFrame;

		auto rollbackBeforeSubmit = [&]()
		{
			frameRing.discardCurrentRecording();
			for (unsigned __int32 _SLOT : allocatedSlots)
			{
				_mFreeDescriptorSlots.push_back(_SLOT);
			}
			allocatedSlots.clear();
		};

		ID3D12Device* const pDevice = device.device();
		std::vector<SpriteVertex> vertices;
		std::vector<DrawBatchItem> drawItems;
		drawItems.reserve(commands.size());
		const float whiteTint[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

		// A full heap can stall Present, so reclaim against actual fences even if the swapchain never rotates.
		const auto reclaimDescriptor = [&](const TextureKey& key)
		{
			const unsigned __int64 completed = frameRing.lastCompletedFence();
			if (UINT64_MAX == completed)
			{
				return false;
			}

			unsigned __int64 oldest = UINT64_MAX;
			unsigned __int32 pending = frameRing.frameCount();
			for (unsigned __int32 i = 0; i < frameRing.frameCount(); ++i)
			{
				if (_mPendingFreeSlots[i].empty())
				{
					continue;
				}
				const unsigned __int64 fence = frameRing.submittedFence(i);
				if (fence <= completed)
				{
					releaseSlots(i);
					return true;
				}
				if (fence < oldest)
				{
					oldest = fence;
					pending = i;
				}
			}

			// Staged textures have their own slots. Only cache hits are pinned by this recording.
			auto victim = _mTextureCache.end();
			for (auto it = _mTextureCache.begin(); it != _mTextureCache.end(); ++it)
			{
				if (usedThisFrame.contains(it->first))
				{
					continue;
				}
				const unsigned __int64 fence = it->second.lastUsedFence;
				if (it->first == key && fence <= completed)
				{
					victim = it;
					oldest = fence;
					break;
				}
				if (fence < oldest)
				{
					victim = it;
					oldest = fence;
				}
			}
			if (UINT64_MAX == oldest || (oldest > completed && !frameRing.waitForFenceValue(oldest)))
			{
				return false;
			}
			if (victim == _mTextureCache.end())
			{
				releaseSlots(pending);
			}
			else
			{
				_mFreeDescriptorSlots.push_back(victim->second.descriptorSlot);
				_mTextureCache.erase(victim);
			}
			return true;
		};

		// Phase A: Resolve/upload textures using transactional staging before entering the render target pass.
		const auto resolveTexture = [&](const Resource::Image& image, unsigned __int32& descriptorSlot)
		{
			const Resource::ImageInfo& info = image.getImageInfo();
			const unsigned __int32 texWidth = static_cast<unsigned __int32>(info.getWidth());
			const unsigned __int32 texHeight = static_cast<unsigned __int32>(info.getHeight());
			const TextureKey key{ image.getId(), 0 == image.getId() ? reinterpret_cast<std::uintptr_t>(&image) : 0 };
			const unsigned __int64 revision = image.getRevision();
			const auto matches = [&](const CachedTexture& _ENTRY)
			{
				return _ENTRY.revision == revision && _ENTRY.width == texWidth
					&& _ENTRY.height == texHeight && nullptr != _ENTRY.texture;
			};
			const auto stagedIt = stagedUpdates.find(key);
			if (stagedIt != stagedUpdates.end() && matches(stagedIt->second))
			{
				descriptorSlot = stagedIt->second.descriptorSlot;
				return true;
			}
			const auto cacheIt = _mTextureCache.find(key);
			if (stagedIt == stagedUpdates.end() && cacheIt != _mTextureCache.end() && matches(cacheIt->second))
			{
				descriptorSlot = cacheIt->second.descriptorSlot;
				usedThisFrame.insert(key);
				return true;
			}

			if (_mFreeDescriptorSlots.empty() && !reclaimDescriptor(key))
			{
				return false;
			}

			unsigned __int32 alignedRowPitch = 0;
			unsigned __int64 uploadBytes = 0;
			if (!ComputeTextureCopyLayout(texWidth, texHeight, alignedRowPitch, uploadBytes))
			{
				return false;
			}

			Microsoft::WRL::ComPtr<ID3D12Resource> newTexture;
			Microsoft::WRL::ComPtr<ID3D12Resource> uploadBuffer;
			if (!CreateTexture2DResource(pDevice, texWidth, texHeight, newTexture)
				|| !CreateBufferResource(
					pDevice,
					D3D12_HEAP_TYPE_UPLOAD,
					uploadBytes,
					D3D12_RESOURCE_STATE_GENERIC_READ,
					uploadBuffer))
			{
				return false;
			}

			void* pMapped = nullptr;
			const D3D12_RANGE emptyReadRange{ 0, 0 };
			if (FAILED(uploadBuffer->Map(0, &emptyReadRange, &pMapped)) || nullptr == pMapped)
			{
				return false;
			}

			const std::vector<Resource::RGBAInfo>& pixels = image.getImage();
			unsigned __int8* const pDstBase = static_cast<unsigned __int8*>(pMapped);
			for (unsigned __int32 y = 0; y < texHeight; ++y)
			{
				unsigned __int8* const pDstRow = pDstBase + static_cast<size_t>(y) * static_cast<size_t>(alignedRowPitch);
				const size_t srcRowOffset = static_cast<size_t>(y) * static_cast<size_t>(texWidth);
				for (unsigned __int32 x = 0; x < texWidth; ++x)
				{
					// RGBAInfo has virtual methods, so copy channels explicitly rather than memcpy.
					const Resource::RGBAInfo& px = pixels[srcRowOffset + static_cast<size_t>(x)];
					const size_t dstOffset = static_cast<size_t>(x) * 4u;
					pDstRow[dstOffset + 0] = px.r;
					pDstRow[dstOffset + 1] = px.g;
					pDstRow[dstOffset + 2] = px.b;
					pDstRow[dstOffset + 3] = px.a;
				}
			}
			uploadBuffer->Unmap(0, nullptr);

			const unsigned __int32 newSlot = _mFreeDescriptorSlots.back();
			_mFreeDescriptorSlots.pop_back();
			allocatedSlots.push_back(newSlot);
			stagedUploadBuffers.push_back(uploadBuffer);
			stagedNewTextures.push_back(newTexture);

			if (stagedIt != stagedUpdates.end())
			{
				retiredTextures.push_back(stagedIt->second.texture);
				retiredSlots.push_back(stagedIt->second.descriptorSlot);
			}

			D3D12_TEXTURE_COPY_LOCATION dstLoc{};
			dstLoc.pResource = newTexture.Get();
			dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
			dstLoc.SubresourceIndex = 0;

			D3D12_TEXTURE_COPY_LOCATION srcLoc{};
			srcLoc.pResource = uploadBuffer.Get();
			srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
			srcLoc.PlacedFootprint.Offset = 0;
			srcLoc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			srcLoc.PlacedFootprint.Footprint.Width = texWidth;
			srcLoc.PlacedFootprint.Footprint.Height = texHeight;
			srcLoc.PlacedFootprint.Footprint.Depth = 1;
			srcLoc.PlacedFootprint.Footprint.RowPitch = alignedRowPitch;

			pCmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
			const D3D12_RESOURCE_BARRIER toSrvBarrier = MakeTransitionBarrier(
				newTexture.Get(),
				D3D12_RESOURCE_STATE_COPY_DEST,
				D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
			pCmdList->ResourceBarrier(1, &toSrvBarrier);

			createTextureSrv(pDevice, newTexture.Get(), newSlot);

			CachedTexture cachedEntry{};
			cachedEntry.revision = revision;
			cachedEntry.width = texWidth;
			cachedEntry.height = texHeight;
			cachedEntry.descriptorSlot = newSlot;
			cachedEntry.texture = newTexture;
			stagedUpdates[key] = cachedEntry;
			descriptorSlot = newSlot;
			return true;
		};

		// The context validates both borrowed images before handing off the batch.
		for (const ImageCommand& _COMMAND : commands)
		{
			const CrossfadeCommand* pair = std::get_if<CrossfadeCommand>(&_COMMAND);
			const RenderCommand2D* single = std::get_if<RenderCommand2D>(&_COMMAND);
			const Resource::Image& first = pair ? *pair->effect.first : *single->image;
			const RECT& destination = pair ? pair->destination : single->destination;
			const ScaleMode mode = pair ? ScaleMode::Fixed : single->scaleMode;
			DrawBatchItem item{};
			if (!resolveTexture(first, item.descriptorSlot)
				|| (pair && !resolveTexture(*pair->effect.second, item.secondSlot)))
			{
				rollbackBeforeSubmit();
				return false;
			}
			if (pair)
			{
				item.progress = static_cast<float>(pair->effect.progress);
			}
			const __int32 texWidth = first.getImageInfo().getWidth();
			const __int32 texHeight = first.getImageInfo().getHeight();
			if (vertices.size() > static_cast<size_t>((std::numeric_limits<unsigned __int32>::max)() - 6u))
			{
				rollbackBeforeSubmit();
				return false;
			}

			const float left = static_cast<float>(destination.left);
			const float top = static_cast<float>(destination.top);
			float right = 0.0f;
			float bottom = 0.0f;
			float u1 = 1.0f;
			float v1 = 1.0f;
			unsigned __int32 samplerMode = 0;

			switch (mode)
			{
			case ScaleMode::Fixed:
				right = left + static_cast<float>(texWidth);
				bottom = top + static_cast<float>(texHeight);
				u1 = 1.0f;
				v1 = 1.0f;
				samplerMode = 0;
				break;
			case ScaleMode::Repeat:
				right = static_cast<float>(destination.right);
				bottom = static_cast<float>(destination.bottom);
				u1 = (right - left) / static_cast<float>(texWidth);
				v1 = (bottom - top) / static_cast<float>(texHeight);
				samplerMode = 0;
				break;
			case ScaleMode::Stretch:
				right = static_cast<float>(destination.right);
				bottom = static_cast<float>(destination.bottom);
				u1 = 1.0f;
				v1 = 1.0f;
				samplerMode = 1;
				break;
			default:
				continue;
			}

			const unsigned __int32 vertexOffset = static_cast<unsigned __int32>(vertices.size());
			AppendQuad(vertices, left, top, right, bottom, 0.0f, 0.0f, u1, v1, whiteTint);

			item.vertexOffset = vertexOffset;
			item.samplerMode = samplerMode;
			drawItems.push_back(item);
		}

		// Phase B: Batch debug text quads (2x scale = 16x16 px) and upload the per-frame vertex buffer.
		const unsigned __int32 debugTextStartVertex = static_cast<unsigned __int32>(vertices.size());
		for (const DebugText2D& _ENTRY : debugTexts)
		{
			const float startX = static_cast<float>(_ENTRY.x);
			float cursorX = startX;
			float cursorY = static_cast<float>(_ENTRY.y);
			for (wchar_t _CH : _ENTRY.text)
			{
				if (L'\r' == _CH)
				{
					continue;
				}
				if (L'\n' == _CH)
				{
					cursorX = startX;
					cursorY += kDebugGlyphScreenSize;
					continue;
				}

				if (vertices.size() > static_cast<size_t>((std::numeric_limits<unsigned __int32>::max)() - 6u))
				{
					rollbackBeforeSubmit();
					return false;
				}

				const unsigned __int32 codePoint = static_cast<unsigned __int32>(_CH);
				const unsigned __int32 glyphIndex = (0x20u <= codePoint && 0x7Eu >= codePoint)
					? (codePoint - 0x20u)
					: kFallbackGlyphIndex;
				const unsigned __int32 col = glyphIndex % kFontAtlasCols;
				const unsigned __int32 row = glyphIndex / kFontAtlasCols;
				const float u0 = static_cast<float>(col) / static_cast<float>(kFontAtlasCols);
				const float v0 = static_cast<float>(row) / static_cast<float>(kFontAtlasRows);
				const float u1 = static_cast<float>(col + 1) / static_cast<float>(kFontAtlasCols);
				const float v1 = static_cast<float>(row + 1) / static_cast<float>(kFontAtlasRows);
				AppendQuad(
					vertices,
					cursorX,
					cursorY,
					cursorX + kDebugGlyphScreenSize,
					cursorY + kDebugGlyphScreenSize,
					u0,
					v0,
					u1,
					v1,
					whiteTint);
				cursorX += kDebugGlyphScreenSize;
			}
		}

		const unsigned __int32 debugTextVertexCount = static_cast<unsigned __int32>(vertices.size()) - debugTextStartVertex;
		const unsigned __int64 requiredVertexBytes = static_cast<unsigned __int64>(vertices.size())
			* static_cast<unsigned __int64>(sizeof(SpriteVertex));

		if (!vertices.empty())
		{
			if (requiredVertexBytes > static_cast<unsigned __int64>((std::numeric_limits<UINT>::max)())
				|| requiredVertexBytes > static_cast<unsigned __int64>((std::numeric_limits<size_t>::max)()))
			{
				rollbackBeforeSubmit();
				return false;
			}

			FrameVertexBuffer& frameVb = _mPerFrameVertexBuffers[frameIndex];
			if (nullptr == frameVb.resource || frameVb.capacityBytes < requiredVertexBytes)
			{
				unsigned __int64 newCapacity = (0 == frameVb.capacityBytes) ? kInitialVertexBufferBytes : frameVb.capacityBytes;
				while (newCapacity < requiredVertexBytes)
				{
					if (newCapacity > (std::numeric_limits<unsigned __int64>::max)() / 2)
					{
						newCapacity = requiredVertexBytes;
						break;
					}
					newCapacity *= 2;
				}

				Microsoft::WRL::ComPtr<ID3D12Resource> newVb;
				if (!CreateBufferResource(
					pDevice,
					D3D12_HEAP_TYPE_UPLOAD,
					newCapacity,
					D3D12_RESOURCE_STATE_GENERIC_READ,
					newVb))
				{
					rollbackBeforeSubmit();
					return false;
				}

				if (nullptr != frameVb.resource)
				{
					frameRing.deferRelease(frameIndex, frameVb.resource);
				}
				frameVb.resource = newVb;
				frameVb.capacityBytes = newCapacity;
			}

			void* pMapped = nullptr;
			const D3D12_RANGE emptyReadRange{ 0, 0 };
			if (FAILED(frameVb.resource->Map(0, &emptyReadRange, &pMapped)) || nullptr == pMapped)
			{
				rollbackBeforeSubmit();
				return false;
			}
			std::memcpy(pMapped, vertices.data(), static_cast<size_t>(requiredVertexBytes));
			frameVb.resource->Unmap(0, nullptr);
		}

		// Phase C: Render pass targeting the current swapchain backbuffer.
		const D3D12_RESOURCE_BARRIER toRtBarrier = MakeTransitionBarrier(
			pBackBuffer,
			D3D12_RESOURCE_STATE_PRESENT,
			D3D12_RESOURCE_STATE_RENDER_TARGET);
		pCmdList->ResourceBarrier(1, &toRtBarrier);

		const D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = device.rtvHandle(backBufferIndex);
		pCmdList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);

		const float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		pCmdList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);

		const unsigned __int32 viewportWidth = device.width();
		const unsigned __int32 viewportHeight = device.height();
		D3D12_VIEWPORT viewport{};
		viewport.TopLeftX = 0.0f;
		viewport.TopLeftY = 0.0f;
		viewport.Width = static_cast<float>(viewportWidth);
		viewport.Height = static_cast<float>(viewportHeight);
		viewport.MinDepth = 0.0f;
		viewport.MaxDepth = 1.0f;
		pCmdList->RSSetViewports(1, &viewport);

		D3D12_RECT scissorRect{};
		scissorRect.left = 0;
		scissorRect.top = 0;
		scissorRect.right = static_cast<LONG>(viewportWidth);
		scissorRect.bottom = static_cast<LONG>(viewportHeight);
		pCmdList->RSSetScissorRects(1, &scissorRect);

		pCmdList->SetGraphicsRootSignature(_mRootSignature.Get());
		pCmdList->SetPipelineState(_mPipelineState.Get());

		ID3D12DescriptorHeap* const descriptorHeaps[] = { _mSrvHeap.Get() };
		pCmdList->SetDescriptorHeaps(1, descriptorHeaps);
		pCmdList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		if (!vertices.empty())
		{
			D3D12_VERTEX_BUFFER_VIEW vbView{};
			vbView.BufferLocation = _mPerFrameVertexBuffers[frameIndex].resource->GetGPUVirtualAddress();
			vbView.SizeInBytes = static_cast<UINT>(requiredVertexBytes);
			vbView.StrideInBytes = static_cast<UINT>(sizeof(SpriteVertex));
			pCmdList->IASetVertexBuffers(0, 1, &vbView);

			bool crossfadeActive = false;
			for (const DrawBatchItem& _ITEM : drawItems)
			{
				const bool crossfade = 0 != _ITEM.secondSlot;
				if (crossfade != crossfadeActive)
				{
					pCmdList->SetPipelineState(crossfade ? _mCrossfadePipeline.Get() : _mPipelineState.Get());
					crossfadeActive = crossfade;
				}
				if (crossfade)
				{
					pCmdList->SetGraphicsRootDescriptorTable(2, srvGpuHandle(_ITEM.secondSlot));
				}
				SpriteRootConstants constants{};
				constants.viewportWidth = static_cast<float>(viewportWidth);
				constants.viewportHeight = static_cast<float>(viewportHeight);
				constants.samplerMode = _ITEM.samplerMode;
				constants.progress = _ITEM.progress;
				pCmdList->SetGraphicsRoot32BitConstants(0, 4, &constants, 0);
				pCmdList->SetGraphicsRootDescriptorTable(1, srvGpuHandle(_ITEM.descriptorSlot));
				pCmdList->DrawInstanced(6, 1, _ITEM.vertexOffset, 0);
			}

			if (0 < debugTextVertexCount)
			{
				if (crossfadeActive)
				{
					pCmdList->SetPipelineState(_mPipelineState.Get());
				}
				SpriteRootConstants constants{};
				constants.viewportWidth = static_cast<float>(viewportWidth);
				constants.viewportHeight = static_cast<float>(viewportHeight);
				constants.samplerMode = 0;
				pCmdList->SetGraphicsRoot32BitConstants(0, 4, &constants, 0);
				pCmdList->SetGraphicsRootDescriptorTable(1, srvGpuHandle(kFontAtlasDescriptorSlot));
				pCmdList->DrawInstanced(debugTextVertexCount, 1, debugTextStartVertex, 0);
			}
		}

		// Phase D: Optional backbuffer readback and transition back to PRESENT.
		unsigned __int32 readbackRowPitch = 0;
		auto prepareReadback = [&]()
		{
			discardReadback();
			unsigned __int64 readbackBytes = 0;
			if (!ComputeTextureCopyLayout(viewportWidth, viewportHeight, readbackRowPitch, readbackBytes))
			{
				return false;
			}

			if (nullptr == _mReadbackBuffer || _mReadbackCapacityBytes < readbackBytes)
			{
				Microsoft::WRL::ComPtr<ID3D12Resource> newReadback;
				if (!CreateBufferResource(
					pDevice,
					D3D12_HEAP_TYPE_READBACK,
					readbackBytes,
					D3D12_RESOURCE_STATE_COPY_DEST,
					newReadback))
				{
					return false;
				}

				if (nullptr != _mReadbackBuffer)
				{
					frameRing.deferRelease(frameIndex, _mReadbackBuffer);
				}
				_mReadbackBuffer = newReadback;
				_mReadbackCapacityBytes = readbackBytes;
			}

			return true;
		};

		// A capture allocation failure still permits a normal render-target to present transition.
		const bool readbackRecorded = captureReadback && prepareReadback();
		if (readbackRecorded)
		{
			const D3D12_RESOURCE_BARRIER toCopySourceBarrier = MakeTransitionBarrier(
				pBackBuffer,
				D3D12_RESOURCE_STATE_RENDER_TARGET,
				D3D12_RESOURCE_STATE_COPY_SOURCE);
			pCmdList->ResourceBarrier(1, &toCopySourceBarrier);

			D3D12_TEXTURE_COPY_LOCATION srcLoc{};
			srcLoc.pResource = pBackBuffer;
			srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
			srcLoc.SubresourceIndex = 0;

			D3D12_TEXTURE_COPY_LOCATION dstLoc{};
			dstLoc.pResource = _mReadbackBuffer.Get();
			dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
			dstLoc.PlacedFootprint.Offset = 0;
			dstLoc.PlacedFootprint.Footprint.Format = D3D12Device::BackBufferFormat;
			dstLoc.PlacedFootprint.Footprint.Width = viewportWidth;
			dstLoc.PlacedFootprint.Footprint.Height = viewportHeight;
			dstLoc.PlacedFootprint.Footprint.Depth = 1;
			dstLoc.PlacedFootprint.Footprint.RowPitch = readbackRowPitch;

			pCmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);

			const D3D12_RESOURCE_BARRIER toPresentBarrier = MakeTransitionBarrier(
				pBackBuffer,
				D3D12_RESOURCE_STATE_COPY_SOURCE,
				D3D12_RESOURCE_STATE_PRESENT);
			pCmdList->ResourceBarrier(1, &toPresentBarrier);
		}
		else
		{
			const D3D12_RESOURCE_BARRIER toPresentBarrier = MakeTransitionBarrier(
				pBackBuffer,
				D3D12_RESOURCE_STATE_RENDER_TARGET,
				D3D12_RESOURCE_STATE_PRESENT);
			pCmdList->ResourceBarrier(1, &toPresentBarrier);
		}

		// Finish eviction before identifying old versions. Grow the lists while rollback is still safe.
		try
		{
			for (const auto& [id, entry] : stagedUpdates)
			{
				const auto cached = _mTextureCache.find(id);
				if (_mTextureCache.end() != cached)
				{
					retiredTextures.push_back(cached->second.texture);
					retiredSlots.push_back(cached->second.descriptorSlot);
				}
			}
		}
		catch (const std::bad_alloc&)
		{
			rollbackBeforeSubmit();
			return false;
		}

		if (!frameRing.submitAndSignal(device.commandQueue(), frameIndex))
		{
			// submitAndSignal() may have failed after ExecuteCommandLists(), so keep new resources and slots alive.
			for (Microsoft::WRL::ComPtr<ID3D12Resource>& _UPLOAD : stagedUploadBuffers)
			{
				frameRing.deferRelease(frameIndex, _UPLOAD);
			}
			for (Microsoft::WRL::ComPtr<ID3D12Resource>& _TEX : stagedNewTextures)
			{
				frameRing.deferRelease(frameIndex, _TEX);
			}
			for (unsigned __int32 _SLOT : allocatedSlots)
			{
				_mPendingFreeSlots[frameIndex].push_back(_SLOT);
			}
			return false;
		}

		// Commit transactional Phase A state only after submission and fence signal succeed.
		_mImageUploadCount += stagedUploadBuffers.size();
		const unsigned __int64 submitted = frameRing.submittedFence(frameIndex);
		for (const TextureKey& _KEY : usedThisFrame)
		{
			_mTextureCache.at(_KEY).lastUsedFence = submitted;
		}
		for (auto& [id, entry] : stagedUpdates)
		{
			entry.lastUsedFence = submitted;
			_mTextureCache[id] = entry;
		}
		for (Microsoft::WRL::ComPtr<ID3D12Resource>& _UPLOAD : stagedUploadBuffers)
		{
			frameRing.deferRelease(frameIndex, _UPLOAD);
		}
		for (Microsoft::WRL::ComPtr<ID3D12Resource>& _TEX : retiredTextures)
		{
			frameRing.deferRelease(frameIndex, _TEX);
		}
		for (unsigned __int32 _SLOT : retiredSlots)
		{
			_mPendingFreeSlots[frameIndex].push_back(_SLOT);
		}

		if (readbackRecorded)
		{
			_mHasPendingReadback = true;
			_mPendingReadbackWidth = viewportWidth;
			_mPendingReadbackHeight = viewportHeight;
			_mPendingReadbackRowPitch = readbackRowPitch;
		}

		return true;
	}

	bool D3D12Renderer::consumeReadback(D3D12Device& device, D3D12FrameRing& frameRing, ReadbackImage& outImage)
	{
		if (!_mHasPendingReadback
			|| nullptr == _mReadbackBuffer
			|| !device.isInitialized()
			|| !frameRing.isInitialized()
			|| nullptr == device.commandQueue())
		{
			return false;
		}

		if (!frameRing.waitForGpuIdle(device.commandQueue()))
		{
			_mHasPendingReadback = false;
			return false;
		}

		const unsigned __int64 totalMappedBytes = static_cast<unsigned __int64>(_mPendingReadbackRowPitch)
			* static_cast<unsigned __int64>(_mPendingReadbackHeight);
		const unsigned __int64 pixelBytes = static_cast<unsigned __int64>(_mPendingReadbackWidth)
			* static_cast<unsigned __int64>(_mPendingReadbackHeight) * 4u;
		if (totalMappedBytes > _mReadbackCapacityBytes
			|| totalMappedBytes > static_cast<unsigned __int64>((std::numeric_limits<SIZE_T>::max)())
			|| pixelBytes > outImage.rgbaPixels.max_size())
		{
			_mHasPendingReadback = false;
			return false;
		}

		// Allocate output storage before Map() so allocation failure cannot leave the readback buffer mapped.
		outImage.width = _mPendingReadbackWidth;
		outImage.height = _mPendingReadbackHeight;
		try
		{
			outImage.rgbaPixels.resize(static_cast<size_t>(pixelBytes));
		}
		catch (const std::bad_alloc&)
		{
			discardReadback();
			return false;
		}

		void* pMapped = nullptr;
		const D3D12_RANGE readRange{ 0, static_cast<SIZE_T>(totalMappedBytes) };
		if (FAILED(_mReadbackBuffer->Map(0, &readRange, &pMapped)) || nullptr == pMapped)
		{
			_mHasPendingReadback = false;
			return false;
		}

		const unsigned __int8* const pSrcBase = static_cast<const unsigned __int8*>(pMapped);
		unsigned __int8* const pDstBase = outImage.rgbaPixels.data();
		const unsigned __int32 width = _mPendingReadbackWidth;
		for (unsigned __int32 y = 0; y < _mPendingReadbackHeight; ++y)
		{
			const unsigned __int8* const pSrcRow = pSrcBase + static_cast<size_t>(y) * static_cast<size_t>(_mPendingReadbackRowPitch);
			unsigned __int8* const pDstRow = pDstBase + static_cast<size_t>(y) * width * 4u;
			for (unsigned __int32 x = 0; x < width; ++x)
			{
				const size_t offset = static_cast<size_t>(x) * 4u;
				// Swap red and blue in one packed pixel without assuming aligned or typed storage.
				unsigned __int32 bgra;
				std::memcpy(&bgra, pSrcRow + offset, sizeof(bgra));
				const unsigned __int32 rgba = (bgra & 0xff00ff00u)
					| ((bgra & 0x00ff0000u) >> 16) | ((bgra & 0x000000ffu) << 16);
				std::memcpy(pDstRow + offset, &rgba, sizeof(rgba));
			}
		}

		const D3D12_RANGE emptyWriteRange{ 0, 0 };
		_mReadbackBuffer->Unmap(0, &emptyWriteRange);
		_mHasPendingReadback = false;
		return true;
	}

	void D3D12Renderer::discardReadback() noexcept
	{
		_mHasPendingReadback = false;
		_mPendingReadbackWidth = 0;
		_mPendingReadbackHeight = 0;
		_mPendingReadbackRowPitch = 0;
	}

	bool D3D12Renderer::hasPendingReadback() const
	{
		return _mHasPendingReadback;
	}

	bool D3D12Renderer::isInitialized() const
	{
		return _mInitialized;
	}

	void D3D12Renderer::shutdown()
	{
		_mTextureCache.clear();
		_mImageUploadCount = 0;
		_mFreeDescriptorSlots.clear();
		_mPendingFreeSlots.clear();
		_mPerFrameVertexBuffers.clear();
		_mReadbackBuffer.Reset();
		_mFontAtlasTexture.Reset();
		_mSrvHeap.Reset();
		_mCrossfadePipeline.Reset();
		_mPipelineState.Reset();
		_mRootSignature.Reset();
		_mSrvDescriptorSize = 0;
		_mReadbackCapacityBytes = 0;
		discardReadback();
		_mInitialized = false;
	}

	bool D3D12Renderer::createRootSignature(ID3D12Device* device)
	{
		D3D12_DESCRIPTOR_RANGE srvRange{};
		srvRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
		srvRange.NumDescriptors = 1;
		srvRange.BaseShaderRegister = 0;
		srvRange.RegisterSpace = 0;
		srvRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

		D3D12_ROOT_PARAMETER rootParams[3]{};
		rootParams[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
		rootParams[0].Constants.ShaderRegister = 0;
		rootParams[0].Constants.RegisterSpace = 0;
		rootParams[0].Constants.Num32BitValues = 4;
		rootParams[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

		rootParams[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
		rootParams[1].DescriptorTable.NumDescriptorRanges = 1;
		rootParams[1].DescriptorTable.pDescriptorRanges = &srvRange;
		rootParams[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

		// Cached textures need not occupy adjacent heap slots.
		D3D12_DESCRIPTOR_RANGE secondRange = srvRange;
		secondRange.BaseShaderRegister = 1;
		rootParams[2] = rootParams[1];
		rootParams[2].DescriptorTable.pDescriptorRanges = &secondRange;

		D3D12_STATIC_SAMPLER_DESC staticSamplers[2]{};
		staticSamplers[0].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
		staticSamplers[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		staticSamplers[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		staticSamplers[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
		staticSamplers[0].MipLODBias = 0.0f;
		staticSamplers[0].MaxAnisotropy = 0;
		staticSamplers[0].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
		staticSamplers[0].BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
		staticSamplers[0].MinLOD = 0.0f;
		staticSamplers[0].MaxLOD = D3D12_FLOAT32_MAX;
		staticSamplers[0].ShaderRegister = 0;
		staticSamplers[0].RegisterSpace = 0;
		staticSamplers[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

		staticSamplers[1].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
		staticSamplers[1].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
		staticSamplers[1].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
		staticSamplers[1].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
		staticSamplers[1].MipLODBias = 0.0f;
		staticSamplers[1].MaxAnisotropy = 0;
		staticSamplers[1].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
		staticSamplers[1].BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
		staticSamplers[1].MinLOD = 0.0f;
		staticSamplers[1].MaxLOD = D3D12_FLOAT32_MAX;
		staticSamplers[1].ShaderRegister = 1;
		staticSamplers[1].RegisterSpace = 0;
		staticSamplers[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

		D3D12_ROOT_SIGNATURE_DESC rootSigDesc{};
		rootSigDesc.NumParameters = 3;
		rootSigDesc.pParameters = rootParams;
		rootSigDesc.NumStaticSamplers = 2;
		rootSigDesc.pStaticSamplers = staticSamplers;
		rootSigDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

		Microsoft::WRL::ComPtr<ID3DBlob> serializedBlob;
		Microsoft::WRL::ComPtr<ID3DBlob> errorBlob;
		if (FAILED(D3D12SerializeRootSignature(
			&rootSigDesc,
			D3D_ROOT_SIGNATURE_VERSION_1,
			&serializedBlob,
			&errorBlob)))
		{
			if (nullptr != errorBlob && nullptr != errorBlob->GetBufferPointer())
			{
				OutputDebugStringA(static_cast<const char*>(errorBlob->GetBufferPointer()));
			}
			return false;
		}

		return SUCCEEDED(device->CreateRootSignature(
			0,
			serializedBlob->GetBufferPointer(),
			serializedBlob->GetBufferSize(),
			IID_PPV_ARGS(&_mRootSignature)));
	}

	bool D3D12Renderer::createPipelineState(ID3D12Device* device)
	{
		Microsoft::WRL::ComPtr<ID3DBlob> vsBlob;
		Microsoft::WRL::ComPtr<ID3DBlob> psBlob;
		if (!CompileSpriteShader("VSMain", "vs_5_0", vsBlob)
			|| !CompileSpriteShader("PSMain", "ps_5_0", psBlob))
		{
			return false;
		}

		const D3D12_INPUT_ELEMENT_DESC inputLayout[] = {
			{ "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SpriteVertex, posPx)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, static_cast<UINT>(offsetof(SpriteVertex, uv)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(SpriteVertex, tint)), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
		};

		D3D12_BLEND_DESC blendDesc{};
		blendDesc.AlphaToCoverageEnable = FALSE;
		blendDesc.IndependentBlendEnable = FALSE;
		blendDesc.RenderTarget[0].BlendEnable = TRUE;
		blendDesc.RenderTarget[0].LogicOpEnable = FALSE;
		blendDesc.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
		blendDesc.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
		blendDesc.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
		blendDesc.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
		blendDesc.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
		blendDesc.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
		blendDesc.RenderTarget[0].LogicOp = D3D12_LOGIC_OP_NOOP;
		blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

		D3D12_RASTERIZER_DESC rasterizerDesc{};
		rasterizerDesc.FillMode = D3D12_FILL_MODE_SOLID;
		rasterizerDesc.CullMode = D3D12_CULL_MODE_NONE;
		rasterizerDesc.FrontCounterClockwise = FALSE;
		rasterizerDesc.DepthBias = D3D12_DEFAULT_DEPTH_BIAS;
		rasterizerDesc.DepthBiasClamp = D3D12_DEFAULT_DEPTH_BIAS_CLAMP;
		rasterizerDesc.SlopeScaledDepthBias = D3D12_DEFAULT_SLOPE_SCALED_DEPTH_BIAS;
		rasterizerDesc.DepthClipEnable = TRUE;
		rasterizerDesc.MultisampleEnable = FALSE;
		rasterizerDesc.AntialiasedLineEnable = FALSE;
		rasterizerDesc.ForcedSampleCount = 0;
		rasterizerDesc.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;

		D3D12_DEPTH_STENCIL_DESC depthStencilDesc{};
		depthStencilDesc.DepthEnable = FALSE;
		depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
		depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
		depthStencilDesc.StencilEnable = FALSE;

		D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
		psoDesc.pRootSignature = _mRootSignature.Get();
		psoDesc.VS.pShaderBytecode = vsBlob->GetBufferPointer();
		psoDesc.VS.BytecodeLength = vsBlob->GetBufferSize();
		psoDesc.PS.pShaderBytecode = psBlob->GetBufferPointer();
		psoDesc.PS.BytecodeLength = psBlob->GetBufferSize();
		psoDesc.BlendState = blendDesc;
		psoDesc.SampleMask = UINT_MAX;
		psoDesc.RasterizerState = rasterizerDesc;
		psoDesc.DepthStencilState = depthStencilDesc;
		psoDesc.InputLayout.pInputElementDescs = inputLayout;
		psoDesc.InputLayout.NumElements = 3;
		psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
		psoDesc.NumRenderTargets = 1;
		psoDesc.RTVFormats[0] = D3D12Device::BackBufferFormat;
		psoDesc.SampleDesc.Count = 1;
		psoDesc.SampleDesc.Quality = 0;

		if (FAILED(device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&_mPipelineState))))
		{
			return false;
		}

		Microsoft::WRL::ComPtr<ID3DBlob> crossfadeBlob;
		if (!CompileSpriteShader("PSCrossfade", "ps_5_0", crossfadeBlob))
		{
			return false;
		}
		psoDesc.PS = { crossfadeBlob->GetBufferPointer(), crossfadeBlob->GetBufferSize() };
		psoDesc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
		return SUCCEEDED(device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&_mCrossfadePipeline)));
	}

	bool D3D12Renderer::createFontAtlas(D3D12Device& device, D3D12FrameRing& frameRing)
	{
		unsigned __int32 alignedRowPitch = 0;
		unsigned __int64 uploadBytes = 0;
		if (!ComputeTextureCopyLayout(kFontAtlasWidth, kFontAtlasHeight, alignedRowPitch, uploadBytes))
		{
			return false;
		}

		ID3D12Device* const pDevice = device.device();
		Microsoft::WRL::ComPtr<ID3D12Resource> uploadBuffer;
		if (!CreateTexture2DResource(pDevice, kFontAtlasWidth, kFontAtlasHeight, _mFontAtlasTexture)
			|| !CreateBufferResource(
				pDevice,
				D3D12_HEAP_TYPE_UPLOAD,
				uploadBytes,
				D3D12_RESOURCE_STATE_GENERIC_READ,
				uploadBuffer))
		{
			return false;
		}

		void* pMapped = nullptr;
		const D3D12_RANGE emptyReadRange{ 0, 0 };
		if (FAILED(uploadBuffer->Map(0, &emptyReadRange, &pMapped)) || nullptr == pMapped)
		{
			return false;
		}

		std::memset(pMapped, 0, static_cast<size_t>(uploadBytes));
		unsigned __int8* const pDstBase = static_cast<unsigned __int8*>(pMapped);
		for (unsigned __int32 glyphIdx = 0; glyphIdx < kFontGlyphCount; ++glyphIdx)
		{
			const unsigned __int32 cellX = (glyphIdx % kFontAtlasCols) * kFontGlyphSize;
			const unsigned __int32 cellY = (glyphIdx / kFontAtlasCols) * kFontGlyphSize;
			const std::array<unsigned __int8, kFontGlyphSize>& glyphRows = kAsciiFont8x8[glyphIdx];
			for (unsigned __int32 gy = 0; gy < kFontGlyphSize; ++gy)
			{
				const unsigned __int8 bits = glyphRows[gy];
				unsigned __int8* const pDstRow = pDstBase + static_cast<size_t>(cellY + gy) * static_cast<size_t>(alignedRowPitch);
				for (unsigned __int32 gx = 0; gx < kFontGlyphSize; ++gx)
				{
					const unsigned __int8 mask = static_cast<unsigned __int8>(0x80u >> gx);
					if (0 != (bits & mask))
					{
						const size_t dstOffset = static_cast<size_t>(cellX + gx) * 4u;
						pDstRow[dstOffset + 0] = 0xFF;
						pDstRow[dstOffset + 1] = 0xFF;
						pDstRow[dstOffset + 2] = 0xFF;
						pDstRow[dstOffset + 3] = 0xFF;
					}
				}
			}
		}
		uploadBuffer->Unmap(0, nullptr);

		if (!frameRing.beginFrame(0))
		{
			return false;
		}

		ID3D12GraphicsCommandList* const pCmdList = frameRing.commandList();
		if (nullptr == pCmdList)
		{
			frameRing.discardCurrentRecording();
			return false;
		}

		D3D12_TEXTURE_COPY_LOCATION dstLoc{};
		dstLoc.pResource = _mFontAtlasTexture.Get();
		dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
		dstLoc.SubresourceIndex = 0;

		D3D12_TEXTURE_COPY_LOCATION srcLoc{};
		srcLoc.pResource = uploadBuffer.Get();
		srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
		srcLoc.PlacedFootprint.Offset = 0;
		srcLoc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		srcLoc.PlacedFootprint.Footprint.Width = kFontAtlasWidth;
		srcLoc.PlacedFootprint.Footprint.Height = kFontAtlasHeight;
		srcLoc.PlacedFootprint.Footprint.Depth = 1;
		srcLoc.PlacedFootprint.Footprint.RowPitch = alignedRowPitch;

		pCmdList->CopyTextureRegion(&dstLoc, 0, 0, 0, &srcLoc, nullptr);
		const D3D12_RESOURCE_BARRIER toSrvBarrier = MakeTransitionBarrier(
			_mFontAtlasTexture.Get(),
			D3D12_RESOURCE_STATE_COPY_DEST,
			D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
		pCmdList->ResourceBarrier(1, &toSrvBarrier);

		frameRing.deferRelease(0, uploadBuffer);
		if (!frameRing.submitAndSignal(device.commandQueue(), 0))
		{
			(void)frameRing.waitForGpuIdle(device.commandQueue());
			return false;
		}

		if (!frameRing.waitForGpuIdle(device.commandQueue()))
		{
			return false;
		}

		createTextureSrv(pDevice, _mFontAtlasTexture.Get(), kFontAtlasDescriptorSlot);
		return true;
	}

	void D3D12Renderer::createTextureSrv(ID3D12Device* device, ID3D12Resource* texture, unsigned __int32 descriptorSlot)
	{
		D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
		srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srvDesc.Texture2D.MostDetailedMip = 0;
		srvDesc.Texture2D.MipLevels = 1;
		srvDesc.Texture2D.PlaneSlice = 0;
		srvDesc.Texture2D.ResourceMinLODClamp = 0.0f;

		device->CreateShaderResourceView(texture, &srvDesc, srvCpuHandle(descriptorSlot));
	}

	D3D12_CPU_DESCRIPTOR_HANDLE D3D12Renderer::srvCpuHandle(unsigned __int32 _SLOT) const
	{
		D3D12_CPU_DESCRIPTOR_HANDLE handle{};
		if (nullptr == _mSrvHeap || MaxDescriptors <= _SLOT)
		{
			return handle;
		}
		handle = _mSrvHeap->GetCPUDescriptorHandleForHeapStart();
		handle.ptr += static_cast<SIZE_T>(_SLOT) * static_cast<SIZE_T>(_mSrvDescriptorSize);
		return handle;
	}

	D3D12_GPU_DESCRIPTOR_HANDLE D3D12Renderer::srvGpuHandle(unsigned __int32 _SLOT) const
	{
		D3D12_GPU_DESCRIPTOR_HANDLE handle{};
		if (nullptr == _mSrvHeap || MaxDescriptors <= _SLOT)
		{
			return handle;
		}
		handle = _mSrvHeap->GetGPUDescriptorHandleForHeapStart();
		handle.ptr += static_cast<UINT64>(_SLOT) * static_cast<UINT64>(_mSrvDescriptorSize);
		return handle;
	}
} // namespace Isatronia::Rendering
