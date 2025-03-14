#pragma once
#include <DirectXMath.h>
namespace Isatronia::Physics
{
	class RigidBody
	{
	public:
		float _mass;
	};

	class RigidBody2D: public RigidBody
	{
	public:
		DirectX::XMFLOAT2 _vielocity;
		DirectX::XMFLOAT2 _acceleration;

	public:
		void applyForce(DirectX::XMFLOAT2);
	};
}
