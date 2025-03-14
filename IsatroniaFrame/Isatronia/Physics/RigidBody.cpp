#include "RigidBody.h"

inline void Isatronia::Physics::RigidBody2D::applyForce(DirectX::XMFLOAT2 _F)
{
	DirectX::XMStoreFloat2(&_acceleration, DirectX::XMVectorAdd(DirectX::XMLoadFloat2(&_acceleration), DirectX::XMLoadFloat2(&_F)));
}
