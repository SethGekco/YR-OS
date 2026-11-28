// The player's online profile on the persona pages (wol/profile.h), wave
// 24w (WOL pass, fork L1).

#include "wol/profile.h"

#include "game/initialvalues.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/refcountptr.h"
#include "session/playerprofile.h"
#include "session/wol.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "ui/wolapioptions.h"
#include "wol/lists.h"
#include "wol/matchrequest.h"
#include "wol/names.h"

#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

namespace {

char const PersonaFile[] = "D:\\ra2mdpost\\WOLPersonaInformation.cpp"; // 0x84A0D0

// The string table's text of `label` as WOLPersonaInformation.cpp line
// `line` asks (0x734E60, no extra data).
WideChar const * Text(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, PersonaFile, line);
}

std::intptr_t Text_Parameter(void const * text)
{
	return reinterpret_cast<std::intptr_t>(text);
}

// SetWindowText-like message the owner-drawn controls take (0x4B2) with a
// wide text.
void Show_Text(void * dialog, int id, WideChar const * text)
{
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, id), 0x4B2, 0, Text_Parameter(text)); // 0x7E14A8, 0x7E14A4
}

// swprintf (0x7CA564) into `out` (`capacity` characters; unbounded in the
// executable, whose block is exactly that long).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// The row of a combo box whose item data (CB_GETITEMDATA) is `value`
// selected (CB_SETCURSEL), the first from the top; nothing when the box is
// missing or has none.
void Select_By_Data(void * dialog, int id, int value)
{
	void * const box = Platform::Get_Dialog_Item(dialog, id);
	if (box == nullptr) {
		return;
	}
	std::intptr_t const count = Platform::Send_Message(box, 0x146, 0, 0); // CB_GETCOUNT
	for (std::intptr_t row = 0; row < count; ++row) {
		if (Platform::Send_Message(box, 0x150, static_cast<std::uintptr_t>(row), 0) == value) { // CB_GETITEMDATA
			Platform::Send_Message(box, 0x14E, static_cast<std::uintptr_t>(row), 0);           // CB_SETCURSEL
			return;
		}
	}
}

// The profile the server and locale lists prefer: the file's (Load of the
// nick) when bit 1 of the online options is clear, else HeldProfile.
void Take_Profile(RefCountPtr & holder)
{
	WOLAPIOptions options; // both words zeroed
	options.Read();        // 0x5175F0
	if (options.IsBit1Clear()) { // 0x5176B0
		RefCountPtr loaded;
		PlayerProfile::Load(loaded, InitialValues::g_b73e40); // 0x778A20; 0xB73E40
		holder.Assign(loaded.Pointer);                        // 0x65D480
	} else {
		holder.Assign(WOL::HeldProfile.Pointer); // 0xB75E4C
	}
}

std::uintptr_t const NoRow = static_cast<std::uintptr_t>(-1);

} // namespace

