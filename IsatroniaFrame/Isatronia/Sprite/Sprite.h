#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>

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
		Sprite() = default;
		Sprite(Sprite&& other);
		Sprite& operator=(Sprite&& other) noexcept;

		void apply(SpriteLoadResult result);
		Memory::Handle<Image> getRenderingTarget() const;
		Memory::Handle<Animation> getAnimation(const string& name) const;
		Memory::Handle<Animation> setCurrentAnimClip(string name);
		void setRenderingMode(Rendering::ScaleMode mode) { mPlotMode = mode; }
		Rendering::ScaleMode getRenderingMode() const { return mPlotMode; }

	private:
		Rendering::ScaleMode mPlotMode = Rendering::ScaleMode::Fixed;
		std::unordered_map<string, Memory::Handle<Animation>> mAnimList;
		string mAnimationIndex;
	};
}
