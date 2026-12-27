#include <Windows.h>
#include <shellapi.h>

#include <cwchar>
#include <exception>
#include <filesystem>
#include <string>

#include "Windows/DemoApp.h"
#include "Isatronia/Platform/DDApp.h"
#include "Isatronia/Platform/D3D12App.h"
#include "Isatronia/Platform/RenderingBackend.h"

namespace
{
	void WriteSmokeDiagnostic(const std::string& message)
	{
		const std::string line = message + "\n";
		OutputDebugStringA(line.c_str());
		const HANDLE stdErr = GetStdHandle(STD_ERROR_HANDLE);
		if (nullptr != stdErr && INVALID_HANDLE_VALUE != stdErr)
		{
			DWORD bytesWritten = 0;
			WriteFile(
				stdErr,
				line.data(),
				static_cast<DWORD>(line.size()),
				&bytesWritten,
				nullptr);
		}
		return;
	}

	std::filesystem::path ParseAssetRootArg(LPCWSTR cmdLine)
	{
		int argc = 0;
		LPWSTR* argv = CommandLineToArgvW(cmdLine, &argc);
		if (nullptr == argv)
		{
			return {};
		}

		const std::wstring prefix = L"--asset-root=";
		std::filesystem::path result;
		for (int idx = 1; idx < argc; ++idx)
		{
			const std::wstring arg(argv[idx]);
			if (0 == arg.rfind(prefix, 0))
			{
				result = std::filesystem::path(arg.substr(prefix.size()));
				break;
			}
		}
		LocalFree(argv);
		return result;
	}
} // namespace

int APIENTRY WinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPSTR lpCmdLine,
	_In_ int nCmdShow
)
{
	using Isatronia::Rendering::BackendType;

	const LPCWSTR cmdLine = GetCommandLineW();
	const BackendType backend = Isatronia::Windows::RenderingBackend::ResolveBackend(
		Isatronia::Windows::RenderingBackend::ParseCommandLine(cmdLine));
	const bool smokeTest = nullptr != wcsstr(cmdLine, L"--smoke-test");
	const std::filesystem::path assetRoot = smokeTest ? ParseAssetRootArg(cmdLine) : std::filesystem::path();

	try
	{
		if (BackendType::D3D12 == backend)
		{
			DemoApp<Isatronia::Windows::D3D12App> app(hInstance);
			app.setSmokeTest(smokeTest);
			if (smokeTest && !assetRoot.empty())
			{
				app.setAssetRoot(assetRoot);
			}
			app.initialize();
			return app.run();
		}
		else if (BackendType::DDraw == backend)
		{
			DemoApp<Isatronia::Windows::DDApp> app(hInstance);
			app.setSmokeTest(smokeTest);
			if (smokeTest && !assetRoot.empty())
			{
				app.setAssetRoot(assetRoot);
			}
			app.initialize();
			return app.run();
		}
		else
		{
			if (!smokeTest)
			{
				MessageBoxA(nullptr, "Unsupported rendering backend.", "IsatroniaDemoProject", MB_OK);
			}
			else
			{
				WriteSmokeDiagnostic("Unsupported rendering backend.");
			}
			return 1;
		}
	}
	catch (const std::exception& ex)
	{
		if (!smokeTest)
		{
			MessageBoxA(nullptr, "Demo failed to start.", "IsatroniaDemoProject", MB_OK);
		}
		else
		{
			WriteSmokeDiagnostic(std::string("Smoke test failed: ") + ex.what());
		}
		return 1;
	}
	catch (...)
	{
		if (!smokeTest)
		{
			MessageBoxA(nullptr, "Demo failed to start.", "IsatroniaDemoProject", MB_OK);
		}
		else
		{
			WriteSmokeDiagnostic("Smoke test failed: unknown exception.");
		}
		return 1;
	}
}