// gamemd 0x77A4D0 WOL::Stamp_Profile(PlayerProfile &) (?)
void WOL::Stamp_Profile(PlayerProfile & profile)
{
	std::time_t now = std::time(nullptr);           // 0x7CA67F
	std::tm const * const local = std::localtime(&now); // 0x7CD2CB
	profile.UpdateDate.ReleaseBuffer();             // +0x40; 0x7B7040
	char text[16];
	std::strftime(text, sizeof(text), "%m", local); // 0x7CCA19; 0x84A168
	int const month = std::atoi(text);              // 0x7C9BFD
	std::strftime(text, sizeof(text), "%d", local); // 0x817F6C
	char const * label = "TXT_JANUARY"; // 0x84A0C4
	int line = 0x261;
	switch (month) {
	case 1: break;
	case 2: label = "TXT_FEBRUARY"; line = 0x263; break;   // 0x84A0AC
	case 3: label = "TXT_MARCH"; line = 0x265; break;      // 0x84A098
	case 4: label = "TXT_APRIL"; line = 0x267; break;      // 0x84A084
	case 5: label = "TXT_MAY"; line = 0x269; break;        // 0x84A074
	case 6: label = "TXT_JUNE"; line = 0x26B; break;       // 0x84A060
	case 7: label = "TXT_JULY"; line = 0x26D; break;       // 0x84A04C
	case 8: label = "TXT_AUGUST"; line = 0x26F; break;     // 0x84A038
	case 9: label = "TXT_SEPTEMBER"; line = 0x271; break;  // 0x84A020
	case 10: label = "TXT_OCTOBER"; line = 0x273; break;   // 0x84A00C
	case 11: label = "TXT_NOVEMBER"; line = 0x275; break;  // 0x849FF4
	case 12: label = "TXT_DECEMBER"; line = 0x277; break;  // 0x849FDC
	default: line = 0x279; break; // January's label at its own line
	}
	profile.UpdateDate.Set(Text(label, line));          // 0x7B7600
	profile.UpdateDate.Concat(u" ");                    // 0x7B6970; 0x82083C
	profile.UpdateDate.Concat(CharToWideRing(text));    // 0x735120: the day
	profile.UpdateDate.Concat(u" ");
	std::strftime(text, sizeof(text), "%Y", local);     // 0x84A164
	profile.UpdateDate.Concat(CharToWideRing(text));
	char clock[64];
	clock[0] = '\0';
	std::strftime(clock, sizeof(clock), "%H:%M:%S", local); // 0x84A158
	profile.UpdateTime.Set(CharToWideRing(clock));          // +0x3C
	profile.Changed = true;                                 // +0x08
}

// gamemd 0x77A760 WOL::Set_Profile_Match_By_Res(PlayerProfile &, bool) (?)
void WOL::Set_Profile_Match_By_Res(PlayerProfile & profile, bool matchByRes)
{
	if (matchByRes != profile.MatchByRes) { // +0x38
		profile.MatchByRes = matchByRes;
		profile.Changed = true; // +0x08
	}
}

// gamemd 0x77A780 WOL::Set_Profile_Country(PlayerProfile &, int) (?)
void WOL::Set_Profile_Country(PlayerProfile & profile, int country)
{
	if (country != profile.Country) { // +0x1C
		profile.Country = country;
		profile.Changed = true;
	}
}

// gamemd 0x77A7A0 WOL::Set_Profile_Color(PlayerProfile &, int) (?)
void WOL::Set_Profile_Color(PlayerProfile & profile, int color)
{
	if (color != profile.Color) { // +0x20
		profile.Color = color;
		profile.Changed = true;
	}
}

// gamemd 0x77A7C0 WOL::Set_Profile_Ladder(PlayerProfile &, TLadder const &) (?)
void WOL::Set_Profile_Ladder(PlayerProfile & profile, TLadder const & ladder)
{
	int const rung = static_cast<int>(ladder.rung); // +0x1C
	bool const rankChanged = rung != profile.Rank;  // +0x24
	if (rankChanged) {
		profile.Rank = rung;
		profile.Changed = true;
	}
	int const points = static_cast<int>(ladder.points); // +0x10
	bool const pointsChanged = points != profile.Points; // +0x28
	if (pointsChanged) {
		profile.Points = points;
		profile.Changed = true;
	}
	int const wins = static_cast<int>(ladder.wins); // +0x08
	bool const winsChanged = wins != profile.Wins;  // +0x2C
	if (winsChanged) {
		profile.Wins = wins;
		profile.Changed = true;
	}
	int const losses = static_cast<int>(ladder.losses); // +0x0C
	bool const lossesChanged = losses != profile.Losses; // +0x30
	if (lossesChanged) {
		profile.Losses = losses;
		profile.Changed = true;
	}
	int const disconnects = static_cast<int>(ladder.disconnects); // +0x20
	if (disconnects != profile.Disconnects) { // +0x34
		profile.Disconnects = disconnects;
		profile.Changed = true;
		Stamp_Profile(profile); // 0x77A4D0
		return;
	}
	if (lossesChanged || winsChanged || pointsChanged || rankChanged) {
		Stamp_Profile(profile);
	}
}

