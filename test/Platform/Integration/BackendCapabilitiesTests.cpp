//--------------------------------------------------------------------------------------
// File: BackendCapabilitiesTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <iostream>

#include "Support/ScopeExit.h"
#include "Support/TestApps.h"

namespace
{
	namespace Rendering = Isatronia::Rendering;
	using Isatronia::TestSupport::IsDebugLayerClean;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::TestD3D12App;
	using Isatronia::TestSupport::TestDDApp;
	using Isatronia::TestSupport::WideToUtf8;
} // namespace

TEST(BackendCapabilities, D3D12CapabilitiesAndAdapterInfo)
{
	TestD3D12App d3d12App(GetModuleHandleW(nullptr), 160, 120);
	ScopeExit stopCleanup([&d3d12App]() { d3d12App.stopRendering(); });

	EXPECT_EQ(Rendering::BackendType::D3D12, d3d12App.backendType());
	EXPECT_TRUE(d3d12App.supports(Rendering::BackendCapability::HardwareAcceleration));
	EXPECT_TRUE(d3d12App.supports(Rendering::BackendCapability::AlphaBlending));
	EXPECT_TRUE(d3d12App.supports(Rendering::BackendCapability::ShaderSupport));
	EXPECT_TRUE(d3d12App.supports(Rendering::BackendCapability::D3D12Support));
	EXPECT_FALSE(d3d12App.supports(Rendering::BackendCapability::MSAA));
	EXPECT_FALSE(d3d12App.supports(Rendering::BackendCapability::FrameBufferFetch));

	d3d12App.initialize();
	const Rendering::D3D12AdapterInfo& info = d3d12App.adapterInfo();
	EXPECT_FALSE(info.description.empty());
	std::cout
		<< "D3D12_ADAPTER description=\"" << WideToUtf8(info.description)
		<< "\" isHardware=" << (info.isHardware ? "true" : "false")
		<< std::endl;
	EXPECT_TRUE(IsDebugLayerClean(d3d12App));
}

TEST(BackendCapabilities, DDrawCapabilities)
{
	TestDDApp ddApp(GetModuleHandleW(nullptr));
	EXPECT_EQ(Rendering::BackendType::DDraw, ddApp.backendType());
	EXPECT_FALSE(ddApp.supports(Rendering::BackendCapability::HardwareAcceleration));
	EXPECT_FALSE(ddApp.supports(Rendering::BackendCapability::AlphaBlending));
	EXPECT_FALSE(ddApp.supports(Rendering::BackendCapability::ShaderSupport));
	EXPECT_FALSE(ddApp.supports(Rendering::BackendCapability::D3D12Support));
	EXPECT_FALSE(ddApp.supports(Rendering::BackendCapability::MSAA));
	EXPECT_FALSE(ddApp.supports(Rendering::BackendCapability::FrameBufferFetch));
}
