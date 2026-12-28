#include <Windows.h>
#include <shellapi.h>

#include <cwchar>
#include <exception>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

#include "Windows/DemoApp.h"
#include "Isatronia/Rendering/DDBackend.h"
#include "Isatronia/Rendering/D3D12Backend.h"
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

	std::unique_ptr<Isatronia::Rendering::IRenderBackend> CreateBackend(Isatronia::Rendering::BackendType _TYPE)
	{
		using Isatronia::Rendering::BackendType;
		switch (_TYPE)
		{
		case BackendType::D3D12:
			return std::make_unique<Isatronia::Rendering::D3D12Backend>();
		case BackendType::DDraw:
			return std::make_unique<Isatronia::Rendering::DDBackend>();
		default:
			throw std::runtime_error("Unsupported rendering backend.");
		}
	}

	int ReportFailure(bool _SMOKE, const char* _MESSAGE)
	{
		if (_SMOKE)
		{
			WriteSmokeDiagnostic(std::string("Smoke test failed: ") + _MESSAGE);
		}
		else
		{
			MessageBoxA(nullptr, "Demo failed to start.", "IsatroniaDemoProject", MB_OK);
		}
		return 1;
	}
}

int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int)
{
	const LPCWSTR cmdLine = GetCommandLineW();
	const bool smokeTest = nullptr != wcsstr(cmdLine, L"--smoke-test");
	try
	{
		namespace Selection = Isatronia::Windows::RenderingBackend;
		const Isatronia::Rendering::BackendType backend = Selection::ResolveBackend(Selection::ParseCommandLine(cmdLine));
		DemoApp app(hInstance, CreateBackend(backend));
		app.setSmokeTest(smokeTest);
		if (smokeTest)
		{
			app.setAssetRoot(ParseAssetRootArg(cmdLine));
		}
		app.initialize();
		return app.run();
	}
	catch (const std::exception& error)
	{
		return ReportFailure(smokeTest, error.what());
	}
	catch (...)
	{
		return ReportFailure(smokeTest, "unknown exception.");
	}
}
