#include <stdio.h>
#include <string.h>
#include <math.h>
#include <malloc.h>
#include <asndlib.h>
#include <ogc/conf.h>
#include <ogc/system.h>
#include <wiiuse/wpad.h>
#include "oggplayer.h"
#include "WireApplication.h"
#include "WireCuller.h"
#include "WireCamera.h"
#include "WireRenderer.h"
#include "WireNode.h"
class PhysicsWorld;
#include "Importer.h"
#include "AnimationCallbacks.h"
#include "LuaEnvironment.h"
#include "BeatmapLights.h"

using namespace Wire;

class WiiSaber : public WIREAPPLICATION {
	WIRE_DECLARE_INITIALIZE;
	typedef WIREAPPLICATION Parent;

public:
	WiiSaber()
		: WIREAPPLICATION(ColorRGBA(0.015F, 0.02F, 0.06F, 1.0F),
			"WiiSaber", 0, 0, 640, 480, true, true),
		  mpAnimationCallbacks(NULL), mpSongData(NULL), mSongSize(0),
		  mAudioInitialized(false), mSongStarted(false), mAudioElapsed(0.0F) {}

	virtual Bool OnInitialize();
	virtual void OnIdle();
	virtual void OnTerminate();

private:
	NodePtr mspScene;
	CameraPtr mspCamera;
	Culler mCuller;
	Double mStartTime;
	Double mLastCameraUpdate;
	static const Float kBeatmapBpm;
	static const Char *kBeatmapPath;
	static const Char *kEnvironmentName;
	BeatScene::LuaEnvironmentCallbacks *mpAnimationCallbacks;
	void *mpSongData;
	s32 mSongSize;
	Bool mAudioInitialized;
	Bool mSongStarted;
	Float mAudioElapsed;
};

WIRE_APPLICATION(WiiSaber);
WIRE_REGISTER_INITIALIZE(WiiSaber);

const Float WiiSaber::kBeatmapBpm = 175.0F;
const Char *WiiSaber::kBeatmapPath = "sd:/apps/wiisaber/Assets/maps/Pika Girl/HardStandard.dat";
const Char *WiiSaber::kEnvironmentName = "DefaultEnvironment";

static Bool LoadSong(const Char *path, void **songData, s32 *songSize) {
	FILE *file = fopen(path, "rb");
	if (!file) {
		printf("[WiiSaber] song file missing: %s\n", path);
		return false;
	}
	if (fseek(file, 0, SEEK_END) != 0) {
		fclose(file);
		printf("[WiiSaber] song seek failed: %s\n", path);
		return false;
	}
	const long length = ftell(file);
	if (length <= 0 || length > 0x7fffffffL || fseek(file, 0, SEEK_SET) != 0) {
		fclose(file);
		printf("[WiiSaber] invalid song size: %s\n", path);
		return false;
	}
	void *data = memalign(32, static_cast<size_t>(length));
	if (!data) {
		fclose(file);
		printf("[WiiSaber] song allocation failed: %s (%ld bytes)\n", path, length);
		return false;
	}
	if (fread(data, 1, static_cast<size_t>(length), file) !=
		static_cast<size_t>(length)) {
		free(data);
		fclose(file);
		printf("[WiiSaber] song read failed: %s\n", path);
		return false;
	}
	fclose(file);
	*songData = data;
	*songSize = static_cast<s32>(length);
	return true;
}

static Float GetDisplayAspectRatio() {
	return CONF_GetAspectRatio() == CONF_ASPECT_16_9
		? (16.0F / 9.0F) : (4.0F / 3.0F);
}

