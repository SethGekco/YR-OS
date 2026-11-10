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

#include "text/stringtable.h"

// gamemd 0x6D1810 ToolTip::ToolTip()
ToolTip::ToolTip()
	: GadgetID(0), Bounds{0, 0, 0, 0}, Text(nullptr), Unknown_18(false)
{
}

// Slot 1; vtable-only body in the original.
// gamemd 0x724AA0 ToolTipManager::Update(ToolTipManagerData&) (?)
bool ToolTipManager::Update(ToolTipManagerData & from)
{
	(void)from;
	return true;
}

// Slot 2.
// gamemd 0x724AB0 ToolTipManager::MarkToRedraw(ToolTipManagerData&) (?)
// The argument is not looked at: the manager's own rectangle is zeroed (the
// text stays) and the tip forgotten.
void ToolTipManager::MarkToRedraw(ToolTipManagerData & from)
{
	(void)from;
	CurrentToolTipData.Dimension.X = 0;
	CurrentToolTipData.Dimension.Y = 0;
	CurrentToolTipData.Dimension.Width = 0;
	CurrentToolTipData.Dimension.Height = 0;
	CurrentToolTip = nullptr;
}

// Slot 3.
// gamemd 0x724B80 ToolTipManager::Draw(bool) (?)
// The flag is compared with 1, not tested for nonzero.
void ToolTipManager::Draw(bool onSidebar)
{
	if (onSidebar) {
		Process();
	}
	if (CurrentToolTip != nullptr) {
		DrawText(CurrentToolTipData);
	}
}

// Slot 4.
// gamemd 0x724BB0 ToolTipManager::DrawText(ToolTipManagerData&) (?)
// Only the compiled-out debug print "ToolTip: %s" of the text (0x4068E0, a
// bare ret) is here.
void ToolTipManager::DrawText(ToolTipManagerData & from)
{
	(void)from;
}

// Slot 5.
// gamemd 0x724BD0 ToolTipManager::GetToolTipText(unsigned int) (?)
WideChar const * ToolTipManager::GetToolTipText(unsigned id)
{
	(void)id;
	return nullptr;
}

// gamemd 0x724A30 ToolTipManager::FindFromPosition(Point2D&)
ToolTip * ToolTipManager::FindFromPosition(Point2D const & point) const
{
	for (int i = 0; i < ToolTips.Count; ++i) {
		ToolTip const * tip = ToolTips.Items[i];
		if (tip->Bounds.X <= point.X && point.X <= tip->Bounds.Width + tip->Bounds.X
			&& tip->Bounds.Y <= point.Y && point.Y <= tip->Bounds.Height + tip->Bounds.Y) {
			return ToolTips.Items[i];
		}
	}
	return nullptr;
}

// gamemd 0x724AD0 ToolTipManager::Process()
bool ToolTipManager::Process()
{
	ToolTip * tip = CurrentToolTip;
	if (tip == nullptr) {
		return false;
	}
	WideChar const * text;
	if (tip->Text == nullptr) {
		text = GetToolTipText(tip->GadgetID);
	} else {
		text = StringTable::LoadString(tip->Text, nullptr, "D:\\ra2mdpost\\ToolTip.cpp", 0x233);
	}
	// wcslen(text) != 0.
	if (text != nullptr && text[0] != 0) {
		// wcsncpy(HelpText, text, 0x100): up to 256 units, zero-padded; a
		// longer text is left without its terminator, as in the original.
		int i = 0;
		for (; i < 0x100 && text[i] != 0; ++i) {
			CurrentToolTipData.HelpText[i] = text[i];
		}
		for (; i < 0x100; ++i) {
			CurrentToolTipData.HelpText[i] = 0;
		}
		// The tip goes where the mouse is; the size is left as it was.
		CurrentToolTipData.Dimension.Y = CurrentMousePosition.Y;
		CurrentToolTipData.Dimension.X = CurrentMousePosition.X;
		if (!Update(CurrentToolTipData)) {
			CurrentToolTipData.Dimension.X = 0;
			CurrentToolTipData.Dimension.Y = 0;
			CurrentToolTipData.Dimension.Width = 0;
			CurrentToolTipData.Dimension.Height = 0;
			CurrentToolTip = nullptr;
			return false;
		}
		return CurrentToolTip != nullptr;
	}
	CurrentToolTipData.Dimension.X = 0;
	CurrentToolTipData.Dimension.Y = 0;
	CurrentToolTipData.Dimension.Width = 0;
	CurrentToolTipData.Dimension.Height = 0;
	CurrentToolTip = nullptr;
	return false;
}

// gamemd 0x724BE0 ToolTipManager::Hide()
void ToolTipManager::Hide()
{
	if (CurrentToolTip != nullptr) {
		MarkToRedraw(CurrentToolTipData);
	}
}
