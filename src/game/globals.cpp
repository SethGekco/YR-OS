#include "game/globals.h"

#include "runtime/timer.h"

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
bool DrawMPDebugStats = false;
Vector3D<float> VoxelLightSource{};

} // namespace Unsorted

namespace Game {

namespace Network {
int MaxAhead = 0;
int RequestedFPS = 0;
int FrameSendRate = 0;
int DebugView = 0;
bool AbnormalEnd = false;
int LatencyFudge = 0;
bool UseRouteServer = false;
unsigned RouteResponse = 0;
int PlayerFrames[8] = {};
unsigned ConnectionRouteResponse[8] = {};
unsigned LastEventAge = 0xFFFFFFFFu;
int FrameSyncCount = 0;
int FrameSyncStart = 0;
} // namespace Network

CDTimerClass FrameDelayTimer;
int FrameDelayLeft = 0;

bool IsActive = false;
bool ScenarioStarted = false;
AbstractClass * ScenarioParticleSystem = nullptr;
unsigned long long (*AudioGetTimeCallback)() = nullptr;
int RequiredCD = -1;
void * hWnd = nullptr;
void * hInstance = nullptr; // 0xB732F0
unsigned Savegame_Magic = 0x2B898; // 0x83D560
int ShutdownState = 0;
unsigned long ActiveObjectRegistration = 0xFFFFFFFFul;
ApplicationObject Application;
SHPStruct * MouseShape = nullptr;
bool MouseShapeAllocated = false;
Surface * TileSurface = nullptr; // 0x8872FC
WideChar NetworkText[20] = {};   // 0xA8D610

} // namespace Game
