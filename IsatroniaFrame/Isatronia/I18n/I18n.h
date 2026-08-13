//--------------------------------------------------------------------------------------
// File: I18n.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#pragma once

#include <iostream>
#include <string>
#include <map>
#include <Windows.h>

namespace Isatronia::I18N {

	enum class DisplayLanguage {
		English,
		Chinese_Simplified,
	};

	std::wstring CheckLocal();

	class LanguageConfig {
	public:
		void setLanguageLocal(std::wstring LanguageLocal);
	private:
		std::wstring mLanguageLocal;
	};

	class CoreDict
	{
	//---------------------------------------
	// Methods
	//---------------------------------------
	public:
		CoreDict();
		std::wstring getStringByKey(std::wstring key);
	private:
		void loadDictFromeLocal(std::wstring);
	private:
		static std::map<std::wstring, std::wstring> mDict;
	};


}
