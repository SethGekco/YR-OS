#include "game/globals.h"

#include "runtime/pending.h"

namespace Unsorted {

int CurrentFrame = 0;
unsigned RecordingFlag = 0;
int LevelHeight = 104;
int BridgeHeight = 4 * 104;
bool IsReadingAudioFile = false;
int ScenarioInit = 0;
bool ArmageddonMode = false;
bool BuildOffAlly = false;
bool SWAllowed = false;
bool Crates = false;
int CurrentSWType = 0;
bool MCVRedeploy = false;
bool VPLRead = false;
int BarrelTurretFacingBias = 28;
bool ShowTurretAnimWithBarrel = true;
bool UserInputLocked = false;
bool TacticalActive = false;
bool EnableMPDebug = false;
Vector3D<float> VoxelLightSource{};

// pending 0x55F1E0 DrawMPDebugInfo() (?)
void DrawMPDebugInfo()
{
	Pending::Call<void>(0x55F1E0);
}

} // namespace Unsorted

namespace Game {

namespace Network {
int MaxAhead = 0;
int RequestedFPS = 0;
} // namespace Network

bool IsActive = false;
bool ScenarioStarted = false;
AbstractClass * ScenarioParticleSystem = nullptr;
unsigned long long (*AudioGetTimeCallback)() = nullptr;
int RequiredCD = -1;
void * hWnd = nullptr;
int ShutdownState = 0;
unsigned long ActiveObjectRegistration = 0xFFFFFFFFul;
ApplicationObject Application;
SHPStruct * MouseShape = nullptr;
bool MouseShapeAllocated = false;

} // namespace Game
