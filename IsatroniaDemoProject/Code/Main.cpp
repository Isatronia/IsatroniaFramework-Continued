#include <Windows.h>
#include <cwchar>

#include "Windows/DemoApp.h"
#include "Isatronia/Platform/DDApp.h"
#include "Isatronia/Platform/D2DApp.h"
#include "Isatronia/Platform/RenderingBackend.h"

int APIENTRY WinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPSTR lpCmdLine,
	_In_ int nCmdShow
)
{
	using namespace Isatronia::Windows;
	using Isatronia::Rendering::BackendType;

	const BackendType backend = RenderingBackend::ResolveBackend(
		RenderingBackend::ParseCommandLine(GetCommandLineW()));
	const bool smokeTest = wcsstr(GetCommandLineW(), L"--smoke-test") != nullptr;

	try
	{
		if ( backend == BackendType::D2D )
		{
			DemoApp<D2DApp> app(hInstance);
			app.setSmokeTest(smokeTest);
			app.initialize();
			return app.run();
		}

		DemoApp<DDApp> app(hInstance);
		app.setSmokeTest(smokeTest);
		app.initialize();
		return app.run();
	}
	catch ( ... )
	{
		MessageBoxA(nullptr, "Demo failed to start.", "IsatroniaDemoProject", MB_OK);
		return 1;
	}
}
