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
#include "IsatroniaFrame/Isatronia/Platform/DDApp.h"
#include "IsatroniaFrame/Isatronia/Platform/D2DApp.h"
#include "IsatroniaFrame/Isatronia/Platform/RenderingBackend.h"

using std::string;
using std::deque;
using std::vector;
using std::map;
using std::pair;

using namespace Isatronia::Windows;

extern void DemoGameUnitTest();

template<typename Backend>
class TestApp : public Backend
{
public:

	explicit TestApp(HINSTANCE hInstance, int Width = 1920, int Height = 1080) :Backend(hInstance) { this->mClientWidth = Width; this->mClientHeight = Height; };
	virtual LRESULT msgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam);
	virtual void initialize();
	virtual void GlobalInitialization();
	virtual void finalize();
private:
	virtual void LogicTick(const Isatronia::Framework::Timer& Timer);
	virtual void draw(const Isatronia::Framework::Timer& Timer)override;
	virtual void update(const Isatronia::Framework::Timer& Timer)override;

	inline void logDebugString(std::string&& s) { mDebugStrings.emplace_back(std::move(s)); };
protected:
	virtual void KeyDownEvent(WPARAM wParam);

public:
	void Pause() { this->mAppPaused = true; return; };
	void unPause() { this->mAppPaused = false; return; };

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
		// Runtime backend selection (Auto currently resolves to DDraw).
		const auto backend = RenderingBackend::ResolveBackend(
			RenderingBackend::ParseCommandLine(GetCommandLineW()));
		if ( backend == Isatronia::Rendering::BackendType::D2D )
		{
			TestApp<D2DApp> app(hInstance);
			app.initialize();
			return app.run();
		}

		TestApp<DDApp> app(hInstance);
		app.initialize();
		return app.run();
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

template<typename Backend>
void TestApp<Backend>::LogicTick(const Isatronia::Framework::Timer& Timer)
{
	Stage::getInstance().onPhysics();
}

template<typename Backend>
void TestApp<Backend>::draw(const Isatronia::Framework::Timer& Timer)
{
	using Isatronia::Resource::ImageManager;
	auto bkg_ptr = ImageManager::get(bkg_id);
	this->mRenderingContext->submit({ bkg_ptr, bkg_ptr->getImageRect(), Isatronia::Rendering::ScaleMode::Fixed });
	Stage::getInstance().onRendering();
}

template<typename Backend>
void TestApp<Backend>::update(const Isatronia::Framework::Timer& Timer)
{
	// Logic Tick
	__int64 bgnTime = GetTickCount64();
	LogicTick(Timer);
	logDebugString(std::format("Logic Time Used: {}", GetTickCount64() - bgnTime));
	bgnTime = GetTickCount64();
	this->mTimer.sign();

	// Rendering Tick
	this->mRenderingContext->beginFrame();
	draw(Timer);
	logDebugString(std::format("FPS:{}", 1000.0f / static_cast<float>( this->mTimer.deltaTime() )));

	for ( int i = 0; i < mDebugStrings.size(); ++i )
	{
		std::wstring _DebugInfo = std::wstring(mDebugStrings[i].begin(), mDebugStrings[i].end());
		this->mRenderingContext->drawDebugText(10, 30 + 15 * i, _DebugInfo);
	}
	vector<string>().swap(mDebugStrings);
	mDebugStrings.reserve(8);

	this->mRenderingContext->present();
	this->mRenderingContext->endFrame();
}

template<typename Backend>
void TestApp<Backend>::KeyDownEvent(WPARAM wParam)
{
	
}

template<typename Backend>
void TestApp<Backend>::GlobalInitialization()
{
	this->setFrameRate(1000);
	Isatronia::Resource::ImageManager::initialize();
	Isatronia::Resource::AnimationManager::initialize();
	Isatronia::Physics::AABBManager::initialize();
	Isatronia::Physics::PA2DManager::initialize();
	Isatronia::Sprite::SpriteLoaderFactory::getInstance().initializeDefault();

	Isatronia::Resource::ImageManager::setLoader(std::make_unique<Isatronia::Resource::BitmapLoader>());
	Isatronia::Resource::AnimationManager::setLoader(std::make_unique<Isatronia::Resource::AnimationLoader>());

	auto [id, img] = Isatronia::Resource::ImageManager::load("F:\\Programs\\Visual Studio 2022\\IsatroniaFrame\\rcs\\bkg.bmp");
	bkg_id = id;
	//------------------------------------------------------------------------------
	// Test Data load
	//------------------------------------------------------------------------------
	
	DemoGameUnitTest();
	Stage::getInstance().setRenderingContext(this->mRenderingContext);
	Stage::getInstance().startPhysics();
	return;
}

template<typename Backend>
void TestApp<Backend>::initialize()
{
	Backend::initialize();
	GlobalInitialization();
	return;
}

template<typename Backend>
LRESULT TestApp<Backend>::msgProc(HWND hwnd, UINT mMessage, WPARAM wParam, LPARAM lParam)
{
	// TODO: 在此处添加实现代码.
	switch ( mMessage )
	{
	case WM_ACTIVATE:
		if ( LOWORD(wParam) == WA_INACTIVE )
		{
			// when the Window is inactive, pause the game.
			this->mAppPaused = true;
			this->mTimer.stop();
		}
		else
		{
			this->mAppPaused = false;
			this->mTimer.start();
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
		this->onResize();
	}
	break;
	case WM_DESTROY:
		this->stopRendering();
		finalize();
		PostQuitMessage(0);
		break;
	default:
		return DefWindowProc(hwnd, mMessage, wParam, lParam);
	}
	return 0;
}

template<typename Backend>
void TestApp<Backend>::finalize()
{
	Stage::getInstance().finalize();
	Isatronia::Resource::AnimationManager::finalize();
	Isatronia::Resource::ImageManager::finalize();

	Isatronia::Physics::PhysicsActor2DManager::finalize();
	Isatronia::Physics::AABBManager::finalize();
	return;
}

