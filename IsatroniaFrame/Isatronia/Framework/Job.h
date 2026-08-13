//--------------------------------------------------------------------------------------
// File: Job.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include <iostream>
#include <thread>
#include <concepts>
namespace Isatronia::Framework
{
	class Job
	{
	private:
		std::jthread* _job = nullptr;
	public:
		Job(std::jthread* thread);
	};

	template<std::invocable F>
	void AddJob(F func);
}