#include "ui/ownerdraw.h"

#include <cstring>

// The dialogs' layout flags (wave 14a, dialog pass). Each looks the
// window up in OwnerDraw::Dialogs (the bucket walk is inline in the
// executable) and compares the entry's DialogID with a fixed set (a
// switch there); the sets are listed in the executable's order.

int OwnerDrawDialogElement::LayoutBand() const
{
	int band;
	std::memcpy(&band, &Unknown_094[0xB0 - 0x94], sizeof(band));
	return band;
}

void OwnerDrawDialogElement::SetLayoutBand(int band)
{
	std::memcpy(&Unknown_094[0xB0 - 0x94], &band, sizeof(band));
}

namespace {

template<int N>
bool IsOneOf(int id, int const (&set)[N])
{
	for (int value : set) {
		if (id == value) {
			return true;
		}
	}
	return false;
}

int const Band1Dialogs[] = {
	0x10C, 0x94, 0xB6, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xD5, 0xE2, 0x2B5, 0xB7, 0x2B4,
	0x101, 0x129, 0xBC6, 0xBC7, 0x10B, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0xEA,
	0x6B, 0x100, 0x102, 0xB8, 0xD6, 0x103, 0xD4, 0x125, 0x122, 0x112, 0xE7, 0x116, 0xC2, 0xC9,
	0x113, 0xFE, 0x10F, 0x11D, 0x11C, 0x117, 0x114, 0xE6, 0xF3, 0xF4, 0x2BC, 0x10E, 0xFB,
};

int const Band2Dialogs[] = {
	0x10D, 0xD9, 0xF0, 0xCE, 0x120, 0x121, 0x115, 0xD3, 0xCF, 0x11F, 0xC3, 0x11B, 0xE1, 0x11E,
	0xC4, 0x130, 0xD0, 0xFC, 0x126,
};

int const ButtonAnimationDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6};
int const TopPanelAnimationDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6, 0x105, 0x6B, 0x113};
int const MainScreenAnimationDialogs[] = {0x103, 0xBC7};
int const FlagD8Dialogs[] = {0x108, 0xBC6};

} // namespace

// gamemd 0x60C540 OwnerDraw::TrySetDialogLayoutBand1(HWND)
bool OwnerDraw::TrySetDialogLayoutBand1(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr || !IsOneOf(element->DialogID, Band1Dialogs)) { // +0x6C
		return false;
	}
	element->SetLayoutBand(1);         // +0xB0
	element->SetHasOpenAnimation(true); // +0xBD
	return true;
}

// gamemd 0x60C7D0 OwnerDraw::TrySetDialogLayoutBand2(HWND)
bool OwnerDraw::TrySetDialogLayoutBand2(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr || !IsOneOf(element->DialogID, Band2Dialogs)) {
		return false;
	}
	element->SetLayoutBand(2);
	return true;
}

// gamemd 0x60C930 OwnerDraw::UpdateButtonAnimationFlag(HWND)
bool OwnerDraw::UpdateButtonAnimationFlag(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return false;
	}
	bool const has = IsOneOf(element->DialogID, ButtonAnimationDialogs);
	element->SetHasButtonAnimation(has); // +0xD6
	return has;
}

// gamemd 0x60CAF0 OwnerDraw::UpdateTopPanelAnimationFlag(HWND)
bool OwnerDraw::UpdateTopPanelAnimationFlag(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return false;
	}
	bool const has = IsOneOf(element->DialogID, TopPanelAnimationDialogs);
	element->SetHasTopPanelAnimation(has); // +0xD5
	return has;
}

// gamemd 0x60CCC0 OwnerDraw::UpdateMainScreenAnimationFlag(HWND)
bool OwnerDraw::UpdateMainScreenAnimationFlag(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return false;
	}
	bool const has = IsOneOf(element->DialogID, MainScreenAnimationDialogs);
	element->SetHasMainScreenAnimation(has); // +0xD7
	return has;
}

// gamemd 0x60CDB0 OwnerDraw::UpdateFlagD8FromDialogID(HWND)
bool OwnerDraw::UpdateFlagD8FromDialogID(void * window)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element == nullptr) {
		return false;
	}
	bool const has = IsOneOf(element->DialogID, FlagD8Dialogs);
	element->SetFlagD8(has); // +0xD8
	return has;
}

// gamemd 0x60D2C0 OwnerDraw::SetDialogID(HWND, int)
void OwnerDraw::SetDialogID(void * window, int dialogID)
{
	OwnerDrawDialogElement * const element = Dialogs.Find(window);
	if (element != nullptr) {
		element->DialogID = dialogID; // +0x6C
	}
}
