#include "game/globals.h"

#include "game/applicationclass.h"
#include "game/initialvalues.h"
#include "platform/time.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "map/mouseclass.h"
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
int & CurrentSWType = MouseClass::Instance.CurrentSWTypeIndex; // 0x8809A0, +0x11B8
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
// gamemd 0x40D200 Unsorted::Unknown_87F7B8 initializer (?)
// gamemd 0x40D220 Unsorted::Unknown_87F7B8 exit routine (?)
void * Unknown_87F7B8 = nullptr; // 0x87F7B8

// (?) What the exit routine 0x40D220 does: an interface held in the word
// is released through its third slot (IUnknown::Release, +0x08). Nothing
// in the executable stores one, so the word is null at exit and nothing
// happens. Named by behavior.
void Release_Unknown_87F7B8()
{
	if (Unknown_87F7B8 != nullptr) {
		static_cast<Unknown87F7B8Interface *>(Unknown_87F7B8)->Release();
	}
}

namespace {

// The routine run at process exit, as the CRT's atexit list runs 0x40D220.
struct Unknown87F7B8Exit
{
	~Unknown87F7B8Exit() { Release_Unknown_87F7B8(); }
} const Unknown87F7B8AtExit;

} // namespace
// gamemd 0x683280 Unsorted::Unknown_B05478 initializer (?)
// gamemd 0x6832B0 Unsorted::Unknown_B05478 exit routine (?)
// The timer started on the system clock with no time left; the clock word
// is not written. Its exit routine (0x6832B0) is a lone ret.
CDTimerClass Unknown_B05478{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0xB05478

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
// gamemd 0x646D90 Game::Network::FrameSyncStart initializer (?)
// gamemd 0x646DB0 Game::Network::FrameSyncStart exit routine (?)
// The system timer's reading at start-up (the word after it, the clock
// object, is not written); its exit routine 0x646DB0 is a lone ret.
int FrameSyncStart = static_cast<int>(SystemTimer::GetTime());
} // namespace Network

// gamemd 0x40EB90 Game::FrameDelayTimer initializer (?)
// gamemd 0x40EBC0 Game::FrameDelayTimer exit routine (?)
// The timer started on timeGetTime (0x5D5890, in milliseconds) with no
// time left; then the clock word's constructor (MillisecondClock, 0x5D5870:
// timeBeginPeriod(1)), whose destructor (0x5D5880) the exit routine
// 0x40EBC0 runs. Modelling: the clock word is not an object here (nothing
// to ask on the host).
CDTimerClass FrameDelayTimer{static_cast<int>(Platform_TimeGetTime()), 0, 0}; // 0x887328
int FrameDelayLeft = 0;

bool IsActive = false;
bool ScenarioStarted = false;
AbstractClass * ScenarioParticleSystem = nullptr;
unsigned long long (*AudioGetTimeCallback)() = nullptr; // 0x87E848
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
