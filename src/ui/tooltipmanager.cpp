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

// gamemd 0x724510 ToolTipManager::GetTimerDelay()
int ToolTipManager::GetTimerDelay() const
{
	return ToolTipDelay;
}

// gamemd 0x724550 ToolTipManager::GetLifeTime()
int ToolTipManager::GetLifeTime() const
{
	return ToolTipLifeTime;
}

// gamemd 0x724560 ToolTipManager::SetLifeTime(int)
void ToolTipManager::SetLifeTime(int milliseconds)
{
	ToolTipLifeTime = milliseconds;
}

// gamemd 0x724570 ToolTipManager::GetToolTipCount()
int ToolTipManager::GetToolTipCount() const
{
	return ToolTips.Count;
}
