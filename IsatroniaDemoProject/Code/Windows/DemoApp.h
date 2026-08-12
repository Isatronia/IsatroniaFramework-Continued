//--------------------------------------------------------------------------------------
// File: DemoApp.h
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//
// Description:
// Minimal runnable template that can be instantiated with any rendering backend.
//--------------------------------------------------------------------------------------
#pragma once

#include "Isatronia/Platform/App.h"
#include "Isatronia/Rendering/IRenderingContext.h"

template<typename Backend>
class DemoApp : public Backend
{
public:
	explicit DemoApp(HINSTANCE hInstance) : Backend(hInstance) {}

	void Initialize() override;
	void Update(const Isatronia::Framework::Timer& timer) override;
	void Draw(const Isatronia::Framework::Timer& timer) override;

private:
	size_t mCheckerboardId = 0;
};