// gamemd 0x77A840 WOL::Profile_Ladder_Differs(PlayerProfile const &, TLadder const &) (?)
bool WOL::Profile_Ladder_Differs(PlayerProfile const & profile, TLadder const & ladder)
{
	if (static_cast<int>(ladder.rung) != profile.Rank) { // +0x1C, +0x24
		return true;
	}
	return static_cast<int>(ladder.points) != profile.Points; // +0x10, +0x28
}

// gamemd 0x77A8D0 WOL::Clear_Profile_Fields(HWND, bool) (?)
void WOL::Clear_Profile_Fields(void * dialog, bool nick)
{
	if (nick) {
		void * const nicks = Platform::Get_Dialog_Item(dialog, 0x628);
		Platform::Send_Message(nicks, 0x4B4, 0, Text_Parameter("")); // 0x889F64
		Platform::Invalidate_Rect(nicks, nullptr, 0);                // 0x7E149C
	}
	Show_Text(dialog, 0x6EF, u""); // 0x887734
	WideWstring const unknown(Text("GUI:UnknownStats", 0x37C)); // 0x84A16C; 0x7B66D0
	Show_Text(dialog, 0x6F0, unknown.PeekBuffer()); // 0x7B7140
	Show_Text(dialog, 0x6F1, unknown.PeekBuffer());
	Show_Text(dialog, 0x701, unknown.PeekBuffer());
	Show_Text(dialog, 0x6F4, unknown.PeekBuffer());
	Show_Text(dialog, 0x6F5, unknown.PeekBuffer());
}

