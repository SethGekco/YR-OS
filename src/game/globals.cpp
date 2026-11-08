#include "game/globals.h"

namespace Unsorted {

int CurrentFrame = 0;
bool IsReadingAudioFile = false;
int ScenarioInit = 0;
bool ArmageddonMode = false;
bool BuildOffAlly = false;

} // namespace Unsorted

namespace Game {

bool IsActive = false;
unsigned long long (*AudioGetTimeCallback)() = nullptr;

} // namespace Game
