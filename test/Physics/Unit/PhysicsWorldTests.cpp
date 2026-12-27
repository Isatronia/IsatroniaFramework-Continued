//--------------------------------------------------------------------------------------
// File: PhysicsWorldTests.cpp
//
// Copyright (c) Ishgrina. All rights reserved.
// Licensed under the MIT License.
//--------------------------------------------------------------------------------------
#include <gtest/gtest.h>

#include <chrono>
#include <cmath>

#include "Isatronia/Physics/IFPhysics.h"
#include "Support/ScopeExit.h"

namespace
{
	using Isatronia::Framework::ObserverPtr;
	using Isatronia::Framework::TimePoint;
	using Isatronia::Physics::AABBManager;
	using Isatronia::Physics::IFAABB2D;
	using Isatronia::Physics::IFPhysicWorld2D;
	using Isatronia::Physics::PhysicsActor2D;
	using Isatronia::Physics::PhysicsActor2DManager;
	using Isatronia::Physics::PhysicsActorType;
	using Isatronia::TestSupport::ScopeExit;
} // namespace

TEST(World2D, GravityIntegrationAndSubMillisecondPrecision)
{
	IFPhysicWorld2D world;
	world.initialize();
	ScopeExit cleanup([&world]()
	{
		world.clear();
		PhysicsActor2DManager::finalize();
		AABBManager::finalize();
	});

	world.setWorldSize(IFAABB2D(0.0f, 0.0f, 1000.0f, 1000.0f));
	world.setGravity({ 0.0f, 9.8f });

	const size_t actorId = PhysicsActor2DManager::alloc();
	ObserverPtr<PhysicsActor2D> actor = PhysicsActor2DManager::get(actorId);
	ASSERT_TRUE(actor.isValid());

	actor->setType(PhysicsActorType::Dynamic);
	actor->setMass(2.0f);
	IFAABB2D initialHitbox(10.0f, 10.0f, 20.0f, 20.0f);
	actor->setHitBox(initialHitbox);
	world.registActor(actor);
	world.initializeDetectors();

	const TimePoint t0 = TimePoint(std::chrono::seconds(300));
	world.resetTimer(t0);
	world.signTimer(t0);

	// Tick 1: +500ms -> velocity (0, 4.9), hitbox Y shifted by +4.9.
	world.PhysicsTick(t0 + std::chrono::milliseconds(500));
	EXPECT_NEAR(actor->getVielocity().x, 0.0f, 1e-4f);
	EXPECT_NEAR(actor->getVielocity().y, 4.9f, 1e-4f);
	EXPECT_NEAR(actor->getHitBox().mUpperBound, 14.9f, 1e-4f);
	EXPECT_NEAR(actor->getHitBox().mLowerBound, 24.9f, 1e-4f);

	// Tick 2: +1000ms (dt = 500ms) -> velocity (0, 9.8).
	world.PhysicsTick(t0 + std::chrono::milliseconds(1000));
	EXPECT_NEAR(actor->getVielocity().x, 0.0f, 1e-4f);
	EXPECT_NEAR(actor->getVielocity().y, 9.8f, 1e-4f);

	// Tick 3: +1000ms + 16,666,667ns -> sub-millisecond precision preserved.
	const float prevVy = actor->getVielocity().y;
	world.PhysicsTick(t0 + std::chrono::milliseconds(1000) + std::chrono::nanoseconds(16666667));
	const float deltaVy = actor->getVielocity().y - prevVy;
	const float expectedDeltaVy = 9.8f * 0.016666667f;
	EXPECT_NEAR(deltaVy, expectedDeltaVy, 1e-4f);
}
