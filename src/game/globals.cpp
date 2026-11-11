#include "game/globals.h"

namespace Unsorted {

int CurrentFrame = 0;
int LevelHeight = 104;
int BridgeHeight = 4 * 104;
bool IsReadingAudioFile = false;
int ScenarioInit = 0;
bool ArmageddonMode = false;
bool BuildOffAlly = false;
bool SWAllowed = false;

} // namespace Unsorted

namespace Game {

bool IsActive = false;
bool ScenarioStarted = false;
AbstractClass * ScenarioParticleSystem = nullptr;
unsigned long long (*AudioGetTimeCallback)() = nullptr;
int RequiredCD = -1;
void * hWnd = nullptr;

} // namespace Game
