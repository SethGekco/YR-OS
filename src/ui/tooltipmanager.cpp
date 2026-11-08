#include "ui/tooltipmanager.h"

// gamemd 0x724520 ToolTipManager::SetTimerDelay(int milliseconds)
void ToolTipManager::SetTimerDelay(int milliseconds)
{
	ToolTipDelay = milliseconds;
}

// gamemd 0x724530 ToolTipManager::SaveTimerDelay()
void ToolTipManager::SaveTimerDelay()
{
	LastToolTipDelay = ToolTipDelay;
}

// gamemd 0x724540 ToolTipManager::RestoreTimeDelay()
void ToolTipManager::RestoreTimeDelay()
{
	ToolTipDelay = LastToolTipDelay;
}

// gamemd 0x724C00 ToolTipManager::IsToolTipShowing() const
bool ToolTipManager::IsToolTipShowing() const
{
	return CurrentToolTip != nullptr;
}
