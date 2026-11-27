#include "game/globals.h"

#include "game/applicationclass.h"
#include "game/initialvalues.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "session/sessionclass.h"

namespace Unsorted {

int CurrentFrame = 0;
unsigned RecordingFlag = 0;
int LevelHeight = 104;
int BridgeHeight = 4 * 104;
bool IsReadingAudioFile = false;
int ScenarioInit = 0;
bool ArmageddonMode = false;
// The game options the executable keeps in SessionClass::Config
// (0xA8B261, 0xA8B263, 0xA8B264, 0xA8B320) are names for those bytes, not
// copies (wave 23b): the lobby writes the session's, the game reads these.
bool & BuildOffAlly = SessionClass::Instance.Config.BuildOffAlly;
bool & SWAllowed = SessionClass::Instance.Config.SWAllowed;
bool & Crates = SessionClass::Instance.Config.Crates;
int CurrentSWType = 0;
bool & MCVRedeploy = SessionClass::Instance.Config.MCVRedeploy;
bool VPLRead = false;
int BarrelTurretFacingBias = 28;
bool ShowTurretAnimWithBarrel = true;
bool UserInputLocked = false;
bool TacticalActive = false;
bool EnableMPDebug = false;
bool DrawMPDebugStats = false;
Vector3D<float> VoxelLightSource{};
int TechLevel = 10; // 0x822CF4, from the data section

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
unsigned MainThreadId = 0; // 0xB730E8
unsigned Savegame_Magic = 0x2B898; // 0x83D560
int ShutdownState = 0;
unsigned long ActiveObjectRegistration = 0xFFFFFFFFul;
// gamemd 0x429200 Application initializer (?)
ApplicationClass Application; // 0x89A29C: the vtable only
SHPStruct * MouseShape = nullptr;
bool MouseShapeAllocated = false;
Surface * TileSurface = nullptr; // 0x8872FC
DynamicVectorClass<unsigned long> & COMClasses = InitialValues::Game_COMClasses; // 0xB0BC88
unsigned long ApplicationRegistration = 0; // 0xB0BCEC
void * AppMutex = nullptr;       // 0xB0BCE4
void * AutoPlayMutex = nullptr;  // 0xB0BCE8
Surface * UnusedSurface = nullptr; // 0x887320
WideChar NetworkText[20] = {};   // 0xA8D610

} // namespace Game
