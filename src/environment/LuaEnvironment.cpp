#include "LuaEnvironment.h"

#include <lua.hpp>
#include <stdio.h>

#include "LightingUtils.h"
#include "WireLight.h"
#include "WireNode.h"
#include "WireSpatial.h"

using namespace Wire;

namespace BeatScene {

namespace {
LuaEnvironmentCallbacks *gInstance = NULL;

UInt LuaHandle(Node *node) {
	return gInstance && node ? gInstance->RegisterLuaNode(node) : 0;
}

static int LuaRegisterLane(lua_State *lua) {
	if (gInstance && lua_gettop(lua) >= 2)
		gInstance->RegisterLane(static_cast<UInt>(lua_tointeger(lua, 1)),
			lua_tointeger(lua, 2) ? ANIMATION_LANE_FLOAT_FX : ANIMATION_LANE_COLOUR);
	return 0;
}

static int LuaFindNodes(lua_State *lua) {
	const Char *name = lua_tostring(lua, 1);
	lua_newtable(lua);
	if (!gInstance || !gInstance->GetScene() || !name) return 1;
	TArray<Spatial*> matches;
	gInstance->GetScene()->FindChildren(name, matches);
	UInt count = 0;
	for (UInt i = 0; i < matches.GetQuantity(); ++i) {
		Node *node = DynamicCast<Node>(matches[i]);
		UInt handle = LuaHandle(node);
		if (!handle) continue;
		lua_pushinteger(lua, ++count);
		lua_pushinteger(lua, handle);
		lua_settable(lua, -3);
	}
	return 1;
}

static int LuaFindChild(lua_State *lua) {
	const Char *name = lua_tostring(lua, 1);
	Node *node = gInstance && gInstance->GetScene() && name
		? DynamicCast<Node>(gInstance->GetScene()->FindChild(name)) : NULL;
	lua_pushinteger(lua, LuaHandle(node));
	return 1;
}

static int LuaInitialZ(lua_State *lua) {
	Node *node = gInstance ? gInstance->LuaNode(
		static_cast<UInt>(lua_tointeger(lua, 1))) : NULL;
	lua_pushnumber(lua, node ? node->Local.GetTranslate().Z() : 0.0F);
	return 1;
}

static int LuaSetZ(lua_State *lua) {
	Node *node = gInstance ? gInstance->LuaNode(
		static_cast<UInt>(lua_tointeger(lua, 1))) : NULL;
	if (node) {
		Vector3F position = node->Local.GetTranslate();
		position.Z() = static_cast<Float>(lua_tonumber(lua, 2));
		node->Local.SetTranslate(position);
	}
	return 0;
}

static int LuaRotate(lua_State *lua) {
	UInt handle = static_cast<UInt>(lua_tointeger(lua, 1));
	Node *node = gInstance ? gInstance->LuaNode(handle) : NULL;
	if (node) {
		Vector3F axis(static_cast<Float>(lua_tonumber(lua, 2)),
			static_cast<Float>(lua_tonumber(lua, 3)),
			static_cast<Float>(lua_tonumber(lua, 4)));
		Float angle = static_cast<Float>(lua_tonumber(lua, 5)) *
			3.14159265358979323846F / 180.0F;
		Matrix3F rotation(axis, angle);
		node->Local.SetRotate(gInstance->InitialRotation(handle) * rotation);
	}
	return 0;
}

static int LuaResetNode(lua_State *lua) {
	UInt handle = static_cast<UInt>(lua_tointeger(lua, 1));
	Node *node = gInstance ? gInstance->LuaNode(handle) : NULL;
	if (node) {
		node->Local.SetTranslate(gInstance->InitialPosition(handle));
		node->Local.SetRotate(gInstance->InitialRotation(handle));
		node->Local.SetScale(gInstance->InitialScale(handle));
	}
	return 0;
}

static int LuaSetNamedLight(lua_State *lua) {
	const Char *name = lua_tostring(lua, 1);
	if (!gInstance || !name) {
		lua_pushinteger(lua, 0);
		lua_pushinteger(lua, 0);
		return 2;
	}
	ColorRGB color(static_cast<Float>(lua_tonumber(lua, 2)),
		static_cast<Float>(lua_tonumber(lua, 3)),
		static_cast<Float>(lua_tonumber(lua, 4)));
	UInt matchedNodes = 0;
	UInt changed = EnvironmentLighting::SetNamedLightColor(
		gInstance->GetScene(), name, color, &matchedNodes);
	if (changed)
		gInstance->MarkRenderStateDirty();
	lua_pushinteger(lua, matchedNodes);
	lua_pushinteger(lua, changed);
	return 2;
}

static int LuaSetEffectLight(lua_State *lua) {
	if (gInstance)
		gInstance->SetEffectLight(static_cast<Float>(lua_tonumber(lua, 1)),
			static_cast<Float>(lua_tonumber(lua, 2)),
			static_cast<Float>(lua_tonumber(lua, 3)),
			lua_toboolean(lua, 4) != 0);
	return 0;
}

static int LuaLog(lua_State *lua) {
	printf("[WiiSaber Lua] %s\n", lua_tostring(lua, 1) ? lua_tostring(lua, 1) : "");
	return 0;
}

static void LogRenderableDepth(Node *node, UInt &count, Float &minZ,
	Float &maxZ) {
	if (!node) return;
	if (node->GetRenderObject()) {
		const Float z = node->World.GetTranslate().Z();
		if (!count || z < minZ) minZ = z;
		if (!count || z > maxZ) maxZ = z;
		++count;
	}
	for (UInt i = 0; i < node->GetQuantity(); ++i)
		LogRenderableDepth(DynamicCast<Node>(node->GetChild(i)), count,
			minZ, maxZ);
}

}

LuaEnvironmentCallbacks::LuaEnvironmentCallbacks(const Char *scriptPath)
	: mpScene(NULL), mpEffectLight(NULL), mpLua(luaL_newstate()),
	  mNodeCount(0), mAmbientLight(0.05F, 0.05F, 0.05F, 1.0F),
	  mKeyLight(0.75F, 0.78F, 0.9F), mKeyDirection(0.2F, -1.0F, -0.3F),
	  mRenderStateDirty(false), mLaneCount(0), mGLSGroupCount(0),
	  mElapsedSeconds(0.0F) {
	gInstance = this;
	for (UInt i = 0; i < 256; ++i) mpNodes[i] = NULL;
	if (mpLua) {
		luaL_openlibs(mpLua);
		lua_register(mpLua, "register_lane", LuaRegisterLane);
		lua_register(mpLua, "find_nodes", LuaFindNodes);
		lua_register(mpLua, "find_child", LuaFindChild);
		lua_register(mpLua, "node_initial_z", LuaInitialZ);
		lua_register(mpLua, "node_set_z", LuaSetZ);
		lua_register(mpLua, "node_rotate_axis", LuaRotate);
		lua_register(mpLua, "node_reset", LuaResetNode);
		lua_register(mpLua, "set_named_light", LuaSetNamedLight);
		lua_register(mpLua, "set_effect_light", LuaSetEffectLight);
		lua_register(mpLua, "lua_log", LuaLog);
		if (!scriptPath || luaL_dofile(mpLua, scriptPath) != 0) {
			const Char *error = mpLua ? lua_tostring(mpLua, -1) : NULL;
			printf("[WiiSaber Lua] script load failed: %s\n",
				error ? error : (scriptPath ? scriptPath : "no script path"));
		}
	}
}

LuaEnvironmentCallbacks::~LuaEnvironmentCallbacks() {
	if (mpLua) lua_close(mpLua);
	if (gInstance == this) gInstance = NULL;
}

void LuaEnvironmentCallbacks::CallLua(const Char *function, int arguments) {
	if (!mpLua) return;
	lua_getglobal(mpLua, function);
	if (!lua_isfunction(mpLua, -1)) {
		lua_pop(mpLua, 1);
		return;
	}
	if (lua_pcall(mpLua, arguments, 0, 0) != 0) {
		const Char *error = lua_tostring(mpLua, -1);
		printf("[WiiSaber Lua] %s failed: %s\n",
			function, error ? error : "unknown error");
		lua_pop(mpLua, 1);
	}
}

UInt LuaEnvironmentCallbacks::RegisterLuaNode(Node *node) {
	if (!node) return 0;
	for (UInt i = 0; i < mNodeCount; ++i)
		if (mpNodes[i] == node) return i + 1;
	if (mNodeCount >= 256) return 0;
	UInt handle = mNodeCount++;
	mpNodes[handle] = node;
	mInitialPositions[handle] = node->Local.GetTranslate();
	mInitialRotations[handle] = node->Local.GetRotate();
	mInitialScales[handle] = node->Local.GetScale();
	return handle + 1;
}

Node *LuaEnvironmentCallbacks::LuaNode(UInt handle) {
	return handle && handle <= mNodeCount ? mpNodes[handle - 1] : NULL;
}

void LuaEnvironmentCallbacks::RegisterLane(UInt id, AnimationLaneKind kind) {
	if (mLaneCount >= 20 || id >= 20) return;
	for (UInt i = 0; i < mLaneCount; ++i)
		if (mLanes[i].id == id) { mLanes[i].kind = kind; return; }
	mLanes[mLaneCount].id = id;
	mLanes[mLaneCount++].kind = kind;
}

void LuaEnvironmentCallbacks::RegisterGLSGroup(UInt id,
	const UInt *types, UInt typeCount,
	const GLSObjectRegistration *objects, UInt objectCount) {
	if (mGLSGroupCount >= 16) return;
	GLSGroupRegistration &group = mGLSGroups[mGLSGroupCount++];
	group.id = id;
	group.typeCount = typeCount > 4 ? 4 : typeCount;
	group.objectCount = objectCount > 16 ? 16 : objectCount;
	for (UInt i = 0; i < group.typeCount; ++i) group.types[i] = types[i];
	for (UInt i = 0; i < group.objectCount; ++i) group.objects[i] = objects[i];
}

const AnimationLaneRegistration *LuaEnvironmentCallbacks::GetLanes(UInt &count) const {
	count = mLaneCount;
	return mLanes;
}

const GLSGroupRegistration *LuaEnvironmentCallbacks::GetGLSGroups(UInt &count) const {
	count = mGLSGroupCount;
	return mGLSGroups;
}

void LuaEnvironmentCallbacks::Bind(Node *scene) {
	mpScene = scene;
	if (mpScene) {
		mpScene->UpdateGS(0.0, true, false);
		UInt renderableCount = 0;
		Float minZ = 0.0F;
		Float maxZ = 0.0F;
		LogRenderableDepth(mpScene, renderableCount, minZ, maxZ);
		printf("[WiiSaber] scene render nodes: %u, world z range %.3f..%.3f\n",
			renderableCount, minZ, maxZ);
	}
	Light *light = WIRE_NEW Light(Light::LT_DIRECTIONAL);
	light->Ambient = ColorRGB(mAmbientLight.R(), mAmbientLight.G(), mAmbientLight.B());
	light->Color = mKeyLight;
	light->Direction = mKeyDirection;
	light->Direction.Normalize();
	if (mpScene) mpScene->AttachLight(light);
	mpEffectLight = WIRE_NEW Light(Light::LT_POINT);
	mpEffectLight->Position = Vector3F(0.0F, 2.6F, 5.0F);
	mpEffectLight->Color = ColorRGB::BLACK;
	mpEffectLight->Constant = 0.28F;
	mpEffectLight->Linear = 0.035F;
	mpEffectLight->Quadric = 0.004F;
	mpEffectLight->Enabled = false;
	if (mpScene) mpScene->AttachLight(mpEffectLight);
	CallLua("on_bind", 0);
}

ColorRGB LuaEnvironmentCallbacks::PrimaryColor() { return ColorRGB(0.20F, 0.48F, 1.0F); }
ColorRGB LuaEnvironmentCallbacks::SecondaryColor() { return ColorRGB(1.0F, 0.12F, 0.32F); }
ColorRGB LuaEnvironmentCallbacks::WhiteColor() { return ColorRGB(1.0F, 1.0F, 1.0F); }
ColorRGB LuaEnvironmentCallbacks::BoostPrimaryColor() { return ColorRGB(0.85F, 0.12F, 0.9F); }
ColorRGB LuaEnvironmentCallbacks::BoostSecondaryColor() { return ColorRGB(0.05F, 0.95F, 0.72F); }

void LuaEnvironmentCallbacks::Reset() {
	mRenderStateDirty = false;
	mElapsedSeconds = 0.0F;
	if (mpEffectLight) mpEffectLight->Enabled = false;
	CallLua("on_reset", 0);
}

void LuaEnvironmentCallbacks::GLSFloatFXCallback(UInt, UInt, Float) {}
void LuaEnvironmentCallbacks::GLSTransformCallback(UInt, UInt, Float, Float, Float) {}
void LuaEnvironmentCallbacks::GLSRotationCallback(UInt, UInt, Float, Float, Float) {}
void LuaEnvironmentCallbacks::GLSColourCallback(UInt, UInt, UInt, Float) {}

void LuaEnvironmentCallbacks::FloatFXEventLaneCallback(UInt lane, Float value,
	UInt nextValue, Float timeUntilNextSeconds) {
	if (!mpLua) return;
	lua_getglobal(mpLua, "on_float");
	if (!lua_isfunction(mpLua, -1)) { lua_pop(mpLua, 1); return; }
	lua_pushinteger(mpLua, lane);
	lua_pushnumber(mpLua, value);
	lua_pushinteger(mpLua, nextValue);
	lua_pushnumber(mpLua, timeUntilNextSeconds);
	if (lua_pcall(mpLua, 4, 0, 0) != 0) {
		const Char *error = lua_tostring(mpLua, -1);
		printf("[WiiSaber Lua] on_float failed: %s\n", error ? error : "unknown error");
		lua_pop(mpLua, 1);
	}
}

void LuaEnvironmentCallbacks::ColourEventLaneCallback(UInt lane,
	ColorRGB colour, Float brightness) {
	if (!mpLua) return;
	lua_getglobal(mpLua, "on_color");
	if (!lua_isfunction(mpLua, -1)) { lua_pop(mpLua, 1); return; }
	lua_pushinteger(mpLua, lane);
	lua_pushnumber(mpLua, colour.R());
	lua_pushnumber(mpLua, colour.G());
	lua_pushnumber(mpLua, colour.B());
	lua_pushnumber(mpLua, brightness);
	if (lua_pcall(mpLua, 5, 0, 0) != 0) {
		const Char *error = lua_tostring(mpLua, -1);
		printf("[WiiSaber Lua] on_color failed: %s\n", error ? error : "unknown error");
		lua_pop(mpLua, 1);
	}
}

void LuaEnvironmentCallbacks::AnimationUpdate(Float deltaSeconds) {
	mElapsedSeconds += deltaSeconds > 0.0F ? deltaSeconds : 0.0F;
	if (mpLua) {
		lua_getglobal(mpLua, "on_update");
		if (lua_isfunction(mpLua, -1)) {
			lua_pushnumber(mpLua, deltaSeconds);
			lua_pushnumber(mpLua, mElapsedSeconds);
			if (lua_pcall(mpLua, 2, 0, 0) != 0) {
				const Char *error = lua_tostring(mpLua, -1);
				printf("[WiiSaber Lua] on_update failed: %s\n",
					error ? error : "unknown error");
				lua_pop(mpLua, 1);
			}
		} else lua_pop(mpLua, 1);
	}
	if (mRenderStateDirty && mpScene) {
		mpScene->UpdateRS();
		mRenderStateDirty = false;
	}
}

Node *LuaEnvironmentCallbacks::GetScene() const { return mpScene; }
void LuaEnvironmentCallbacks::MarkRenderStateDirty() { mRenderStateDirty = true; }
const Vector3F &LuaEnvironmentCallbacks::InitialPosition(UInt handle) const {
	return mInitialPositions[handle - 1];
}
const Matrix3F &LuaEnvironmentCallbacks::InitialRotation(UInt handle) const {
	return mInitialRotations[handle - 1];
}
const Vector3F &LuaEnvironmentCallbacks::InitialScale(UInt handle) const {
	return mInitialScales[handle - 1];
}
void LuaEnvironmentCallbacks::SetEffectLight(Float r, Float g, Float b, Bool enabled) {
	if (!mpEffectLight) return;
	mpEffectLight->Color = ColorRGB(r, g, b);
	mpEffectLight->Enabled = enabled;
}

}
