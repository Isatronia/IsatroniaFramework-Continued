#pragma once
#include <iostream>
#include <map>
#include "IFMemory.h"
#include "../Rendering/RenderTypes.h"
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

		void setRenderingMode(Isatronia::Rendering::ScaleMode);
		Isatronia::Rendering::ScaleMode getRenderingMode();

		void setCurrentAnimClip(std::string);
		void finalize();
		void loadSpriteFromFile(const std::filesystem::path path);

		Framework::ObserverPtr<Animation> inline getAnimObsPtr(string& _I) { return Resource::AnimationManager::get(mAnimList[_I]); }
		//------------------------------------------------------------------------------
		// Member
		//------------------------------------------------------------------------------
	private:
		Isatronia::Rendering::ScaleMode mPlotMode;
		std::unordered_map<string, size_t> mAnimList;
		SpriteState mState;
		std::string mAnimationIndex;
	};

	//------------------------------------------------------------------------------
	// helping functions
	//------------------------------------------------------------------------------
}
