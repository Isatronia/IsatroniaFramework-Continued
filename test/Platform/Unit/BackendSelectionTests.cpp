//--------------------------------------------------------------------------------------
// File: BackendSelectionTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <vector>

#include "Isatronia/Platform/RenderingBackend.h"

namespace
{
	namespace Rendering = Isatronia::Rendering;
	namespace RenderingBackend = Isatronia::Windows::RenderingBackend;
} // namespace

TEST(BackendSelection, ParseBackendType)
{
	EXPECT_EQ(Rendering::BackendType::D3D12, RenderingBackend::ParseBackendType(L"d3d12"));
	EXPECT_EQ(Rendering::BackendType::D3D12, RenderingBackend::ParseBackendType(L"D3D12"));
	EXPECT_EQ(Rendering::BackendType::D2D, RenderingBackend::ParseBackendType(L"d2d"));
	EXPECT_EQ(Rendering::BackendType::D2D, RenderingBackend::ParseBackendType(L"D2D"));
	EXPECT_EQ(Rendering::BackendType::DDraw, RenderingBackend::ParseBackendType(L"ddraw"));
	EXPECT_EQ(Rendering::BackendType::DDraw, RenderingBackend::ParseBackendType(L"DDraw"));
	EXPECT_EQ(Rendering::BackendType::OpenGL, RenderingBackend::ParseBackendType(L"opengl"));
	EXPECT_EQ(Rendering::BackendType::OpenGL, RenderingBackend::ParseBackendType(L"gl"));
	EXPECT_EQ(Rendering::BackendType::Auto, RenderingBackend::ParseBackendType(L"unknown"));
	EXPECT_EQ(Rendering::BackendType::Auto, RenderingBackend::ParseBackendType(L""));
}

TEST(BackendSelection, ParseCommandLine)
{
	EXPECT_EQ(Rendering::BackendType::D3D12, RenderingBackend::ParseCommandLine(L"--backend=d3d12"));
	EXPECT_EQ(Rendering::BackendType::D3D12, RenderingBackend::ParseCommandLine(L"/backend=D3D12"));
	EXPECT_EQ(Rendering::BackendType::D2D, RenderingBackend::ParseCommandLine(L"app.exe --smoke-test --backend=d2d"));
	EXPECT_EQ(Rendering::BackendType::DDraw, RenderingBackend::ParseCommandLine(L"app.exe /backend=ddraw --extra"));
	EXPECT_EQ(Rendering::BackendType::OpenGL, RenderingBackend::ParseCommandLine(L"--backend=opengl"));
	EXPECT_EQ(Rendering::BackendType::OpenGL, RenderingBackend::ParseCommandLine(L"--backend=gl"));
	EXPECT_EQ(Rendering::BackendType::Auto, RenderingBackend::ParseCommandLine(L"--backend=unknown"));
	EXPECT_EQ(Rendering::BackendType::Auto, RenderingBackend::ParseCommandLine(L""));
	EXPECT_EQ(Rendering::BackendType::Auto, RenderingBackend::ParseCommandLine(nullptr));
}

TEST(BackendSelection, SupportedAndFallbackChain)
{
	const Rendering::BackendType unknownBackend = static_cast<Rendering::BackendType>(99);

	EXPECT_TRUE(RenderingBackend::IsBackendSupported(Rendering::BackendType::D3D12));
	EXPECT_FALSE(RenderingBackend::IsBackendSupported(Rendering::BackendType::D2D));
	EXPECT_TRUE(RenderingBackend::IsBackendSupported(Rendering::BackendType::DDraw));
	EXPECT_FALSE(RenderingBackend::IsBackendSupported(Rendering::BackendType::OpenGL));
	EXPECT_FALSE(RenderingBackend::IsBackendSupported(Rendering::BackendType::Auto));
	EXPECT_FALSE(RenderingBackend::IsBackendSupported(unknownBackend));

	struct ChainCase
	{
		Rendering::BackendType requested;
		Rendering::BackendType expected;
	};
	const ChainCase cases[6] = {
		{ Rendering::BackendType::D3D12, Rendering::BackendType::D3D12 },
		{ Rendering::BackendType::D2D, Rendering::BackendType::DDraw },
		{ Rendering::BackendType::DDraw, Rendering::BackendType::DDraw },
		{ Rendering::BackendType::Auto, Rendering::BackendType::DDraw },
		{ Rendering::BackendType::OpenGL, Rendering::BackendType::DDraw },
		{ unknownBackend, Rendering::BackendType::DDraw }
	};
	for (size_t idx = 0; idx < 6; ++idx)
	{
		const std::vector<Rendering::BackendType> chain = RenderingBackend::BuildFallbackChain(cases[idx].requested);
		ASSERT_EQ(1U, chain.size());
		EXPECT_EQ(cases[idx].expected, chain.front());
		EXPECT_EQ(chain.front(), RenderingBackend::ResolveBackend(cases[idx].requested));
	}
}
