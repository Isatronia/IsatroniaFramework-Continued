//--------------------------------------------------------------------------------------
// File: Exception.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include "Exception.h"

namespace Isatronia::Exception
{
	using std::wstring;

	void ShowErrorDialog(std::string mMessage, std::string title)
	{
		MessageBoxA(0, mMessage.c_str(), title.c_str(), MB_ICONWARNING | MB_OK);
		return;
	}

	void ShowErrorDialog(const char* mMessage, const char* title)
	{
		MessageBoxA(0, mMessage, title, MB_ICONWARNING | MB_OK);
		return;
	}

	void ShowErrorDialog(std::wstring mMessage, std::wstring title)
	{
		MessageBoxW(0, mMessage.c_str(), title.c_str(), MB_ICONWARNING | MB_OK);
		return;
	}

	//---------------------------------------------------------
	// Exception Class
	//---------------------------------------------------------
	Exception::Exception(std::string Description) : exception(Description.c_str())
	{
		return;
	}

	Exception::Exception(const char*& Description) : exception(Description)
	{
		return;
	}

	Exception::Exception(const char*  Description): exception(Description)
	{

	}

	void Exception::showErrorDialog(bool fatal)
	{
		ShowErrorDialog(this->what());
		if ( fatal )
		{
			exit(-1);
		}
		return;
	}
}