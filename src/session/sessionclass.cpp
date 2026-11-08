#include "session/sessionclass.h"

// gamemd 0x69BBE0 SessionClass::IsInGameFrameActive() const
bool SessionClass::IsInGameFrameActive() const
{
	return InGameFrameActive;
}
