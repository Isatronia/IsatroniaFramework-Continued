#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

#include "IFMemory.h"
#include "../Rendering/RenderTypes.h"
#include "Animation.h"
#include "Image.h"

namespace Isatronia::Sprite
{
	using std::string;
	using Isatronia::Resource::Animation;
	using Isatronia::Resource::Image;

	struct SpriteLoadResult;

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
		Sprite(Sprite& _S) = delete;
		Sprite(Sprite&& _S) noexcept;
		~Sprite();

		void operator=(Sprite&&) noexcept;

		void apply(SpriteLoadResult&& result);
		void loadSpriteFromFile(const std::filesystem::path path);

		Framework::ObserverPtr<Image> getRenderingTarget();

		void setRenderingMode(Isatronia::Rendering::ScaleMode);
		Isatronia::Rendering::ScaleMode getRenderingMode();

		void setCurrentAnimClip(std::string);
		void finalize();

		Framework::ObserverPtr<Animation> inline getAnimObsPtr(string& _I) { return Resource::AnimationManager::get(mAnimList[_I]); }
		//------------------------------------------------------------------------------
		// Member
		//------------------------------------------------------------------------------
	private:
		void releaseAnimations();

		Isatronia::Rendering::ScaleMode mPlotMode;
		std::unordered_map<string, size_t> mAnimList;
		SpriteState mState;
		std::string mAnimationIndex;
	};

	//------------------------------------------------------------------------------
	// helping functions
	//------------------------------------------------------------------------------
}