// Names the online code makes and checks (wol/names.h), wave 21w.

#include "wol/names.h"

#include "game/initialvalues.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stricmp.h"
#include "wol/lists.h"

// gamemd 0x770CE0 WOL::WDT_Channel_Name(int, int, Wstring &) (?)
bool WOL::WDT_Channel_Name(int side, int number, Wstring & name)
{
	Wstring digits;
	digits.FromInteger(number, 2); // 0x7B6320
	if (side == 3) {
		name = "WWD-Soviet" + digits; // 0x8491FC; 0x7B63C0, 0x7B4940
	} else {
		name = "WWD_Allied" + digits; // 0x8491F0
	}
	return true;
}

// gamemd 0x780A00 WOL::Locale_Name(int) (?)
WideWstring WOL::Locale_Name(int locale)
{
	Wstring digits;
	digits.FromInteger(locale, 2);                // 0x7B6320
	Wstring const label = "WOL:Locale" + digits;  // 0x84A684; 0x7B63C0
	WideWstring text(Wonline_Text(label.PeekBuffer(), 0xB5D)); // 0x7B5400; 0x734E60; 0x7B66D0
	// Quirk kept: the executable tests `locale` against 0x25 and copies
	// the same text out either way (0x7B6720).
	return text;
}

// gamemd 0x780D90 WOL::Map_Description(Wstring const &) (?)
WideWstring WOL::Map_Description(Wstring const & file)
{
	if (Game_stricmp(file.PeekBuffer(), "RandMap.Sed") == 0) { // 0x7B5440; 0x82BC30; 0x7C8D20
		return WideWstring(Wonline_Text("TXT_RANDOM_MAP_DESCRIPTION", 0xB9A)); // 0x82BA2C; 0x7B66D0
	}
	SessionClass const & session = SessionClass::Instance;
	for (int i = 0; i < session.MultiMission.Count; ++i) { // 0xA8B8D8
		MultiMission const * const mission = session.MultiMission.Items[i]; // 0xA8B8CC
		if (Game_stricmp(file.PeekBuffer(), mission->FileName) == 0) { // +0x58
			return WideWstring(mission->Description); // +0x00
		}
	}
	return WideWstring(reinterpret_cast<WideChar const *>(u"")); // 0x887734
}

// gamemd 0x79C520 WOL::Can_Add_Buddy(Wstring const &) (?)
bool WOL::Can_Add_Buddy(Wstring const & name)
{
	Wstring lowered(name); // 0x7B4690
	lowered.ToLower();     // 0x7B5B30
	if (name.Length() == 0) { // 0x7B54B0
		return false;
	}
	if (lowered.LowerCopy() == InitialValues::g_b73e40.LowerCopy()) { // 0x7B5B80; 0xB73E40; 0x7B4780
		return false;
	}
	if (name.Contains(" ,;")) { // 0x7B6630; 0x84BA18
		return false;
	}
	for (int i = 0; i < Buddies.Count; ++i) { // 0xB73AA8
		Wstring buddy; // 0x7B4620
		if (i >= 0 && i < Buddies.Count) {
			buddy = Buddies.Items[i]; // 0xB73AB0; 0x7B4940 (the list's Get, inline)
		}
		buddy.ToLower();
		if (buddy == lowered) {
			return false;
		}
	}
	return true;
}
