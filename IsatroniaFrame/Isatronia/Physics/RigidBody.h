#pragma once
#include <DirectXMath.h>
#include "../Framework/Timer.h"
namespace Isatronia::Physics
{
	class RigidBody
	{
	public:
		float _mass;
	};

	class RigidBody2D : public RigidBody
	{
	public:
		DirectX::XMFLOAT2 _vielocity;
		DirectX::XMFLOAT2 _acceleration;

	public:
		inline void applyForce(DirectX::XMFLOAT2 _F, Framework::Duration dT)
		{
			//------------------------------------------------------------------------------
			// Vielocity:: Unit:: Pixel per Second (PPS)
			// a = (f / m) * dT
			//------------------------------------------------------------------------------
			DirectX::XMStoreFloat2(
				&_acceleration,
				DirectX::XMVectorAdd(
					DirectX::XMLoadFloat2(&_acceleration),
					DirectX::XMVectorScale(
						DirectX::XMVectorScale(DirectX::XMLoadFloat2(&_F), 1.0f / _mass),
						Framework::FloatSeconds(dT).count()
					)
				)
			); return;
		};
	};
}
