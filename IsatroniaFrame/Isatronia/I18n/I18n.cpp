//--------------------------------------------------------------------------------------
// File: I18n.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------

#include "I18n.h"

namespace Isatronia::I18N
{
	using std::wstring;

	wstring CheckLocal()
	{
		LCID lcid = GetThreadLocale();
		wchar_t name[LOCALE_NAME_MAX_LENGTH];
		if ( 0 == LCIDToLocaleName(lcid, name, LOCALE_NAME_MAX_LENGTH, NULL) )
		{
			throw std::runtime_error("Locale language detect failed, English is set as default.");
		}
		return wstring(name);
	}

	void LanguageConfig::setLanguageLocal(wstring LanguageLocal)
	{
		mLanguageLocal = LanguageLocal;
		return;
	}

	//-------------------------------------------------------------------------------
	// CoreDict
	//-------------------------------------------------------------------------------
	std::map<std::wstring, std::wstring> CoreDict::mDict = std::map<std::wstring, std::wstring>();

	CoreDict::CoreDict()
	{
		if ( 0 == CoreDict::mDict.size() )
		{
			CoreDict::mDict = std::map<std::wstring, std::wstring>();
		}
		return;
	}
	void CoreDict::loadDictFromeLocal(std::wstring dictFilePath)
	{
		return;
	}

	std::wstring CoreDict::getStringByKey(std::wstring key)
	{
		return L"";
	}
}
