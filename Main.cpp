#define WIN32_LEAN_AND_MEAN_
#include <iostream>
#include <conio.h>
#include <Windows.h>
#include <fstream>
#include <deque>
#include <vector>
#include <format>
#include <map>

#include "IsatroniaFrame/Demo/DemoGame.h"

//#include "DDApp.h"
//#include "Exception.h"
//#include "RuntimeException.h"
//#include "BitMap.h"
//#include "Animation.h"

using std::string;
using std::deque;
using std::vector;
using std::map;
using std::pair;

using namespace Isatronia::Windows;

extern void DemoGameUnitTest();

class TestApp :public DDApp
{
public:

	//TestApp(HINSTANCE hInstance) :App(hInstance) { mFullScreenState = false; };
	explicit TestApp(HINSTANCE hInstance, int Width = 1920, int Height = 1080) :DDApp(hInstance) { mFullScreenState = false; mClientWidth = Width; mClientHeight = Height; };
	virtual LRESULT MsgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam);
	virtual void Initialize();
	virtual void GlobalInitialization();
	virtual void Finalize();
private:
	virtual void LogicTick(const Timer& Timer);
	virtual void Draw(const Timer& Timer)override;
	virtual void Update(const Timer& Timer)override;

	inline void logDebugString(std::string&& s) { mDebugStrings.emplace_back(std::move(s)); };
protected:
	virtual void KeyDownEvent(WPARAM wParam);

public:
	void Pause() { mAppPaused = true; return; };
	void unPause() { mAppPaused = false; return; };

private:
	std::vector<string> mDebugStrings = std::vector<string>();
	size_t bkg_id = 0;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//// APP ENTRY /////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
int APIENTRY WinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hprevInstance,
	_In_ LPSTR cmdLine,
	_In_ int showcmd
)
{
	using std::ifstream;

	std::locale::global(std::locale("en_US.UTF-8"));

	// buffer String
	char sz[100] = { 0 };

	try
	{
		// 前置数据载入

		// Init App
		TestApp app(hInstance);
		app.Initialize();
		return app.Run();
	}
	catch ( Isatronia::Exception::Exception* e )
	{
		e->showErrorDialog();
		return -1;
	}
	catch ( ... )
	{
		MessageBoxA(nullptr, "Failed", "Failed", MB_OK);
		return 1;
	}
	return -1;
}

void TestApp::LogicTick(const Timer& Timer)
{
	Stage::getInstance().onPhysics();
}

void TestApp::Draw(const Timer& Timer)
{
	using Isatronia::Resource::ImageManager;
	auto bkg_ptr = ImageManager::get(bkg_id);
	submitRenderTask({ bkg_ptr, bkg_ptr->getImageRect(), Isatronia::Rendering::ScaleMode::Fixed});
	Stage::getInstance().onRendering();
	
	startRendering();
	return;
}

void TestApp::Update(const Timer& Timer)
{
	// TODO: 在此处添加实现代码.
	//------------------------------------------------------------------------------
	// Logic Tick
	//------------------------------------------------------------------------------
	__int64 bgnTime = GetTickCount64();
	LogicTick(Timer);
	logDebugString(std::format("Logic Time Used: {}", GetTickCount64() - bgnTime));
	bgnTime = GetTickCount64();
	mTimer.Sign();

	//------------------------------------------------------------------------------
	// Rendering Tick
	//------------------------------------------------------------------------------
	// To Draw Debug Info
	HDC hdc;
	COLORREF old_fcol, old_bcol;
	int old_tmode;

	memset(&mDDSD, 0, sizeof(mDDSD));
	mDDSD.dwSize = sizeof(mDDSD);
	if ( FAILED(mlpDDSurefacePrimary->Lock(NULL, &mDDSD,
		DDLOCK_SURFACEMEMORYPTR | DDLOCK_WAIT,
		NULL)) )
	{
		//MessageBox(mhMainWnd, "Lock Falied", "Error", MB_OK);
		//PostQuitMessage(0);
		return;
	}

	Draw(Timer);

	if ( FAILED(mlpDDSurefacePrimary->Unlock(NULL)) )
	{
		MessageBoxA(mhMainWnd, "Unlock Falied", "Error", MB_OK);
		PostQuitMessage(0);
		return;
	}

	//if (!ShowDebugInfo)	return;
	if ( FAILED(mlpDDSurefacePrimary->GetDC(&hdc)) )
	{
		Exception("DC get ERR").showErrorDialog();
		return;
	}
	old_fcol = SetTextColor(hdc, RGB(255, 255, 255));
	old_bcol = SetBkColor(hdc, RGB(0, 0, 0));
	old_tmode = SetBkMode(hdc, TRANSPARENT);

	logDebugString(std::format("FPS:{}", 1000.0f / static_cast<float>( mTimer.DeltaTime() )));

	for ( int i = 0; i < mDebugStrings.size(); ++i )
	{
		wstring _DebugInfo = wstring(mDebugStrings[i].begin(), mDebugStrings[i].end());
		TextOut(hdc, 10, ( 30 + 15 * i ), _DebugInfo.c_str(), static_cast<int>( _DebugInfo.size() ));
	}
	vector<string>().swap(mDebugStrings);
	mDebugStrings.reserve(8);

	SetTextColor(hdc, old_fcol);
	SetBkColor(hdc, old_bcol);
	SetBkMode(hdc, old_tmode);

	if ( FAILED(mlpDDSurefacePrimary->ReleaseDC(hdc)) )
	{
		Exception("DC release ERR").showErrorDialog();
		return;
	}

	return;
}

