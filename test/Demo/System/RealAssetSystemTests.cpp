//--------------------------------------------------------------------------------------
// File: RealAssetSystemTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <Windows.h>
#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "Isatronia/Resource/AseLoader.h"
#include "Isatronia/Sprite/Sprite.h"
#include "Isatronia/Sprite/SpriteLoader.h"
#include "Support/ScopeExit.h"
#include "Support/ScopedResourceManagers.h"
#include "Support/ScopedTempDir.h"
#include "Support/SyntheticImageBuilder.h"

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::AseDocument;
	using Isatronia::Resource::AseLoadOptions;
	using Isatronia::Resource::AseLoader;
	using Isatronia::Resource::Image;
	using Isatronia::Resource::RGBAInfo;
	using Isatronia::Sprite::Sprite;
	using Isatronia::Sprite::SpriteLoaderFactory;
	using Isatronia::TestSupport::ScopeExit;
	using Isatronia::TestSupport::ScopedResourceManagers;
	using Isatronia::TestSupport::ScopedTempDir;
	using Isatronia::TestSupport::WriteTextFile;

	std::filesystem::path GetExecutableDir()
	{
		std::vector<wchar_t> buffer(32768, L'\0');
		const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
		if (0 == length || buffer.size() <= length)
		{
			return std::filesystem::current_path();
		}
		return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
	}

	std::filesystem::path GetRealCharaAsePath()
	{
		return std::filesystem::current_path() / "rcs" / "chara" / "chara.ase";
	}

	std::filesystem::path GetRealCharaSpriteConfigPath()
	{
		return std::filesystem::current_path() / "rcs" / "sprites" / "charaSprite.ifsprite";
	}

	struct ProcessRunResult
	{
		bool started = false;
		DWORD exitCode = 0;
		std::string combinedOutput;
	};

	ProcessRunResult RunDemoSmoke(const std::wstring& backendArg, const std::filesystem::path& assetRoot)
	{
		ProcessRunResult result;
		const std::filesystem::path demoExe = GetExecutableDir() / "IsatroniaDemoProject.exe";
		if (!std::filesystem::exists(demoExe))
		{
			result.combinedOutput = "Missing demo executable: " + demoExe.string();
			return result;
		}

		SECURITY_ATTRIBUTES sa = {};
		sa.nLength = sizeof(SECURITY_ATTRIBUTES);
		sa.bInheritHandle = TRUE;

		HANDLE readPipe = nullptr;
		HANDLE writePipe = nullptr;
		if (FALSE == CreatePipe(&readPipe, &writePipe, &sa, 0))
		{
			result.combinedOutput = "CreatePipe failed.";
			return result;
		}
		SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

		STARTUPINFOW si = {};
		si.cb = sizeof(STARTUPINFOW);
		si.dwFlags = STARTF_USESTDHANDLES;
		si.hStdOutput = writePipe;
		si.hStdError = writePipe;
		si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

		PROCESS_INFORMATION pi = {};
		std::wstring cmdLine = L"\"" + demoExe.wstring() + L"\" --smoke-test --backend=" + backendArg
			+ L" --asset-root=\"" + assetRoot.wstring() + L"\"";
		std::vector<wchar_t> cmdBuffer(cmdLine.begin(), cmdLine.end());
		cmdBuffer.push_back(L'\0');

		const std::filesystem::path workingDir = std::filesystem::current_path() / "IsatroniaDemoProject";
		const BOOL created = CreateProcessW(
			demoExe.wstring().c_str(),
			cmdBuffer.data(),
			nullptr,
			nullptr,
			TRUE,
			0,
			nullptr,
			workingDir.wstring().c_str(),
			&si,
			&pi);

		CloseHandle(writePipe);
		if (FALSE == created)
		{
			CloseHandle(readPipe);
			result.combinedOutput = "CreateProcessW failed for " + demoExe.string();
			return result;
		}

		result.started = true;
		char chunk[512];
		DWORD bytesRead = 0;
		while (FALSE != ReadFile(readPipe, chunk, sizeof(chunk), &bytesRead, nullptr) && 0 < bytesRead)
		{
			result.combinedOutput.append(chunk, bytesRead);
		}
		CloseHandle(readPipe);

		WaitForSingleObject(pi.hProcess, 15000);
		GetExitCodeProcess(pi.hProcess, &result.exitCode);
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
		return result;
	}

	struct BackendParam
	{
		const wchar_t* cliName;
		const char* label;
	};

	class SmokeFailure : public testing::TestWithParam<BackendParam>
	{
	};
} // namespace

