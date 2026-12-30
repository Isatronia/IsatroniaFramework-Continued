//--------------------------------------------------------------------------------------
// File: Resource.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once
#include <iostream>
#include <Windows.h>
#include <string>
namespace Isatronia::Resource
{
	enum class ResourceType
	{
		none,
		string,
		image,
		sound,
		animation,
		mesh,
	};

	// Base Resource Class, it should be virtual
	class Resource
	{
	public:
		Resource() : mResourceID(0), mResourceName(1, '\0'), mResourceType(ResourceType::none)
		{
		}
		Resource(std::string resourceName)
		{
			mResourceID = 0;
			mResourceType = ResourceType::none;
			mResourceName = resourceName;
		};

		~Resource() = default;
		ResourceType getType() { return mResourceType; };
		const std::string& getResourceName() { return mResourceName; }
		virtual void setResourceType(ResourceType type) { mResourceType = type; };

		const size_t getId() const { return mResourceID; };
		const size_t getResourceId() { return mResourceID; };
		virtual void setId(size_t ResourceId) { mResourceID = ResourceId; };
		virtual void initialize() { mResourceID = 0; mResourceType = ResourceType::none; mResourceName = '\0'; }; 
		virtual void finalize() {};
	private:
		size_t mResourceID;
		std::string mResourceName;
		ResourceType mResourceType;
	};
}