Bool WiiSaber::OnInitialize() {
	// Send stdout/stderr (including the startup diagnostics) to Dolphin's
	// OSReport log so printf output is visible while running under Dolphin.
	SYS_STDIO_Report(true);
	if (!Parent::OnInitialize()) return false;

	Char environmentDirectory[512];
	Char scenePath[512];
	Char scriptPath[512];
	strcpy(environmentDirectory, "sd:/apps/wiisaber/Assets/environments/");
	strcat(environmentDirectory, kEnvironmentName);
	strcat(environmentDirectory, "/");
	strcpy(scenePath, environmentDirectory);
	strcat(scenePath, kEnvironmentName);
	strcat(scenePath, ".xml");
	strcpy(scriptPath, environmentDirectory);
	strcat(scriptPath, kEnvironmentName);
	strcat(scriptPath, ".lua");
	GetRenderer()->SetClearColor(ColorRGBA(0.015F, 0.02F, 0.06F, 1.0F));
	Importer importer(environmentDirectory);
	FILE *sceneFile = fopen(scenePath, "rb");
	if (sceneFile) {
		fclose(sceneFile);
		Char sceneFileName[64];
		sprintf(sceneFileName, "%s.xml", kEnvironmentName);
		mspScene = importer.LoadSceneFromXml(sceneFileName);
		printf("[WiiSaber] scene import: %s\n", mspScene ? "succeeded" : "failed");
	} else printf("[WiiSaber] environment scene missing: %s\n", scenePath);
	if (!mspScene) {
		return false;
	}
	mpAnimationCallbacks = new BeatScene::LuaEnvironmentCallbacks(scriptPath);
	mpAnimationCallbacks->Bind(mspScene);
	mpAnimationCallbacks->Reset();
	BeatScene::LoadBeatmapCallbacks(kBeatmapPath,
		*mpAnimationCallbacks,
		BeatScene::LuaEnvironmentCallbacks::PrimaryColor(),
		BeatScene::LuaEnvironmentCallbacks::SecondaryColor(),
		BeatScene::LuaEnvironmentCallbacks::WhiteColor(),
		BeatScene::LuaEnvironmentCallbacks::BoostPrimaryColor(),
		BeatScene::LuaEnvironmentCallbacks::BoostSecondaryColor());
	BeatScene::StartBeatmapCallbacks();
	Char audioPath[512];
	if (!BeatScene::ResolveBeatmapAudioPath(kBeatmapPath, audioPath,
		sizeof(audioPath))) {
		printf("[WiiSaber] song filename not found in map Info.dat\n");
	} else if (LoadSong(audioPath, &mpSongData, &mSongSize)) {
		ASND_Init();
		mAudioInitialized = true;
		if (PlayOgg(mpSongData, mSongSize, 0, OGG_ONE_TIME) != 0) {
			printf("[WiiSaber] Ogg playback failed: %s\n", audioPath);
			ASND_End();
			mAudioInitialized = false;
			free(mpSongData);
			mpSongData = NULL;
			mSongSize = 0;
		} else {
			mSongStarted = true;
			printf("[WiiSaber] playing song: %s\n", audioPath);
		}
	}

	mspScene->UpdateRS();
	mspScene->Bind(GetRenderer());
	mspScene->WarmUpRendering(GetRenderer());

	Vector3F location(0.0F, 2.5F, 0.0F);
	Vector3F direction(0.0F, 0.0F, 1.0F);
	direction.Normalize();
	Vector3F up(0.0F, 1.0F, 0.0F);
	mspCamera = WIRE_NEW Camera(location, direction, up);
	const Float displayAspect = GetDisplayAspectRatio();
	printf("[WiiSaber] display aspect compensation: %.3f\n", displayAspect);
	mspCamera->SetFrustum(55.0F, displayAspect, 0.1F,
		1000.0F);
	mCuller.SetCamera(mspCamera);
	mStartTime = System::GetTime();
	mLastCameraUpdate = mStartTime;
	return true;
}

void WiiSaber::OnIdle() {
	const Double time = System::GetTime();
	Float deltaTime = static_cast<Float>(time - mLastCameraUpdate);
	if (deltaTime > 0.1F) deltaTime = 0.1F;
	mLastCameraUpdate = time;

	// D-pad moves relative to the camera; 1/2 turn; A/B rise and descend.
	const u32 buttons = WPAD_ButtonsHeld(WPAD_CHAN_0);
	const Float moveSpeed = 5.0F * deltaTime;
	const Float turnSpeed = 1.8F * deltaTime;
	Vector3F location = mspCamera->GetLocation();
	Vector3F direction = mspCamera->GetDVector();
	Vector3F up = mspCamera->GetUVector();
	Vector3F right = mspCamera->GetRVector();

	if (buttons & WPAD_BUTTON_UP) location += direction * moveSpeed;
	if (buttons & WPAD_BUTTON_DOWN) location -= direction * moveSpeed;
	if (buttons & WPAD_BUTTON_RIGHT) location += right * moveSpeed;
	if (buttons & WPAD_BUTTON_LEFT) location -= right * moveSpeed;
	if (buttons & WPAD_BUTTON_A) location += Vector3F::UNIT_Y * moveSpeed;
	if (buttons & WPAD_BUTTON_B) location -= Vector3F::UNIT_Y * moveSpeed;

	Float turn = 0.0F;
	if (buttons & WPAD_BUTTON_2) turn += turnSpeed;
	if (buttons & WPAD_BUTTON_1) turn -= turnSpeed;
	if (turn != 0.0F) {
		const Float cosine = cosf(turn);
		const Float sine = sinf(turn);
		const Float directionX = direction.X();
		const Float directionZ = direction.Z();
		const Float rightX = right.X();
		const Float rightZ = right.Z();
		direction.X() = cosine * directionX + sine * directionZ;
		direction.Z() = -sine * directionX + cosine * directionZ;
		right.X() = cosine * rightX + sine * rightZ;
		right.Z() = -sine * rightX + cosine * rightZ;
		mspCamera->SetFrame(location, direction, up, right);
	} else {
		mspCamera->SetLocation(location);
	}

	const s32 audioTime = mSongStarted ? GetTimeOgg() : -1;
	if (audioTime >= 0) mAudioElapsed = audioTime / 1000.0F;
	const Float elapsed = mSongStarted ? mAudioElapsed
		: static_cast<Float>(time - mStartTime);
	BeatScene::UpdateBeatmapCallbacks(*mpAnimationCallbacks, elapsed, kBeatmapBpm);
	mpAnimationCallbacks->AnimationUpdate(deltaTime);
	mspScene->UpdateGS(time);
	mCuller.ComputeVisibleSet(mspScene);

	GetRenderer()->ClearBuffers();
	GetRenderer()->PreDraw(mspCamera);
	GetRenderer()->Draw(mCuller.GetVisibleSets());
	GetRenderer()->PostDraw();
	GetRenderer()->DisplayBackBuffer();
}

void WiiSaber::OnTerminate() {
	if (mspScene) mspScene->Unbind(GetRenderer());
	if (mAudioInitialized) {
		StopOgg();
		ASND_End();
		mAudioInitialized = false;
	}
	mSongStarted = false;
	free(mpSongData);
	mpSongData = NULL;
	mSongSize = 0;
	delete mpAnimationCallbacks;
	mpAnimationCallbacks = NULL;
	mspCamera = NULL;
	mspScene = NULL;
}
