#pragma once
#include <iostream>
#include <map>
#include "IFMemory.h"
#include "DDApp.h"
#include "Animation.h"
#include "Image.h"

namespace Isatronia::Sprite
{
	using std::map;
	using std::string;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::Image;

	enum class FacingDirection
	{
		// 2D
		left,
		right,
		// 3D
		east,
		west,
		south,
		north,
	};

	enum class SpriteState
	{
		beforeCreate,
		created,
		beforeDestroy,
	};

	class Sprite
	{
		//------------------------------------------------------------------------------
		// Methods
		//------------------------------------------------------------------------------
	public:
		Sprite();
		Sprite(const std::string& path);
		Sprite(Sprite& _S) = delete;
		Sprite(Sprite&& _S) noexcept;
		~Sprite();

		void operator=(Sprite&&) noexcept;

		Framework::ObserverPtr<Image> getRenderingTarget();

		void setRenderingMode(Isatronia::Windows::PixelPlotMode);
		Isatronia::Windows::PixelPlotMode getRenderingMode();

		void setCurrentAnimClip(std::string);
		void finalize();
		void loadSpriteFromFile(const std::filesystem::path path);
		//------------------------------------------------------------------------------
		// Member
		//------------------------------------------------------------------------------
	private:
		Isatronia::Windows::PixelPlotMode mPlotMode;
		std::unordered_map<string, Framework::ObserverPtr<Animation>> mAnimList;
		SpriteState mState;
		std::string mAnimationIndex;
	};

	//------------------------------------------------------------------------------
	// helping functions
	//------------------------------------------------------------------------------
}