void TestApp::KeyDownEvent(WPARAM wParam)
{
	
}

void TestApp::GlobalInitialization()
{
	setFrameRate(1000);
	Isatronia::Resource::ImageManager::Initialize();
	Isatronia::Resource::AnimationManager::Initialize();
	Isatronia::Physics::AABBManager::Initialize();
	Isatronia::Physics::PA2DManager::Initialize();

	Isatronia::Resource::ImageManager::setLoader(std::make_unique<Isatronia::Resource::BitmapLoader>());
	Isatronia::Resource::AnimationManager::setLoader(std::make_unique<Isatronia::Resource::AnimationLoader>());

	auto [id, img] = Isatronia::Resource::ImageManager::load("F:\\Programs\\Visual Studio 2022\\IsatroniaFrame\\rcs\\bkg.bmp");
	bkg_id = id;
	//------------------------------------------------------------------------------
	// Test Data load
	//------------------------------------------------------------------------------
	
	DemoGameUnitTest();
	Stage::getInstance().setRenderingContext(this);
	Stage::getInstance().startPhysics();
	return;
}

void TestApp::Initialize()
{
	// TODO: 在此处添加实现代码.
	if ( !InitMainWindow() )
	{
		throw std::runtime_error(
			"Initralize main window Failed.");
	}

	if ( !InitDDraw() )
	{
		throw std::runtime_error(
			"Initralize DirectDraw Failed.");
	}
	GlobalInitialization();
	OnResize();
	return;
}

LRESULT TestApp::MsgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam)
{
	// TODO: 在此处添加实现代码.
	switch ( mMessage )
	{
	case WM_ACTIVATE:
		if ( LOWORD(wParam) == WA_INACTIVE )
		{
			// when the Window is inactive, pause the game.
			mAppPaused = true;
			mTimer.Stop();
		}
		else
		{
			mAppPaused = false;
			mTimer.Start();
		}
		return 0;
		break;
	case WM_COMMAND:
	{
	}
	break;
	case WM_KEYDOWN:
		KeyDownEvent(wParam);
		Stage::getInstance().onKeyDown(wParam, lParam);
		break;
	case WM_KEYUP:
	{
		//KeyUpEvent(wParam);
		Stage::getInstance().onKeyUp(wParam, lParam);
		break;
	}
	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hwnd, &ps);
		// TODO: 在此处添加使用 hdc 的任何绘图代码...
		EndPaint(hwnd, &ps);
	}
	break;
	case WM_MOVE:
	{
		OnResize();
	}
	break;
	case WM_DESTROY:
		stopRendering();
		Finalize();
		PostQuitMessage(0);
		break;
	default:
		return DefWindowProc(hwnd, mMessage, wParam, lParam);
	}
	return 0;
}

void TestApp::Finalize()
{
	Stage::getInstance().finalize();
	Isatronia::Resource::AnimationManager::Finalize();
	Isatronia::Resource::ImageManager::Finalize();

	Isatronia::Physics::PhysicsActor2DManager::Finalize();
	Isatronia::Physics::AABBManager::Finalize();
	return;
}

