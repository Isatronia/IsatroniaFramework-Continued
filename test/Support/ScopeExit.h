//--------------------------------------------------------------------------------------
// File: ScopeExit.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <functional>
#include <utility>

namespace Isatronia::TestSupport
{
	class ScopeExit
	{
	public:
		explicit ScopeExit(std::function<void()> cleanup)
			: _mCleanup(std::move(cleanup))
		{
			return;
		}

		ScopeExit(const ScopeExit&) = delete;
		ScopeExit& operator=(const ScopeExit&) = delete;
		ScopeExit(ScopeExit&&) = delete;
		ScopeExit& operator=(ScopeExit&&) = delete;

		~ScopeExit()
		{
			if (_mCleanup)
			{
				_mCleanup();
			}
			return;
		}

	private:
		std::function<void()> _mCleanup;
	};
} // namespace Isatronia::TestSupport
