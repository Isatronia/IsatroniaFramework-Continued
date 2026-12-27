//--------------------------------------------------------------------------------------
// File: ImageRevisionTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <utility>

#include "Isatronia/Resource/Image.h"
#include "Support/SyntheticImageBuilder.h"

namespace
{
	namespace Resource = Isatronia::Resource;
} // namespace

TEST(ImageRevision, MonotonicAcrossMutationsAndPreservedOnMove)
{
	Resource::Image img;
	const unsigned __int64 rev0 = img.getRevision();
	EXPECT_LE(1ULL, rev0);

	img.initialize();
	const unsigned __int64 rev1 = img.getRevision();
	EXPECT_GT(rev1, rev0);

	Isatronia::TestSupport::PopulateSolidImage(img, 4, 4, 10, 20, 30, 255);
	const unsigned __int64 rev2 = img.getRevision();
	EXPECT_GT(rev2, rev1);

	Resource::RGBAInfo green(0, 255, 0, 255);
	img.setPixel(1, 2, green);
	const unsigned __int64 rev3 = img.getRevision();
	EXPECT_GT(rev3, rev2);

	Resource::RGBAInfo blue(0, 0, 255, 255);
	img.setPixel(4, 0, blue);
	EXPECT_EQ(rev3, img.getRevision());

	img.unloadImage();
	const unsigned __int64 rev4 = img.getRevision();
	EXPECT_GT(rev4, rev3);

	img.finalize();
	const unsigned __int64 rev5 = img.getRevision();
	EXPECT_GT(rev5, rev4);

	Resource::Image moved(std::move(img));
	EXPECT_EQ(rev5, moved.getRevision());
}
