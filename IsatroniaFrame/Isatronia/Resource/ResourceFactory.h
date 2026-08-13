//--------------------------------------------------------------------------------------
// File: ResourceFactory.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include "Resource.h"

namespace Isatronia::Resource {


	// Factory to Create Resource
	struct ResourceFactory {
		static ResourceFactory* mFactory;
	};

	ResourceFactory* ResourceFactory::mFactory = nullptr;
}
