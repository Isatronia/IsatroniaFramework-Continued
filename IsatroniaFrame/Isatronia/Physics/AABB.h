#pragma once
#include <DirectXMath.h>
#include <array>
#include "IFMemory.h"

namespace Isatronia::Physics
{
	class IFAABB2D
	{
	public:
		explicit IFAABB2D(float leftBound, float upperBound, float rightBound, float lowerBound);
		explicit IFAABB2D(RECT);
		explicit IFAABB2D();
		IFAABB2D(const IFAABB2D&&)noexcept;
		IFAABB2D(const IFAABB2D&);

		void initialize();
		void finalize();

		bool isIntersect(const IFAABB2D&) const;
		bool isAABBInside(const IFAABB2D&) const;

		void setBounds(const IFAABB2D&);
		void setId(const size_t id);

		IFAABB2D& operator=(const IFAABB2D&);
		IFAABB2D& operator=(const IFAABB2D&&);
		DirectX::XMFLOAT2 operator+(const DirectX::XMFLOAT2);
		DirectX::XMFLOAT2 operator+(const POINT);

		std::array<Framework::obs_ptr<IFAABB2D>, 4> splitIntoQuadrants();

		RECT getRenderingRECT(const RECT& TextureRect) const;
	private:
		void updateMidPoint();

	public:
		size_t mId;
		float mUpperBound;
		float mLowerBound;
		float mLeftBound;
		float mRightBound;
		DirectX::XMFLOAT2 mMidPoint;
	};

	using AABBManager = Isatronia::Framework::IFResourceManager<IFAABB2D>;
}