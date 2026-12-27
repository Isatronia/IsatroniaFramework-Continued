//--------------------------------------------------------------------------------------
// File: SyntheticAseBuilder.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace Isatronia::TestSupport
{
	struct SyntheticAseTag
	{
		std::string name;
		__int16 fromFrame;
		__int16 toFrame;
	};

	template <typename TValue>
	inline void AppendLittleEndian(std::vector<unsigned char>& buffer, TValue value)
	{
		const unsigned char* bytes = reinterpret_cast<const unsigned char*>(&value);
		buffer.insert(buffer.end(), bytes, bytes + sizeof(TValue));
		return;
	}

	inline void WriteLittleEndian32(std::vector<unsigned char>& buffer, size_t offset, unsigned __int32 value)
	{
		buffer[offset + 0] = static_cast<unsigned char>(value & 0xFFU);
		buffer[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFFU);
		buffer[offset + 2] = static_cast<unsigned char>((value >> 16) & 0xFFU);
		buffer[offset + 3] = static_cast<unsigned char>((value >> 24) & 0xFFU);
		return;
	}

	inline void WriteLittleEndian16(std::vector<unsigned char>& buffer, size_t offset, unsigned __int16 value)
	{
		buffer[offset + 0] = static_cast<unsigned char>(value & 0xFFU);
		buffer[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFFU);
		return;
	}

	inline void AppendLayerChunk(std::vector<unsigned char>& data)
	{
		AppendLittleEndian<unsigned __int32>(data, 24U);
		AppendLittleEndian<unsigned __int16>(data, 0x2004U);
		AppendLittleEndian<unsigned __int16>(data, 0x0001U); // visible
		AppendLittleEndian<unsigned __int16>(data, 0U);      // normal layer type
		AppendLittleEndian<unsigned __int16>(data, 0U);      // child level
		AppendLittleEndian<unsigned __int16>(data, 0U);      // default width
		AppendLittleEndian<unsigned __int16>(data, 0U);      // default height
		AppendLittleEndian<unsigned __int16>(data, 0U);      // normal blend mode
		AppendLittleEndian<unsigned char>(data, 255U);       // opacity
		data.insert(data.end(), 3, 0U);
		AppendLittleEndian<unsigned __int16>(data, 0U);      // empty name
		return;
	}

	inline void AppendRawCelChunk(
		std::vector<unsigned char>& data,
		unsigned __int16 width,
		unsigned __int16 height,
		const std::vector<unsigned char>& rgbaBytes)
	{
		const unsigned __int32 chunkSize = static_cast<unsigned __int32>(26U + rgbaBytes.size());
		AppendLittleEndian<unsigned __int32>(data, chunkSize);
		AppendLittleEndian<unsigned __int16>(data, 0x2005U);
		AppendLittleEndian<unsigned __int16>(data, 0U);    // layer index
		AppendLittleEndian<__int16>(data, 0);              // x
		AppendLittleEndian<__int16>(data, 0);              // y
		AppendLittleEndian<unsigned char>(data, 255U);     // opacity
		AppendLittleEndian<unsigned char>(data, 0U);       // celType = raw
		AppendLittleEndian<unsigned char>(data, 0U);       // z-index
		data.insert(data.end(), 7, 0U);                    // reserved bytes skipped by AseLoader
		AppendLittleEndian<unsigned __int16>(data, width);
		AppendLittleEndian<unsigned __int16>(data, height);
		data.insert(data.end(), rgbaBytes.begin(), rgbaBytes.end());
		return;
	}

	inline void AppendTagsChunk(
		std::vector<unsigned char>& data,
		const std::vector<SyntheticAseTag>& tags)
	{
		const size_t chunkStart = data.size();
		AppendLittleEndian<unsigned __int32>(data, 0U); // patched below
		AppendLittleEndian<unsigned __int16>(data, 0x2018U);
		AppendLittleEndian<unsigned __int16>(data, static_cast<unsigned __int16>(tags.size()));
		data.insert(data.end(), 8, 0U); // reserved

		for (size_t idx = 0; idx < tags.size(); ++idx)
		{
			const SyntheticAseTag& tag = tags[idx];
			AppendLittleEndian<__int16>(data, tag.fromFrame);
			AppendLittleEndian<__int16>(data, tag.toFrame);
			AppendLittleEndian<unsigned char>(data, 0U); // loopDirection
			AppendLittleEndian<unsigned char>(data, 0U);
			data.insert(data.end(), 6, 0U);
			data.insert(data.end(), 4, 0U);
			AppendLittleEndian<unsigned char>(data, 0U);
			AppendLittleEndian<unsigned __int16>(data, static_cast<unsigned __int16>(tag.name.size()));
			data.insert(data.end(), tag.name.begin(), tag.name.end());
		}

		const unsigned __int32 chunkSize = static_cast<unsigned __int32>(data.size() - chunkStart);
		WriteLittleEndian32(data, chunkStart, chunkSize);
		return;
	}

	inline bool WriteMinimalAseFile(const std::filesystem::path& filePath, unsigned __int16 durationMs)
	{
		std::vector<unsigned char> data(128, 0);
		WriteLittleEndian16(data, 4, 0xA5E0U);
		WriteLittleEndian16(data, 6, 1U);
		WriteLittleEndian16(data, 8, 1U);
		WriteLittleEndian16(data, 10, 1U);
		WriteLittleEndian16(data, 12, 32U);

		const size_t frameStart = data.size();
		data.resize(frameStart + 16, 0);
		WriteLittleEndian16(data, frameStart + 4, 0xF1FAU);
		WriteLittleEndian16(data, frameStart + 6, 2U);
		WriteLittleEndian16(data, frameStart + 8, durationMs);

		AppendLayerChunk(data);
		const std::vector<unsigned char> pixel = { 255U, 128U, 64U, 255U };
		AppendRawCelChunk(data, 1U, 1U, pixel);

		WriteLittleEndian32(data, frameStart, static_cast<unsigned __int32>(data.size() - frameStart));
		WriteLittleEndian32(data, 0, static_cast<unsigned __int32>(data.size()));

		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if (!output)
		{
			return false;
		}
		output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
		return output.good();
	}

	inline bool WriteSyntheticCharaAseFile(const std::filesystem::path& filePath)
	{
		constexpr unsigned __int16 cWidth = 88U;
		constexpr unsigned __int16 cHeight = 110U;
		constexpr unsigned __int16 cFrameCount = 11U;
		constexpr unsigned __int16 cDurationMs = 100U;

		const std::vector<SyntheticAseTag> tags = {
			{ "idle", 0, 0 },
			{ "lRun", 2, 5 },
			{ "rRun", 8, 10 }
		};

		std::vector<unsigned char> data(128, 0);
		WriteLittleEndian16(data, 4, 0xA5E0U);
		WriteLittleEndian16(data, 6, cFrameCount);
		WriteLittleEndian16(data, 8, cWidth);
		WriteLittleEndian16(data, 10, cHeight);
		WriteLittleEndian16(data, 12, 32U);

		for (unsigned __int16 frameIdx = 0; frameIdx < cFrameCount; ++frameIdx)
		{
			const size_t frameStart = data.size();
			data.resize(frameStart + 16, 0);
			const unsigned __int16 chunkCount = (0 == frameIdx) ? 3U : 1U;
			WriteLittleEndian16(data, frameStart + 4, 0xF1FAU);
			WriteLittleEndian16(data, frameStart + 6, chunkCount);
			WriteLittleEndian16(data, frameStart + 8, cDurationMs);

			if (0 == frameIdx)
			{
				AppendLayerChunk(data);
				AppendTagsChunk(data, tags);
			}

			std::vector<unsigned char> rgba(static_cast<size_t>(cWidth) * cHeight * 4U, 0U);
			for (unsigned __int16 y = 0; y < cHeight; ++y)
			{
				for (unsigned __int16 x = 0; x < cWidth; ++x)
				{
					const size_t off = (static_cast<size_t>(y) * cWidth + x) * 4U;
					const bool isBody = (x >= 20U + (frameIdx % 4U) * 4U && x < 60U && y >= 20U && y < 90U);
					if (isBody)
					{
						rgba[off + 0] = static_cast<unsigned char>(40U + frameIdx * 15U);
						rgba[off + 1] = 80U;
						rgba[off + 2] = 200U;
						rgba[off + 3] = 255U;
					}
					else
					{
						// Transparent green key background (0, 255, 0, 255)
						rgba[off + 0] = 0U;
						rgba[off + 1] = 255U;
						rgba[off + 2] = 0U;
						rgba[off + 3] = 255U;
					}
				}
			}

			AppendRawCelChunk(data, cWidth, cHeight, rgba);
			WriteLittleEndian32(data, frameStart, static_cast<unsigned __int32>(data.size() - frameStart));
		}

		WriteLittleEndian32(data, 0, static_cast<unsigned __int32>(data.size()));
		std::ofstream output(filePath, std::ios::binary | std::ios::trunc);
		if (!output)
		{
			return false;
		}
		output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
		return output.good();
	}
} // namespace Isatronia::TestSupport