// gamemd 0x77A9F0 WOL::Show_Profile(PlayerProfile const &, HWND, Wstring const &, bool) (?)
void WOL::Show_Profile(PlayerProfile const & profile, void * dialog, Wstring const & nick, bool showNick)
{
	if (showNick) {
		void * const nicks = Platform::Get_Dialog_Item(dialog, 0x628);
		bool const asked = Platform::Send_Message(nicks, 0x4CE, 0, 0) != 0;
		if (nick.Length() != 0 && !asked) { // 0x7B54B0
			std::intptr_t const row = Platform::Send_Message(nicks, 0x4B9, NoRow, Text_Parameter(nick.PeekBuffer())); // 0x7B5440
			Platform::Send_Message(nicks, 0x14E, static_cast<std::uintptr_t>(row), 0); // CB_SETCURSEL
			if (row == -1) {
				Platform::Send_Message(nicks, 0x4B4, 0, Text_Parameter(nick.PeekBuffer()));
			}
		} else {
			WideWstring wide;
			wide.FromNarrow(nick); // 0x7B7ED0
			std::intptr_t row = -1;
			if (nick.Length() > 0) {
				row = Platform::Send_Message(nicks, 0x4BF, NoRow, Text_Parameter(wide.PeekBuffer()));
			}
			if (row == -1) {
				wide = Text("GUI:Default", 0x399); // 0x84A1AC; 0x7B6880
				row = Platform::Send_Message(nicks, 0x4BF, NoRow, Text_Parameter(wide.PeekBuffer()));
			}
			Platform::Send_Message(nicks, 0x14E, static_cast<std::uintptr_t>(row), 0);
			if (row == -1) {
				Platform::Send_Message(nicks, 0x4B2, 0, Text_Parameter(wide.PeekBuffer()));
			}
		}
	}
	void * const servers = Platform::Get_Dialog_Item(dialog, 0x629);
	std::intptr_t const server = Platform::Send_Message(servers, 0x4B9, NoRow, Text_Parameter(profile.Server.PeekBuffer())); // +0x0C
	Platform::Send_Message(servers, 0x14E, static_cast<std::uintptr_t>(server), 0);
	Select_By_Data(dialog, 0x62A, profile.Locale);  // +0x10
	Select_By_Data(dialog, 0x6A1, profile.Country); // +0x1C
	Select_By_Data(dialog, 0x6A2, profile.Color);   // +0x20
	if (void * const check = Platform::Get_Dialog_Item(dialog, 0x773)) {
		Platform::Send_Message(check, 0xF1, profile.MatchByRes ? 1 : 0, 0); // BM_SETCHECK; +0x38
	}
	WideWstring const unknown(Text("GUI:UnknownStats", 0x3DB)); // 0x84A16C
	// One temporary per field, built only for a value that is not -1.
	struct Stat
	{
		int Value;
		int Id;
	};
	Stat const stats[] = {
		{profile.Rank, 0x6F4},        // +0x24
		{profile.Points, 0x6F5},      // +0x28
		{profile.Wins, 0x6F0},        // +0x2C
		{profile.Losses, 0x6F1},      // +0x30
		{profile.Disconnects, 0x701}, // +0x34
	};
	for (Stat const & stat : stats) {
		if (stat.Value == -1) {
			Show_Text(dialog, stat.Id, unknown.PeekBuffer());
		} else {
			WideWstring number;
			number.FromInteger(stat.Value); // 0x7B7DD0
			Show_Text(dialog, stat.Id, number.PeekBuffer());
		}
	}
	if (nick.Length() > 0) {
		WideWstring const label(Text("GUI:UserProfileLabel", 0x3E3)); // 0x84A194
		std::size_t const capacity = label.Length() + nick.Length() + 1; // 0x7B71B0; (sum * 2 + 2) bytes
		WideChar * const text = new WideChar[capacity]; // 0x7C8E17
		Format(text, capacity, label.PeekBuffer(), nick.PeekBuffer()); // 0x7B7100
		Show_Text(dialog, 0x6EF, text);
		delete[] text; // 0x7C8B3D
	} else {
		Show_Text(dialog, 0x6EF, u""); // 0x887734
	}
	WideChar const * const welcome = Text("GUI:WelcomeUpdate", 0x3ED); // 0x84A180
	std::size_t const capacity = std::char_traits<WideChar>::length(welcome) + profile.UpdateTime.Length() + profile.UpdateDate.Length(); // 0x7CA405; +0x3C, +0x40; no room kept for the NUL
	WideChar * const text = new WideChar[capacity]; // the executable asks whether it is null
	if (profile.UpdateDate.Length() > 0 && profile.UpdateTime.Length() > 0) {
		Format(text, capacity, Text("GUI:WelcomeUpdate", 0x3EF), profile.UpdateDate.PeekBuffer(),
			profile.UpdateTime.PeekBuffer());
		Show_Text(dialog, 0x797, text);
	} else {
		Show_Text(dialog, 0x797, Text("GUI:Blank", 0x3F2)); // 0x81B4AC
	}
	delete[] text;
}

// gamemd 0x789630 WOL::Server_Host(TServer const &) (?)
Wstring WOL::Server_Host(TServer const & server)
{
	Wstring name(server.name); // +0x18; 0x7B4630
	Wstring token;             // 0x7B4620
	int const end = name.GetToken(0, ":", token); // 0x7B5F10; 0x8318B8
	if (end >= 0) {
		name.TrimRange(0, end + 1); // 0x7B5020
	}
	return Wstring(name); // 0x7B4690
}

// gamemd 0x786E70 WOL::Find_Server(Wstring const &) (?)
int WOL::Find_Server(Wstring const & host)
{
	if (host.Length() == 0) { // 0x7B54B0
		return -1;
	}
	for (int index = 1; index < Servers.Count; ++index) { // 0xB778D8
		// Modelling: the executable picks a null record (name at 0x18) for
		// an index outside the list, which the loop never reaches.
		char const * const colon = std::strchr(Servers.Items[index].name, ':'); // 0xB778E0, +0x18; 0x7CAF30
		if (colon != nullptr && *colon != '\0' && host == colon + 1) { // 0x7B4710
			return index;
		}
	}
	return -1;
}

