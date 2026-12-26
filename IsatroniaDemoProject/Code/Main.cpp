#include <Windows.h>
#include <cwchar>

#include "Windows/DemoApp.h"
#include "Isatronia/Platform/DDApp.h"
#include "Isatronia/Platform/D2DApp.h"
#include "Isatronia/Platform/D3D12App.h"
#include "Isatronia/Platform/RenderingBackend.h"

int APIENTRY WinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPSTR lpCmdLine,
	_In_ int nCmdShow
)
{
	using Isatronia::Rendering::BackendType;

	const BackendType backend = Isatronia::Windows::RenderingBackend::ResolveBackend(
		Isatronia::Windows::RenderingBackend::ParseCommandLine(GetCommandLineW()));
	const bool smokeTest = nullptr != wcsstr(GetCommandLineW(), L"--smoke-test");

	try
	{
		if (BackendType::D3D12 == backend)
		{
			DemoApp<Isatronia::Windows::D3D12App> app(hInstance);
			app.setSmokeTest(smokeTest);
			app.initialize();
			return app.run();
		}
		else if (BackendType::D2D == backend)
		{
			DemoApp<Isatronia::Windows::D2DApp> app(hInstance);
			app.setSmokeTest(smokeTest);
			app.initialize();
			return app.run();
		}
		else if (BackendType::DDraw == backend)
		{
			DemoApp<Isatronia::Windows::DDApp> app(hInstance);
			app.setSmokeTest(smokeTest);
			app.initialize();
			return app.run();
		}
		else
		{
			if (!smokeTest)
			{
				MessageBoxA(nullptr, "Unsupported rendering backend.", "IsatroniaDemoProject", MB_OK);
			}
			return 1;
		}
	}
	catch (...)
	{
		if (!smokeTest)
		{
			MessageBoxA(nullptr, "Demo failed to start.", "IsatroniaDemoProject", MB_OK);
		}
		return 1;
	}
}
