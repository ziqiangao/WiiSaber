#pragma once

#include "AnimationCallbacks.h"
#include "WireColorRGBA.h"
#include "WireColorRGB.h"
#include "WireMatrix3.h"
#include "WireVector3.h"

namespace Wire {
class Node;
class Light;
}

struct lua_State;

namespace BeatScene {

class LuaEnvironmentCallbacks : public EnvironmentAnimationCallbacks {
public:
	explicit LuaEnvironmentCallbacks(const Char *scriptPath);
	virtual ~LuaEnvironmentCallbacks();

	void Bind(Wire::Node *scene);
	void RegisterLane(UInt id, AnimationLaneKind kind);
	void RegisterGLSGroup(UInt id, const UInt *types, UInt typeCount,
		const GLSObjectRegistration *objects, UInt objectCount);
	virtual const AnimationLaneRegistration *GetLanes(UInt &count) const;
	virtual const GLSGroupRegistration *GetGLSGroups(UInt &count) const;
	static Wire::ColorRGB PrimaryColor();
	static Wire::ColorRGB SecondaryColor();
	static Wire::ColorRGB WhiteColor();
	static Wire::ColorRGB BoostPrimaryColor();
	static Wire::ColorRGB BoostSecondaryColor();

	virtual void Reset();
	virtual void GLSFloatFXCallback(UInt group, UInt id, Float value);
	virtual void GLSTransformCallback(UInt group, UInt id, Float x, Float y, Float z);
	virtual void GLSRotationCallback(UInt group, UInt id, Float x, Float y, Float z);
	virtual void GLSColourCallback(UInt group, UInt id, UInt col, Float brightness);
	virtual void FloatFXEventLaneCallback(UInt lane, Float value,
		UInt nextValue, Float timeUntilNextSeconds);
	virtual void ColourEventLaneCallback(UInt lane, Wire::ColorRGB colour, Float brightness);
	virtual void AnimationUpdate(Float deltaSeconds);

	UInt RegisterLuaNode(Wire::Node *node);
	Wire::Node *LuaNode(UInt handle);
	Wire::Node *GetScene() const;
	void MarkRenderStateDirty();
	const Wire::Vector3F &InitialPosition(UInt handle) const;
	const Wire::Matrix3F &InitialRotation(UInt handle) const;
	const Wire::Vector3F &InitialScale(UInt handle) const;
	void SetEffectLight(Float r, Float g, Float b, Bool enabled);

private:
	void CallLua(const Char *function, int arguments);

	Wire::Node *mpScene;
	Wire::Light *mpEffectLight;
	lua_State *mpLua;
	Wire::Node *mpNodes[256];
	Wire::Vector3F mInitialPositions[256];
	Wire::Matrix3F mInitialRotations[256];
	Wire::Vector3F mInitialScales[256];
	UInt mNodeCount;
	Wire::ColorRGBA mAmbientLight;
	Wire::ColorRGB mKeyLight;
	Wire::Vector3F mKeyDirection;
	Bool mRenderStateDirty;
	AnimationLaneRegistration mLanes[20];
	UInt mLaneCount;
	GLSGroupRegistration mGLSGroups[16];
	UInt mGLSGroupCount;
	Float mElapsedSeconds;
};

}
