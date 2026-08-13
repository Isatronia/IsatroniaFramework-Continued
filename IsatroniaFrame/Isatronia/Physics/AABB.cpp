#include "AABB.h"

namespace Isatronia::Physics
{
	IFAABB2D::IFAABB2D(float leftBound, float upperBound, float rightBound, float lowerBound)
	{
		mId = 0;
		mLeftBound = leftBound;
		mUpperBound = upperBound;
		mRightBound = rightBound;
		mLowerBound = lowerBound;
		updateMidPoint();
	}
	IFAABB2D::IFAABB2D(const IFAABB2D&& _A) noexcept
	{
		mId = _A.mId;
		mUpperBound = _A.mUpperBound;
		mLowerBound = _A.mLowerBound;
		mLeftBound = _A.mLeftBound;
		mRightBound = _A.mRightBound;
		updateMidPoint();
	}
	IFAABB2D::IFAABB2D(const IFAABB2D& _A)
	{
		mId = _A.mId;
		mUpperBound = _A.mUpperBound;
		mLowerBound = _A.mLowerBound;
		mLeftBound = _A.mLeftBound;
		mRightBound = _A.mRightBound;
		updateMidPoint();
	}
	IFAABB2D::IFAABB2D(RECT _R)
	{
		mId = 0;
		mUpperBound = static_cast<float>( _R.top );
		mLowerBound = static_cast<float>( _R.bottom );
		mLeftBound = static_cast<float>( _R.left );
		mRightBound = static_cast<float>( _R.right );
		updateMidPoint();
	}
	IFAABB2D::IFAABB2D()
	{
		initialize();
	}
	void IFAABB2D::initialize()
	{
		mId = 0;
		mUpperBound = 0.0f;
		mLowerBound = 0.0f;
		mLeftBound = 0.0f;
		mRightBound = 0.0f;
		updateMidPoint();
	}
	void IFAABB2D::finalize()
	{
		mId = 0;
		mUpperBound = 0.0f;
		mLowerBound = 0.0f;
		mLeftBound = 0.0f;
		mRightBound = 0.0f;
		updateMidPoint();
	}
	bool IFAABB2D::isIntersect(const IFAABB2D& _A) const
	{
		// Vertical check
		if ( mUpperBound < _A.mUpperBound && _A.mUpperBound < mLowerBound 
			|| mUpperBound < _A.mLowerBound && _A.mLowerBound < mLowerBound  )
		{
			// Horizontal check
			if ( mLeftBound < _A.mLeftBound && _A.mLeftBound < mRightBound
				|| mLeftBound < _A.mRightBound && _A.mRightBound < mRightBound )
			{
				return true;
			}
		}
		return false;
	}

	bool IFAABB2D::isAABBInside(const IFAABB2D& _A) const
	{
		if ( mUpperBound <= _A.mUpperBound && mLowerBound >= _A.mLowerBound
			&& mLeftBound <= _A.mLeftBound && mRightBound >= _A.mRightBound )
		{
			return true;
		}
		return false;
	}

	void IFAABB2D::setBounds(const IFAABB2D& _A)
	{
		mUpperBound = _A.mUpperBound;
		mLowerBound = _A.mLowerBound;
		mLeftBound = _A.mLeftBound;
		mRightBound = _A.mRightBound;
		updateMidPoint();
	}

	void IFAABB2D::setBounds(const RECT& _R)
	{
		mUpperBound = static_cast<float>( _R.top );
		mLowerBound = static_cast<float>( _R.bottom );
		mLeftBound = static_cast<float>( _R.left );
		mRightBound = static_cast<float>( _R.right );
		updateMidPoint();
		return;
	}

	void IFAABB2D::setId(const size_t id)
	{
		mId = id;
		return;
	}

	IFAABB2D& IFAABB2D::operator=(const IFAABB2D& _A)
	{
		// TODO: insert return statement here
		return operator=(std::move(_A));
	}

	IFAABB2D& IFAABB2D::operator=(const IFAABB2D&& _A)
	{
		// TODO: insert return statement here
		if ( mId ) AABBManager::release(mId);
		mId = _A.mId;
		mUpperBound = _A.mUpperBound;
		mLowerBound = _A.mLowerBound;
		mLeftBound = _A.mLeftBound;
		mRightBound = _A.mRightBound;
		updateMidPoint();
		return *this;
	}

	DirectX::XMFLOAT2 IFAABB2D::operator+(const DirectX::XMFLOAT2 _F)
	{
		mUpperBound += _F.y;
		mLowerBound += _F.y;
		mLeftBound += _F.x;
		mRightBound += _F.x;
		return DirectX::XMFLOAT2(mUpperBound, mLowerBound);
	}

	DirectX::XMFLOAT2 IFAABB2D::operator+(const POINT _P)
	{
		return operator+(DirectX::XMFLOAT2(static_cast<float>( _P.x ), static_cast<float>( _P.y )));
	}

	std::array<Framework::obs_ptr<IFAABB2D>, 4> IFAABB2D::splitIntoQuadrants()
	{
		auto res = std::array<Framework::obs_ptr<IFAABB2D>, 4>();
		size_t rid[4];
		for ( __int32 i = 0; i < 4; ++i )
		{
			rid[i] = AABBManager::alloc();
		}
		for ( __int32 i = 0; i < 4; ++i )
		{
			res[i] = AABBManager::get(rid[i]);
			if ( 0 == i )
			{
				*res[i] = IFAABB2D(mLeftBound, mUpperBound, mMidPoint.x, mMidPoint.y);
			}
			if ( 1 == i )
			{
				*res[i] = IFAABB2D(mMidPoint.x, mUpperBound, mRightBound, mMidPoint.y);
			}
			if ( 2 == i )
			{
				*res[i] = IFAABB2D(mLeftBound, mMidPoint.y, mMidPoint.x, mLowerBound);
			}
			if ( 3 == i )
			{
				*res[i] = IFAABB2D(mMidPoint.x, mMidPoint.y, mRightBound, mLowerBound);
			}
			res[i]->mId = rid[i];
		}
		return res;
	}

	RECT IFAABB2D::getRenderingRECT() const
	{
		//LONG Xlen = std::abs(mRightBound - mLeftBound);
		//LONG Ylen = std::abs(mLowerBound - mUpperBound);
		//LONG LeftBound = static_cast<LONG>( mMidPoint.x ) - ( Xlen >> 1 );
		//LONG UpperBound = static_cast<LONG>( mMidPoint.y ) - ( Ylen >> 1 );
		return { static_cast<LONG> ( mLeftBound ),static_cast<LONG>( mUpperBound ) , static_cast<LONG>( mRightBound ), static_cast<LONG> ( mLowerBound ) };
	}
}