// gamemd 0x7896A0 WOL::Fill_Server_List(HWND, bool) (?)
bool WOL::Fill_Server_List(void * control, bool combo)
{
	if (combo) {
		UI::ClearComboBox(control); // 0x623840
	} else {
		UI::ClearListBox(control); // 0x623E00
	}
	if (Servers.Count == 1) { // 0xB778D8
		Platform::Send_Message(control, combo ? 0x4BC : 0x4C8, 0, Text_Parameter("GUI:NoServersAvailable")); // 0x84B800
		Platform::Enable_Window(control, 0); // 0x7E14A0
		return false;
	}
	Wstring preferred; // 0x7B4620
	RefCountPtr holder; // rc_ptr<PlayerProfile> (vtable 0x7F3F44); 0x65D430
	Take_Profile(holder);
	if (holder.Pointer != nullptr) {
		preferred = static_cast<PlayerProfile *>(holder.Pointer)->Server; // +0x0C; 0x7B4940
	}
	Platform::Enable_Window(control, 1);
	std::intptr_t selected = -1;
	for (int index = 1; index < Servers.Count; ++index) {
		// Modelling: as in Find_Server, the null record of an index outside
		// the list is never reached.
		TServer const & server = Servers.Items[index]; // 0xB778E0, 0xF8 bytes each
		Debug::Log("Server found %s\n", server.name); // 0x4068E0; 0x84B7EC
		Wstring const host = Server_Host(server); // inline in the executable
		std::intptr_t row = 0;
		if (combo) {
			row = Platform::Send_Message(control, 0x4BC, 0, Text_Parameter(host.PeekBuffer()));
			Platform::Send_Message(control, 0x151, static_cast<std::uintptr_t>(row), index); // CB_SETITEMDATA
		} else {
			row = Platform::Send_Message(control, 0x4C8, 0, Text_Parameter(host.PeekBuffer()));
			Platform::Send_Message(control, 0x19A, static_cast<std::uintptr_t>(row), index); // LB_SETITEMDATA
		}
		if (preferred.Length() > 0 && host.LowerCopy() == preferred.LowerCopy()) { // 0x7B5B80, 0x7B4780
			selected = row;
			ServerIndex = index;  // 0xB76468
			ServerIndex2 = index; // 0xB779CC
		}
	}
	if (selected == -1) {
		selected = 0;
	}
	if (combo) {
		Platform::Send_Message(control, 0x14E, static_cast<std::uintptr_t>(selected), 0); // CB_SETCURSEL
	} else {
		Platform::Send_Message(control, 0x186, static_cast<std::uintptr_t>(selected), 0); // LB_SETCURSEL
		Platform::Send_Message(control, 0x197, static_cast<std::uintptr_t>(selected), 0); // LB_SETTOPINDEX
	}
	return true;
}

// gamemd 0x798F50 WOL::Fill_Locale_List(HWND) (?)
void WOL::Fill_Locale_List(void * combo)
{
	UI::ClearComboBox(combo); // 0x623840
	int count = 0;
	Chat->GetLocaleCount(&count); // 0xAC116C, +0xD0
	RefCountPtr holder;
	Take_Profile(holder);
	auto const * const profile = static_cast<PlayerProfile const *>(holder.Pointer);
	for (int locale = count - 1; locale >= 0; --locale) {
		WideWstring const name = Locale_Name(locale); // 0x780A00
		std::intptr_t const row = Platform::Send_Message(combo, locale < 2 ? 0x4C1 : 0x4C2, 0,
			Text_Parameter(name.PeekBuffer())); // 0x7B7100
		Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(row), locale); // CB_SETITEMDATA
		if (profile != nullptr && locale == profile->Locale) { // +0x10
			Platform::Send_Message(combo, 0x14E, static_cast<std::uintptr_t>(row), 0); // CB_SETCURSEL
		}
	}
}