TEST(RealAssets, CharaAseContract)
{
	const std::filesystem::path assetPath = GetRealCharaAsePath();
	ASSERT_TRUE(std::filesystem::exists(assetPath)) << "Missing required asset: " << assetPath.string();

	AseLoadOptions greenKeyOptions;
	greenKeyOptions.hasTransparentKey = true;
	greenKeyOptions.transparentKey = RGBAInfo(0, 255, 0, 255);

	AseDocument document = AseLoader::load(assetPath, greenKeyOptions);
	ASSERT_EQ(11U, document.frames.size());
	EXPECT_EQ(88, document.width);
	EXPECT_EQ(110, document.height);
	EXPECT_EQ(32, document.colorDepth);
	ASSERT_EQ(3U, document.tags.size());

	const size_t expectedPixelCount = static_cast<size_t>(document.width) * document.height;
	for (size_t frameIndex = 0; frameIndex < document.frames.size(); ++frameIndex)
	{
		EXPECT_EQ(100, document.frames[frameIndex].durationMs);
		ASSERT_EQ(expectedPixelCount, document.frames[frameIndex].pixels.size());

		size_t visiblePixelCount = 0;
		for (size_t pixelIndex = 0; pixelIndex < document.frames[frameIndex].pixels.size(); ++pixelIndex)
		{
			const RGBAInfo& pixel = document.frames[frameIndex].pixels[pixelIndex];
			if (0 != pixel.a)
			{
				++visiblePixelCount;
			}
			if (0 == pixel.r && 255 == pixel.g && 0 == pixel.b)
			{
				EXPECT_EQ(0, pixel.a);
			}
		}
		EXPECT_GT(visiblePixelCount, 0U);
	}

	AseDocument rawDocument = AseLoader::load(assetPath);
	bool greenRemains = false;
	for (size_t pixelIndex = 0; pixelIndex < rawDocument.frames[0].pixels.size(); ++pixelIndex)
	{
		const RGBAInfo& pixel = rawDocument.frames[0].pixels[pixelIndex];
		if (0 == pixel.r && 255 == pixel.g && 0 == pixel.b && 255 == pixel.a)
		{
			greenRemains = true;
			break;
		}
	}
	EXPECT_TRUE(greenRemains);

	EXPECT_EQ("idle", document.tags[0].name);
	EXPECT_EQ("lRun", document.tags[1].name);
	EXPECT_EQ("rRun", document.tags[2].name);
	EXPECT_EQ(0, document.tags[0].fromFrame);
	EXPECT_EQ(0, document.tags[0].toFrame);
	EXPECT_EQ(2, document.tags[1].fromFrame);
	EXPECT_EQ(5, document.tags[1].toFrame);
	EXPECT_EQ(8, document.tags[2].fromFrame);
	EXPECT_EQ(10, document.tags[2].toFrame);
}

TEST(RealAssets, CharaSpriteIntegration)
{
	ScopedResourceManagers managers;
	SpriteLoaderFactory::getInstance().initializeDefault();

	const std::filesystem::path assetPath = GetRealCharaAsePath();
	const std::filesystem::path configPath = GetRealCharaSpriteConfigPath();
	ASSERT_TRUE(std::filesystem::exists(assetPath)) << "Missing required asset: " << assetPath.string();
	ASSERT_TRUE(std::filesystem::exists(configPath)) << "Missing required asset: " << configPath.string();

	AseDocument document = AseLoader::load(assetPath);
	Sprite configSprite = SpriteLoaderFactory::create(configPath);
	ScopeExit cleanup([&configSprite]() { configSprite.finalize(); });

	std::string idleName = "idle";
	ObserverPtr<Animation> idleAnimation = configSprite.getAnimObsPtr(idleName);
	ASSERT_TRUE(idleAnimation.isValid());
	ObserverPtr<Image> idleImage = idleAnimation->getImageByIndex(0);
	ASSERT_TRUE(idleImage.isValid());

	const std::vector<RGBAInfo>& rawPixels = document.frames[0].pixels;
	const std::vector<RGBAInfo>& configPixels = idleImage->getImage();
	ASSERT_EQ(rawPixels.size(), configPixels.size());

	size_t greenPixelCount = 0;
	for (size_t pixelIndex = 0; pixelIndex < configPixels.size(); ++pixelIndex)
	{
		const RGBAInfo& rawPixel = rawPixels[pixelIndex];
		if (0 == rawPixel.r && 255 == rawPixel.g && 0 == rawPixel.b)
		{
			++greenPixelCount;
			EXPECT_EQ(0, configPixels[pixelIndex].a);
		}
	}
	EXPECT_GT(greenPixelCount, 0U);
}

TEST_P(SmokeFailure, MissingAssetsReportPath)
{
	ScopedTempDir tempDir("smoke_missing");
	const ProcessRunResult run = RunDemoSmoke(GetParam().cliName, tempDir.path());
	ASSERT_TRUE(run.started) << run.combinedOutput;
	EXPECT_NE(0UL, run.exitCode);
	EXPECT_NE(std::string::npos, run.combinedOutput.find("chara.ase")) << run.combinedOutput;
}

TEST_P(SmokeFailure, CorruptAssetsReportPath)
{
	ScopedTempDir tempDir("smoke_corrupt");
	const std::filesystem::path aseDir = tempDir.path() / "rcs" / "chara";
	const std::filesystem::path spriteDir = tempDir.path() / "rcs" / "sprites";
	std::filesystem::create_directories(aseDir);
	std::filesystem::create_directories(spriteDir);
	ASSERT_TRUE(WriteTextFile(aseDir / "chara.ase", "corrupt ase bytes"));
	ASSERT_TRUE(WriteTextFile(spriteDir / "charaSprite.ifsprite", "mode=fixed\n"));

	const ProcessRunResult run = RunDemoSmoke(GetParam().cliName, tempDir.path());
	ASSERT_TRUE(run.started) << run.combinedOutput;
	EXPECT_NE(0UL, run.exitCode);
	EXPECT_NE(std::string::npos, run.combinedOutput.find("chara.ase")) << run.combinedOutput;
}

INSTANTIATE_TEST_SUITE_P(
	,
	SmokeFailure,
	testing::Values(
		BackendParam{ L"d3d12", "D3D12" },
		BackendParam{ L"ddraw", "DDraw" }),
	[](const testing::TestParamInfo<BackendParam>& info)
	{
		return std::string(info.param.label);
	});
