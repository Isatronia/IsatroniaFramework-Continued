//--------------------------------------------------------------------------------------
// File: ScopedTempDir.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <Windows.h>

#include <atomic>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>

namespace Isatronia::TestSupport
{
	class ScopedTempDir
	{
	public:
		explicit ScopedTempDir(const std::string& label = "case")
		{
			static std::atomic<unsigned __int64> sCounter{ 0 };
			const unsigned __int32 pid = static_cast<unsigned __int32>(GetCurrentProcessId());
			const unsigned __int64 seq = sCounter.fetch_add(1, std::memory_order_relaxed);
			_mPath = std::filesystem::temp_directory_path()
				/ ("if_t_" + label + "_" + std::to_string(pid) + "_" + std::to_string(seq));
			std::error_code ec;
			std::filesystem::remove_all(_mPath, ec);
			ec.clear();
			std::filesystem::create_directories(_mPath, ec);
			if (ec)
			{
				throw std::runtime_error("Failed to create temp directory: " + _mPath.string());
			}
			return;
		}

		ScopedTempDir(const ScopedTempDir&) = delete;
		ScopedTempDir& operator=(const ScopedTempDir&) = delete;
		ScopedTempDir(ScopedTempDir&&) = delete;
		ScopedTempDir& operator=(ScopedTempDir&&) = delete;

		~ScopedTempDir()
		{
			if (!_mPath.empty())
			{
				std::error_code ec;
				std::filesystem::remove_all(_mPath, ec);
			}
			return;
		}

		const std::filesystem::path& path() const
		{
			return _mPath;
		}

	private:
		std::filesystem::path _mPath;
	};
} // namespace Isatronia::TestSupport
