#include "ipx/modemlobby.h"

#include "audio/vocclass.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "game/buildinfo.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemdialogs.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "platform/wcsicmp.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "rules/rulesclass.h"
#include "session/multimission.h"
#include "session/netsharechat.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "text/strtrim.h"
#include "ui/dialogshims.h"
#include "ui/combodata.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/ui.h"
#include "wol/options.h"

#include "game/gameoptionsclass.h"
#include "ipx/ipxaddressclass.h"
#include "file/rawfileclass.h"
#include "platform/stricmp.h"
#include "runtime/bufferpipe.h"
#include "runtime/lzopipe.h"
#include "runtime/systemtimer.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sendfile.h"
#include "ui/wwmessagebox.h"
#include "lobby/lobby.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/rmgdialog.h"
#include "wol/sinkoptions.h"
#include "platform/postmessage.h"
#include "rules/inicrc.h"
#include "runtime/bufferstraw.h"
#include "runtime/crtrand.h"
#include "runtime/randomizer.h"
#include "ui/gdlgsupp.h"
#include "ui/titlepicture.h"

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <new>
#include <memory>
#include <string>
#include <vector>

namespace {

// The COLORREF for a colour outside 0..7 (the constant at 0x7EEF44);
// the others are GDlgSupp's table (0x8316A8).
int const NoColorValue = 0x40FFFF;

int Color_Value(int color)
{
	return color >= 0 && color < 8 ? GDlgSupp::ColorValues[color] : NoColorValue;
}

// swprintf (0x7CA564) into a caller's buffer; bounded here (the original
// is not).
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// wcscpy (0x7CA489), bounded by the destination here (the original is
// not): at most `capacity` - 1 characters and the NUL.
void Copy_Wide(WideChar * out, std::size_t capacity, WideChar const * text)
{
	std::size_t i = 0;
	for (; i + 1 < capacity && text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

// The sender's handle into a packet's name: strcpy of SessionClass::Handle
// (0xA8B380, 20 bytes into the packet's 20); bounded here.
void Put_Handle(char * name)
{
	std::strncpy(name, SessionClass::Instance.Handle, 0x13);
	name[0x13] = 0;
}

// A check box's state (BM_GETCHECK, 0xF0) is "checked" (1).
bool Checked(void * box)
{
	return Platform::Send_Message(box, 0xF0, 0, 0) == 1;
}

// A trackbar's position (TBM_GETPOS, 0x400).
int Position(void * bar)
{
	return static_cast<int>(Platform::Send_Message(bar, 0x400, 0, 0));
}

} // namespace

// gamemd 0x5B9450 ModemHost::Read_Color() (?)
void ModemHost::Read_Color()
{
	void * const combo = Platform::Get_Dialog_Item(Window, 0x405);
	if (combo == nullptr) {
		return;
	}
	std::intptr_t const color = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
	if (color == -1) {
		return;
	}
	SessionClass::Instance.PlayerColor = static_cast<int>(color); // 0xA8B394
	OptionsChanged = true;  // +0x09
	SettingsChanged = true; // +0x08
	Platform::Send_Message(combo, 0x498, 0, Color_Value(static_cast<int>(color)));
}

// gamemd 0x5B9550 ModemHost::Set_Guest(WideChar const *, int, int) (?)
void ModemHost::Set_Guest(WideChar const * name, int color, int country)
{
	if (Platform_Wcsicmp(GuestName, name) != 0 || GuestColor != color || GuestCountry != country) { // +0x22; +0x4C; +0x50
		Copy_Wide(GuestName, 0x15, name); // wcscpy 0x7CA489
		GuestColor = color;
		GuestCountry = country;
		if (void * const line = Platform::Get_Dialog_Item(Window, 0x668)) {
			WideChar text[0x50];
			// The country is read unchecked from HouseTypeClass::Array
			// (0xA83C9C), its UIName at +0x60.
			Format(text, 0x50, u"%s [%s]", name, HouseTypeClass::Array.Items[country]->UIName); // 0x82C5C8
			Platform::Send_Message(line, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
			Platform::Send_Message(line, 0x498, 0, Color_Value(color));
		}
		VocClass::PlayGlobal(RulesClass::Instance->OptionsChanged, 0x2000, 1.0f); // +0x6B4; 0x750920
	}
	OptionsChanged = true; // +0x09
}

// gamemd 0x5B9650 ModemHost::Read_Unit_Count() (?)
void ModemHost::Read_Unit_Count()
{
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x669)) {
		SessionClass::Instance.Config.UnitCount = Position(bar); // 0xA8B270
		OptionsChanged = true;
	}
}

// gamemd 0x5B9680 ModemHost::Read_Tech_Level() (?)
void ModemHost::Read_Tech_Level()
{
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x550)) {
		Unsorted::TechLevel = Position(bar); // 0x822CF4
		OptionsChanged = true;
	}
}

// gamemd 0x5B96B0 ModemHost::Read_Money() (?)
void ModemHost::Read_Money()
{
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x402)) {
		SessionClass::Instance.Config.Money = Position(bar); // 0xA8B25C
		OptionsChanged = true;
	}
}

// gamemd 0x5B96E0 ModemHost::Read_AI_Players() (?)
void ModemHost::Read_AI_Players()
{
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x552)) {
		SessionClass::Instance.Config.AIPlayers = Position(bar); // 0xA8B274
		OptionsChanged = true;
	}
}

// gamemd 0x5B9710 ModemHost::Read_Game_Speed() (?)
void ModemHost::Read_Game_Speed()
{
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x529)) {
		// The bar shows the speed reversed: 6 at the left.
		SessionClass::Instance.Config.GameSpeed = 6 - Position(bar); // 0xA8B268
		OptionsChanged = true;
	}
}

// gamemd 0x5B9750 ModemHost::Read_AI_Difficulty() (?)
void ModemHost::Read_AI_Difficulty()
{
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x553)) {
		SessionClass::Instance.Config.AIDifficulty = Position(bar); // 0xA8B278
		OptionsChanged = true;
	}
}

// gamemd 0x5B9780 ModemHost::Read_MCV_Redeploy() (?)
void ModemHost::Read_MCV_Redeploy()
{
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x66B)) {
		SessionClass::Instance.Config.MCVRedeploy = Checked(box); // 0xA8B320
		OptionsChanged = true;
	}
}

// gamemd 0x5B97C0 ModemHost::Read_Bases() (?)
void ModemHost::Read_Bases()
{
	void * const box = Platform::Get_Dialog_Item(Window, 0x66A);
	if (box == nullptr) {
		return;
	}
	GameOptionsType & config = SessionClass::Instance.Config;
	config.Bases = Checked(box); // 0xA8B258
	if (!config.Bases && Platform::Get_Dialog_Item(Window, 0x54E) != nullptr) {
		// No bases: no short game either, its box unchecked.
		config.ShortGame = false; // 0xA8B262
		Platform::Send_Dialog_Item_Message(Window, 0x54E, 0xF1, 0, 0); // BM_SETCHECK
	}
	OptionsChanged = true;
}

// gamemd 0x5B9830 ModemHost::Read_Crates() (?)
void ModemHost::Read_Crates()
{
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x54C)) {
		SessionClass::Instance.Config.Crates = Checked(box); // 0xA8B261
		OptionsChanged = true;
	}
}

// gamemd 0x5B9870 ModemHost::Read_Fog_Of_War() (?)
void ModemHost::Read_Fog_Of_War()
{
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x54D)) {
		SessionClass::Instance.Config.FogOfWar = Checked(box); // 0xA8B31F
		OptionsChanged = true;
	}
}

// gamemd 0x5B98B0 ModemHost::Read_Bridge_Destruction() (?)
void ModemHost::Read_Bridge_Destruction()
{
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x624)) {
		SessionClass::Instance.Config.BridgeDestruction = Checked(box); // 0xA8B260
		OptionsChanged = true;
	}
}

// gamemd 0x5B98F0 ModemHost::Read_Harvester_Truce() (?)
void ModemHost::Read_Harvester_Truce()
{
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x596)) {
		SessionClass::Instance.Config.HarvesterTruce = Checked(box); // 0xA8B31D
		OptionsChanged = true;
	}
}

// gamemd 0x5B9930 ModemHost::Read_Short_Game() (?)
void ModemHost::Read_Short_Game()
{
	void * const box = Platform::Get_Dialog_Item(Window, 0x54E);
	if (box == nullptr) {
		return;
	}
	GameOptionsType & config = SessionClass::Instance.Config;
	config.ShortGame = Checked(box); // 0xA8B262
	OptionsChanged = true;
	if (config.ShortGame && Platform::Get_Dialog_Item(Window, 0x66A) != nullptr) {
		// A short game needs bases: their box checked.
		config.Bases = true; // 0xA8B258
		Platform::Send_Dialog_Item_Message(Window, 0x66A, 0xF1, 1, 0); // BM_SETCHECK
	}
}

// gamemd 0x5B99A0 ModemHost::Read_Super_Weapons() (?)
void ModemHost::Read_Super_Weapons()
{
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x69A)) {
		SessionClass::Instance.Config.SWAllowed = Checked(box); // 0xA8B263
		OptionsChanged = true;
	}
}

// gamemd 0x5B99E0 ModemHost::Read_Short_Game_Box() (?)
void ModemHost::Read_Short_Game_Box()
{
	// A second box (0x69D) for the short game, without Read_Short_Game's
	// link to the bases.
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x69D)) {
		SessionClass::Instance.Config.ShortGame = Checked(box); // 0xA8B262
		OptionsChanged = true;
	}
}

// gamemd 0x5B9A20 ModemHost::Read_Multi_Engineer() (?)
void ModemHost::Read_Multi_Engineer()
{
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x551)) {
		SessionClass::Instance.Config.MultiEngineer = Checked(box); // 0xA8B26C
		OptionsChanged = true;
	}
}

// gamemd 0x5B9F30 ModemHost::Process(bool) (?)
void ModemHost::Process(bool force)
{
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	modem.Service(); // 0x5F1C60
	// The elapsed ticks are compared unsigned.
	if ((OptionsChanged && static_cast<unsigned>(TickStopwatch::Instance.Value() - OptionsSentAt) > 0x1E) || force) {
		Send_Options(); // 0x5BA660
		OptionsSentAt = TickStopwatch::Instance.Value(); // 0x887338
		OptionsChanged = false;
	}
	if (static_cast<unsigned>(TickStopwatch::Instance.Value() - HeartbeatAt) > 0x28) { // +0x1C
		ModemPacketType packet;
		packet.Command = 0x69;
		packet.ResponseTime = modem.Response_Time(); // 0x5F1EE0
		packet.Stamp = static_cast<unsigned char>(SessionClass::Instance.unknown_28F8); // 0xA8DB30
		modem.Send_Message(&packet, sizeof(packet), 0); // 0x5F1BF0
		HeartbeatAt = TickStopwatch::Instance.Value();
	}
}

// gamemd 0x5BA660 ModemHost::Send_Options() (?)
void ModemHost::Send_Options()
{
	Platform::Enable_Window(Platform::Get_Dialog_Item(Window, 1), 0); // the OK button
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	GameOptionsType const & config = session.Config;
	ModemPacketType packet;
	packet.Command = 0x65;
	packet.RulesCRC = RulesCRC;   // +0x54
	packet.ArtCRC = ArtCRC;       // +0x58
	packet.AICRC = AICRC;         // +0x5C
	packet.BuildNumber = BuildInfo::Number_Value(); // 0x777B50
	packet.MinVersion = VersionClass::Min_Version(); // 0x74FDA0
	packet.MaxVersion = VersionClass::Max_Version(); // 0x74FDB0
	packet.Seed = Unsorted::Seed;                    // 0xA8ED94
	packet.SpecialFlags = EventClass::SpecialFlags;  // 0xA8E960
	packet.GameSpeed = static_cast<unsigned char>(config.GameSpeed);
	packet.Flags2 = ((config.MultiEngineer ? 1u : 0u) << 7) | ((config.BuildOffAlly ? 1u : 0u) << 6)
		| ((config.SWAllowed ? 1u : 0u) << 5) | ((config.ShortGame ? 1u : 0u) << 4);
	packet.Stamp = static_cast<unsigned char>(session.unknown_28F8); // 0xA8DB30
	Put_Handle(packet.Name);
	packet.Color = static_cast<unsigned char>(session.PlayerColor); // 0xA8B394
	packet.Side = session.idxSide;                                  // 0xA8B3AC
	packet.Money = config.Money;
	packet.Flags1 = (config.Bases ? 1u : 0u) | ((config.BridgeDestruction ? 1u : 0u) << 1)
		| ((config.Crates ? 1u : 0u) << 2);
	packet.AIPlayers = static_cast<unsigned char>(config.AIPlayers);
	packet.Flags2 |= ((config.MCVRedeploy ? 1u : 0u) << 2) | ((config.HarvesterTruce ? 1u : 0u) << 1)
		| ((config.FogOfWar ? 1u : 0u) << 3);
	packet.AIDifficulty = static_cast<unsigned char>(config.AIDifficulty);
	packet.TechLevel = static_cast<unsigned char>(Unsorted::TechLevel); // 0x822CF4
	packet.UnitCount = static_cast<unsigned char>(config.UnitCount);
	// The chosen map, read unchecked (Items 0xA8B8CC at ScenarioIndex
	// 0xA8B254).
	::MultiMission const * const map = session.MultiMission.Items[config.ScenarioIndex];
	WideChar description[0x2C] = {};
	Copy_Wide(description, 0x2C, map->Description); // wcscpy 0x7CA489 (unaligned in the packet)
	std::memcpy(packet.Description, description, sizeof(description));
	CCFileClass file(map->FileName); // 0x4739F0
	packet.FileSize = file.GetFileSize(); // 0x473C00
	std::strncpy(packet.FileName, map->FileName, sizeof(packet.FileName)); // 0x7C91D0
	std::strncpy(packet.Digest, map->Digest, sizeof(packet.Digest));
	packet.Flags1 = (packet.Flags1 & ~0x10u) | ((map->TournamentMap ? 1u : 0u) << 4); // +0x17C
	NullModemClass::Instance.Send_Message(&packet, sizeof(packet), 1); // 0x5F1BF0
}

// gamemd 0x5BA970 ModemHost::Send_Chat(WideChar const *) (?)
void ModemHost::Send_Chat(WideChar const * text)
{
	if (text == nullptr) {
		return;
	}
	SessionClass & session = SessionClass::Instance;
	ModemPacketType packet = ModemPacketType{}; // 0xFA bytes cleared (rep stos)
	packet.Command = 0x68;
	Put_Handle(packet.Name);
	packet.Stamp = static_cast<unsigned char>(session.PlayerColor); // 0xA8B394
	// The packet as it lies on the executable's stack (esp+0x14), 0x2EC
	// bytes to the end of the locals (sub esp,0x300).
	alignas(4) unsigned char frame[0x2EC] = {};
	std::memcpy(frame, &packet, sizeof(packet));
	// The chat line's text (wide, unaligned) at +0x19, after the colour
	// at +0x18.
	if constexpr (Fixes::Enabled) {
		// FIX ModemHostChatBound: the executable copies the whole text there
		// (wcscpy 0x7CA489), a text of 112 units or more running on past the
		// packet's end (no terminator in the packet, its last byte the low
		// byte of unit 112); this copies 111 units and the terminator.
		WideChar line[0x70] = {};
		Copy_Wide(line, 0x70, text);
		std::memcpy(frame + 0x19, line, sizeof(line));
	} else {
		// wcscpy forward, unit by unit, stopped here at the locals' end (a
		// longer text overwrites the executable's saved registers and
		// return address; the chat box gives at most 0xFF units).
		for (std::size_t i = 0, at = 0x19; at + 2 <= sizeof(frame); ++i, at += 2) {
			std::memcpy(frame + at, &text[i], 2);
			if (text[i] == 0) {
				break;
			}
		}
	}
	NullModemClass & modem = NullModemClass::Instance;
	modem.Send_Message(frame, sizeof(packet), 1); // 0x5F1BF0
	modem.Service(); // 0x5F1C60
	WideChar const * const name = CharToWideRing(session.Handle); // 0x735120
	int const color = session.PlayerColor;
	if (void * const list = Platform::Get_Dialog_Item(Window, 0x53F)) {
		WideChar shown[0x100];
		Format(shown, 0x100, u"[%s] %s", name, text); // 0x81B460
		NetShare::List_Add_Text(Color_Value(color), shown, list); // 0x5E2820
	}
}

// gamemd 0x5B56F0 ModemGuest::ReadDialog()
void ModemGuest::ReadDialog()
{
	SessionClass & session = SessionClass::Instance;
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x5C1)) {
		// The executable's buffer is not cleared; a box that writes
		// nothing leaves an empty name here.
		WideChar name[0x15] = {};
		Platform::Send_Message(box, 0x4B3, 0x14, reinterpret_cast<std::intptr_t>(name));
		// WideToCharString with no limit (-1) into the 20-byte Handle;
		// bounded here to 19 characters and the NUL.
		WideToCharString(session.Handle, name, 0x13); // 0xA8B380; 0x735090
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x405)) {
		session.PlayerColor = static_cast<int>(Platform::Send_Message(combo, 0x147, 0, 0)); // 0xA8B394
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x667)) {
		std::intptr_t const selected = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
		session.idxSide = static_cast<int>(Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(selected), 0)); // 0xA8B3AC
	}
}

// gamemd 0x5B5960 ModemGuest::Read_Side() (?)
void ModemGuest::Read_Side()
{
	void * const combo = Platform::Get_Dialog_Item(Window, 0x667);
	if (combo == nullptr) {
		return;
	}
	std::intptr_t const selected = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
	if (selected == -1) {
		return;
	}
	SessionClass::Instance.idxSide = static_cast<int>(Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(selected), 0)); // 0xA8B3AC
	OptionsChanged = true;
	SettingsChanged = true;
}

// gamemd 0x5B59B0 ModemGuest::Read_Color() (?)
void ModemGuest::Read_Color()
{
	void * const combo = Platform::Get_Dialog_Item(Window, 0x405);
	if (combo == nullptr) {
		return;
	}
	std::intptr_t color = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
	if (color == -1) {
		return;
	}
	if (color == HostColor) { // +0x48
		// The host's colour is taken: the next one (7 wraps to 0).
		color = HostColor + 1;
		if (color > 7) {
			color = 0;
		}
		Platform::Send_Message(combo, 0x14E, static_cast<std::uintptr_t>(color), 0); // CB_SETCURSEL
	}
	SessionClass::Instance.PlayerColor = static_cast<int>(color); // 0xA8B394
	OptionsChanged = true;
	SettingsChanged = true;
	Platform::Send_Message(combo, 0x498, 0, Color_Value(static_cast<int>(color)));
}

// gamemd 0x5B5AD0 ModemGuest::Set_Host(WideChar const *, int, int) (?)
void ModemGuest::Set_Host(WideChar const * name, int color, int country)
{
	Copy_Wide(HostName, 0x14, name); // +0x20; wcscpy 0x7CA489
	HostColor = color;               // +0x48
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x405)) {
		std::intptr_t const selected = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
		if (selected != -1 && selected == HostColor) {
			Read_Color(); // 0x5B59B0
		}
	}
	HostCountry = country; // +0x4C
	if (void * const line = Platform::Get_Dialog_Item(Window, 0x668)) {
		WideChar text[0x50];
		// The country is read unchecked from HouseTypeClass::Array.
		Format(text, 0x50, u"%s [%s]", name, HouseTypeClass::Array.Items[country]->UIName); // 0x82C5C8
		Platform::Send_Message(line, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
		Platform::Send_Message(line, 0x498, 0, Color_Value(color));
	}
}

// gamemd 0x5B6CD0 ModemGuest::Send_Options() (?)
void ModemGuest::Send_Options()
{
	SessionClass & session = SessionClass::Instance;
	ModemPacketType packet;
	packet.Command = 0x65;
	packet.RulesCRC = RulesCRC; // +0x50
	packet.ArtCRC = ArtCRC;     // +0x54
	packet.AICRC = AICRC;       // +0x58
	packet.BuildNumber = BuildInfo::Number_Value();  // 0x777B50
	packet.MinVersion = VersionClass::Min_Version(); // 0x74FDA0
	packet.MaxVersion = VersionClass::Max_Version(); // 0x74FDB0
	packet.Stamp = static_cast<unsigned char>(session.unknown_28F8); // 0xA8DB30
	Put_Handle(packet.Name);
	packet.Side = session.idxSide;                                  // 0xA8B3AC
	packet.Color = static_cast<unsigned char>(session.PlayerColor); // 0xA8B394
	NullModemClass::Instance.Send_Message(&packet, sizeof(packet), 1); // 0x5F1BF0
}

// gamemd 0x5B6EB0 ModemGuest::Show_Chat(WideChar const *, int, WideChar const *) (?)
void ModemGuest::Show_Chat(WideChar const * name, int color, WideChar const * text)
{
	if (text == nullptr) {
		return;
	}
	if (void * const list = Platform::Get_Dialog_Item(Window, 0x53F)) {
		WideChar shown[0x100];
		Format(shown, 0x100, u"[%s] %s", name, text); // 0x81B460
		NetShare::List_Add_Text(Color_Value(color), shown, list); // 0x5E2820
	}
}

// ---- Wave 22a (lobby pass): the sign-offs.

namespace {

// Both sign-offs (0x5B6F30, 0x5BAB00): they differ only in the source
// file's name (and its line) passed to the string lookup.
void Sign_Off_From(char const * file, int line)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	ModemPacketType packet; // zeroed (0x3E words and a short)
	packet.Command = 0x66;
	packet.Stamp = static_cast<unsigned char>(session.unknown_28F8); // 0xA8DB30, its low byte
	packet.Color = static_cast<unsigned char>(session.PlayerColor);  // 0xA8B394, its low byte
	modem.Send_Message(&packet, sizeof packet, 1); // 0x5F1BF0
	WideChar const * const text = StringTable::LoadString("TXT_SIGNING_OFF", nullptr, file, line); // 0x82C7BC; 0x734E60
	void * const dialog = UI::BeginStatusDialog(text, nullptr, nullptr); // 0x623230
	if (dialog != nullptr) {
		UI::FocusOnWindow(dialog); // 0x622800
	}
	int const start = TickStopwatch::Instance.Value(); // 0x887338, read in line
	while (modem.Num_Send() != 0) { // 0x5F1EA0
		// The elapsed ticks are compared unsigned.
		if (static_cast<unsigned>(TickStopwatch::Instance.Value() - start) >= 300) {
			break;
		}
		unsigned char reply[0x100] = {};
		int length = 0;
		if (modem.Get_Message(reply, &length) > 0) { // 0x5F1C30
			int command = 0;
			std::memcpy(&command, reply, sizeof command);
			unsigned stamp = 0;
			std::memcpy(&stamp, reply + 0x18, sizeof stamp);
			// The reply's low byte against the session's whole word.
			if (command == 0x66 && static_cast<int>(stamp & 0xFF) == session.unknown_28F8) {
				break;
			}
		}
		Game::CallBack(); // 0x48D080
		Message_Pump();   // 0x5D4D50
		modem.Service();  // 0x5F1C60
	}
	NullModemClass::Close_Modem(); // 0x5F0040
	if (dialog != nullptr) {
		UI::EndDialog(dialog); // 0x622720
	}
}

} // namespace

// gamemd 0x5BAB00 ModemHost::Sign_Off() (?)
void ModemHost::Sign_Off()
{
	Sign_Off_From("D:\\ra2mdpost\\ModemHst.cpp", 0x95E); // 0x82C9A4
}

// gamemd 0x5B6F30 ModemGuest::Sign_Off() (?)
void ModemGuest::Sign_Off()
{
	Sign_Off_From("D:\\ra2mdpost\\ModemGst.cpp", 0x693); // 0x82C534
}

// ---- Wave 22a (lobby pass): the guest's loop, its options and its start.

PreviewClass * ModemLobby::Preview = nullptr; // 0xAC1154

namespace {

// A text of a packet from `offset` to its NUL. The executable's strcpy
// and _stricmp read on past a text that fills its field (into the packet's
// next fields, and past the packet's end into the stack), as here (FIX
// ModemPacketTextBound, see Read_Options: no further than the packet's
// end).
std::string Packet_Text(ModemPacketType const & packet, std::size_t offset)
{
	char const * const bytes = reinterpret_cast<char const *>(&packet);
	if constexpr (Fixes::Enabled) {
		std::size_t end = offset;
		while (end < sizeof packet && bytes[end] != 0) {
			++end;
		}
		return std::string(bytes + offset, end - offset);
	}
	return std::string(bytes + offset); // read on to a NUL, unbounded
}

// The wide text in a packet at `offset` (unaligned there) to its NUL, read
// in place as the executable's wcscpy reads it: on past the field and the
// packet's end while no 0 unit comes (FIX ModemDescriptionBound, see
// Read_Options: the field's `units` characters at most).
std::u16string Packet_Wide(ModemPacketType const & packet, std::size_t offset, std::size_t units)
{
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(&packet);
	std::u16string text;
	for (std::size_t at = offset;; at += 2) {
		if constexpr (Fixes::Enabled) {
			if (text.size() >= units) {
				break;
			}
		}
		char16_t unit = 0;
		std::memcpy(&unit, bytes + at, 2);
		if (unit == 0) {
			break;
		}
		text.push_back(unit);
	}
	(void)units;
	return text;
}

// The executable's inline strcmp (a byte compare).
bool Same_Text(char const * left, char const * right)
{
	return std::strcmp(left, right) == 0;
}

} // namespace

// gamemd 0x5B5EF0 ModemGuest::Process(bool) (?)
void ModemGuest::Process(bool force)
{
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	modem.Service(); // 0x5F1C60
	// The elapsed ticks are compared unsigned.
	if ((OptionsChanged && static_cast<unsigned>(TickStopwatch::Instance.Value() - OptionsSentAt) > 0x1E) || force) {
		Send_Options(); // 0x5B6CD0
		OptionsSentAt = TickStopwatch::Instance.Value(); // +0x0C
		OptionsChanged = false;                          // +0x09
	}
	if (static_cast<unsigned>(TickStopwatch::Instance.Value() - HeartbeatAt) > 0x28) { // +0x1C
		ModemPacketType packet; // zeroed (0x3E words and a short)
		packet.Command = 0x69;
		packet.ResponseTime = modem.Response_Time(); // 0x5F1EE0
		packet.Stamp = static_cast<unsigned char>(SessionClass::Instance.unknown_28F8); // 0xA8DB30
		modem.Send_Message(&packet, sizeof(packet), 0); // 0x5F1BF0
		HeartbeatAt = TickStopwatch::Instance.Value();
	}
}

// gamemd 0x5B67F0 ModemGuest::Read_Options(ModemPacketType const &) (?)
bool ModemGuest::Read_Options(ModemPacketType const & packet)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	GameOptionsType & config = session.Config;       // 0xA8B250
	unsigned const flags1 = packet.Flags1; // +0x82
	unsigned const flags2 = packet.Flags2; // +0x8E
	auto bit = [](unsigned flags, int at) { return ((flags >> at) & 1u) != 0; };
	// FIX ModemPacketTextBound: the executable's strcpy and _stricmp read
	// the packet's file name and digest on past a text that fills its field
	// (into the next fields, and past the packet's end into the stack);
	// this reads no further than the packet's end.
	std::string const fileName = Packet_Text(packet, 0xA3);
	std::string const digest = Packet_Text(packet, 0xB0);
	// The bytes are compared as the executable does (a bool against the
	// bit, an int against the packet's byte widened). The debug print
	// "Decoding game options" (0x82C7A4) is compiled out.
	bool const same = config.Bases == bit(flags1, 0) && config.MCVRedeploy == bit(flags2, 2)
		&& config.HarvesterTruce == bit(flags2, 1) && config.BridgeDestruction == bit(flags1, 1)
		&& config.Crates == bit(flags1, 2) && config.FogOfWar == bit(flags2, 3) && config.AIPlayers == packet.AIPlayers
		&& config.AIDifficulty == packet.AIDifficulty && Unsorted::TechLevel == packet.TechLevel // 0x822CF4
		&& config.Money == packet.Money && config.UnitCount == packet.UnitCount
		&& Unsorted::Seed == packet.Seed // 0xA8ED94
		&& ScenarioFlags::Same(EventClass::SpecialFlags, packet.SpecialFlags) // 0x6B8AF0 on 0xA8E960
		&& config.GameSpeed == packet.GameSpeed && config.ShortGame == bit(flags2, 4)
		&& config.SWAllowed == bit(flags2, 5) && config.BuildOffAlly == bit(flags2, 6)
		&& config.MultiEngineer == bit(flags2, 7)
		&& Platform_Stricmp(session.ScenarioFilename, fileName.c_str()) == 0 // 0xA8B8E0; _stricmp 0x7C8D20
		&& Same_Text(session.unknown_8AA, digest.c_str())                     // 0xA8BAE2, an inline strcmp
		&& session.unknown_8CC == packet.FileSize;                              // 0xA8BB04
	if (same) {
		return false;
	}
	config.Bases = bit(flags1, 0);
	config.MCVRedeploy = bit(flags2, 2);
	config.BridgeDestruction = bit(flags1, 1);
	config.Crates = bit(flags1, 2);
	config.FogOfWar = bit(flags2, 3);
	config.HarvesterTruce = bit(flags2, 1);
	config.AIPlayers = packet.AIPlayers;
	config.AIDifficulty = packet.AIDifficulty;
	Unsorted::TechLevel = packet.TechLevel;
	config.Money = packet.Money;
	config.UnitCount = packet.UnitCount;
	Unsorted::Seed = packet.Seed;
	config.GameSpeed = packet.GameSpeed;
	// The executable first stores the flags with DestroyableBridges (bit
	// 15) from BridgeDestruction, then overwrites them whole: only the
	// last store is seen.
	EventClass::SpecialFlags = packet.SpecialFlags | 0xC0; // TiberiumGrows, TiberiumSpreads
	config.ShortGame = bit(flags2, 4);
	config.SWAllowed = bit(flags2, 5);
	config.BuildOffAlly = bit(flags2, 6);
	config.MultiEngineer = bit(flags2, 7);
	GameOptionsClass::Instance.GameSpeed = config.GameSpeed; // 0xA8EB60
	ScenarioClass::Instance->SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::FixedAlliance); // 0xA8B230
	config.AlliesAllowed = true; // 0xA8B31C
	// ScenarioFlags::Nothing (0x6B8B10) on the flags: an empty function.
	bool const tournament = bit(flags1, 4);
	if (Platform_Stricmp(session.ScenarioFilename, fileName.c_str()) != 0
		|| Platform_Stricmp(session.unknown_8AA, digest.c_str()) != 0 // _stricmp here, not strcmp
		|| session.unknown_8D0 != tournament                         // 0xA8BB08
		|| session.unknown_8CC != packet.FileSize || config.MapDescription[0] == 0) { // 0xA8B322
		// "Scenario has changed" (0x82C78C), compiled out.
		// strcpy of the packet's texts, unbounded (the digest's runs on
		// past unknown_8AA's 0x21 bytes when the packet's digest fills its
		// 0x20).
		if constexpr (Fixes::Enabled) {
			// FIX ModemOptionsTextBound: the executable strcpy's the file
			// name and the digest into the session's fields unbounded; this
			// cuts them at the fields' ends.
			std::size_t const nameLength = std::min(fileName.size(), sizeof session.ScenarioFilename - 1);
			std::memcpy(session.ScenarioFilename, fileName.data(), nameLength);
			session.ScenarioFilename[nameLength] = 0;
			std::size_t const digestLength = std::min(digest.size(), sizeof session.unknown_8AA - 1);
			std::memcpy(session.unknown_8AA, digest.data(), digestLength);
			session.unknown_8AA[digestLength] = 0;
		} else {
			std::strcpy(session.ScenarioFilename, fileName.c_str()); // 0xA8B8E0
			std::strcpy(session.unknown_8AA, digest.c_str());        // 0xA8BAE2
		}
		session.unknown_8D0 = tournament;
		session.unknown_8CC = packet.FileSize;
		// The packet's description (+0x26, unaligned there), read in place:
		// the executable's wcscpy reads on past one that fills its 0x2C
		// characters (into Money and the next fields).
		// FIX ModemDescriptionBound: the executable's wcscpy reads the
		// packet's description on past its 0x2C characters and writes the
		// description into MapDescription (45 units) unbounded; this cuts
		// the first at the packet's field and the second at
		// MapDescription's end.
		std::u16string const fromPacket = Packet_Wide(packet, 0x26, 0x2C);
		WideChar const * description = fromPacket.c_str();
		// The random map's file (RandMap.Sed, 0x82BC30, an inline strcmp)
		// with TournamentMap set takes the packet's description; any
		// other map the description of the setup's map of that file name
		// (_stricmp against MultiMission +0x58), the packet's when none.
		if (!Same_Text(session.ScenarioFilename, "RandMap.Sed") || !tournament) {
			for (int i = 0; i < session.MultiMission.Count; ++i) { // 0xA8B8D8
				::MultiMission const * const mission = session.MultiMission.Items[i]; // 0xA8B8CC
				if (Platform_Stricmp(session.ScenarioFilename, mission->FileName) == 0) {
					description = mission->Description; // +0x00
					break;
				}
			}
		}
		// wcscpy (0x7CA489), unbounded (FIX ModemDescriptionBound: cut at
		// the field's end).
		std::size_t const room = sizeof config.MapDescription / sizeof config.MapDescription[0];
		std::size_t length = 0;
		for (; (!Fixes::Enabled || length + 1 < room) && description[length] != 0; ++length) {
			config.MapDescription[length] = description[length];
		}
		config.MapDescription[length] = 0;
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			delete ModemLobby::Preview;   // ~PreviewClass 0x6406F0, operator delete 0x7C8B3D
			ModemLobby::Preview = nullptr;
		}
	}
	return true;
}

// gamemd 0x5B7090 ModemGuest::Start_Game(bool) (?)
bool ModemGuest::Start_Game(bool cancelled)
{
	if (cancelled) {
		return false;
	}
	ReadDialog(); // 0x5B56F0
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	session.MPlayerCount = 0; // 0xA8B54C
	// The two players: operator new (0x7C8E17) of 0x85 bytes, the address
	// constructed (0x53ECB0 on +0x28). The other bytes are left as the
	// allocator gave them, as here. A failed allocation is passed over
	// there (not counted); new throws here (Modelling: C++'s new). A node
	// the full list does not take (AddItem inline) is leaked and still
	// counted (quirk kept).
	// FIX ModemNodeHeapBytes: the executable leaves the nodes' other bytes
	// as the heap gave them (garbage C++ cannot reproduce); this zeroes
	// them.
	NodeNameType * const self = Fixes::Enabled ? new NodeNameType() : new NodeNameType;
	new (self->Address) IPXAddressClass();
	// 0x735060 from 0xA8B380 into the node's +0x00 with no limit (-1).
	if constexpr (Fixes::Enabled) {
		// FIX ModemNodeNameBound: the executable widens the handle into
		// the node's name with no limit (an unterminated handle runs on
		// past the 20 characters); this takes at most 19.
		WideChar handle[20] = {};
		CharToWideString(handle, session.Handle, 19);
		std::memcpy(self->Name, handle, sizeof handle);
	} else {
		CharToWideString(self->Name, session.Handle, -1);
	}
	self->Country = session.idxSide;     // +0x4B from 0xA8B3AC
	self->Color = session.PlayerColor;   // +0x53 from 0xA8B394
	self->Time = -1;                     // +0x73
	NodeNameType::Array.AddItem(self);   // 0xA8DA74
	++session.MPlayerCount;
	NodeNameType * const host = Fixes::Enabled ? new NodeNameType() : new NodeNameType; // FIX ModemNodeHeapBytes
	new (host->Address) IPXAddressClass();
	// wcscpy (0x7CA489) of HostName (+0x20); bounded by the node's name
	// here (both are 20 characters).
	WideChar name[20] = {};
	Copy_Wide(name, 20, HostName);
	std::memcpy(host->Name, name, sizeof name);
	host->Country = HostCountry; // +0x4C
	host->Color = HostColor;     // +0x48
	host->Time = -1;
	NodeNameType::Array.AddItem(host);
	++session.MPlayerCount;
	if (session.MPlayerCount != 2) {
		return false;
	}
	WideChar const * const text = StringTable::LoadString("TXT_SENDING_GO_ACK", nullptr,
		"D:\\ra2mdpost\\ModemGst.cpp", 0x6F3); // 0x82C7CC, 0x82C534; 0x734E60
	void * const dialog = UI::BeginStatusDialog(text, nullptr, nullptr); // 0x623230
	if (dialog != nullptr) {
		UI::FocusOnWindow(dialog); // 0x622800
	}
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	int const start = TickStopwatch::Instance.Value(); // 0x887338, read in line
	for (;;) {
		// The elapsed ticks are compared unsigned: while packets wait,
		// until 1,800 ticks; then until 60 in all.
		unsigned elapsed = 0;
		if (modem.Num_Send() != 0) { // 0x5F1EA0
			elapsed = static_cast<unsigned>(TickStopwatch::Instance.Value() - start);
			if (elapsed < 0x708) {
				Game::CallBack(); // 0x48D080
				Message_Pump();   // 0x5D4D50
				modem.Service();  // 0x5F1C60
				continue;
			}
		}
		elapsed = static_cast<unsigned>(TickStopwatch::Instance.Value() - start);
		if (elapsed >= 0x3C) {
			break;
		}
		Game::CallBack();
		Message_Pump();
		modem.Service();
	}
	if (dialog != nullptr) {
		UI::EndDialog(dialog); // 0x622720
	}
	modem.Init_Send_Queue(); // 0x5F19C0
	session.InLobby = false;  // 0xA8D60E
	ScenarioClass::Instance->TechLevel = session.Config.ScenarioIndex; // +0x1254 from 0xA8B254
	session.MPlayerCount = NodeNameType::Array.Count; // 0xA8DA84
	// DestroyableBridges (bit 15) from BridgeDestruction, HarvesterImmune
	// (bit 11) from HarvesterTruce (each the byte's low bit), TiberiumGrows
	// and TiberiumSpreads set.
	unsigned const bridges = static_cast<unsigned>(session.Config.BridgeDestruction) & 1u; // 0xA8B260
	unsigned const truce = static_cast<unsigned>(session.Config.HarvesterTruce) & 1u;      // 0xA8B31D
	EventClass::SpecialFlags = ((bridges << 4 | truce) << 11) | (EventClass::SpecialFlags & 0xFFFF77FFu) | 0xC0u;
	Unsorted::CurrentFrame = 0;    // 0xA8ED84
	session.CommProtocol = 2;      // 0xA8B24C
	// ScenarioFlags::Nothing (0x6B8B10) on the flags: an empty function.
	return true;
}

// ---- Wave 22a (lobby pass): the host's messages and its preview.

namespace {

// The host's boxes (0x5BA060): an empty caption (u" ", 0x82083C) and one
// button, TXT_OK (0x825FB0, loaded first), the text after it; the source
// file ModemHst.cpp (0x82C9A4) at `line`.
void Host_Ok_Box(char const * label, int line)
{
	WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, "D:\\ra2mdpost\\ModemHst.cpp", line); // 0x734E60
	WideChar const * const text = StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\ModemHst.cpp", line);
	WWMessageBox box(u" ");
	box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
}

// A countdown on the system clock, as the executable inlines its
// CDTimerClass<SystemTimer> (started now): the ticks left, 0 once they
// are used up (the elapsed ticks compared signed).
struct Countdown
{
	unsigned Start;
	int Ticks;

	int Left() const
	{
		if (Start == 0xFFFFFFFFu) {
			return Ticks;
		}
		int const elapsed = static_cast<int>(SystemTimer::GetTime() - Start); // 0x6C8C40
		if (elapsed >= Ticks) {
			return 0;
		}
		return Ticks - elapsed;
	}
};

} // namespace

// gamemd 0x5BA060 ModemHost::Handle_Message(bool) (?)
bool ModemHost::Handle_Message(bool quiet)
{
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	SessionClass & session = SessionClass::Instance;   // 0xA8B238
	// The executable's buffer (0xFC bytes) is not cleared; here it is, and
	// the packet is read from it.
	alignas(4) unsigned char buffer[0xFC] = {};
	int length = 0;
	if (modem.Get_Message(buffer, &length) > 0) { // 0x5F1C30
		ModemPacketType packet;
		std::memcpy(&packet, buffer, sizeof packet);
		HeardAt = TickStopwatch::Instance.Value(); // +0x14
		Timeout = 0x4B0;                           // +0x18
		int const command = packet.Command;
		// Our own packet come back: its stamp's low byte against the
		// session's whole word. "Received our own packet back" (0x82CACC)
		// is compiled out.
		if (command >= 100 && command < 0x6D && command != 0x68
			&& static_cast<int>(packet.Stamp) == session.unknown_28F8) { // 0xA8DB30
			if (!quiet) {
				Host_Ok_Box("TXT_SYSTEM_NOT_RESPONDING", 0x7E2); // 0x82C754
			}
			return true;
		}
		switch (command) {
		case 0x65: { // "Received game options" (0x82C714)
			unsigned const version = VersionClass::Instance.Clip_Version(packet.MinVersion, packet.MaxVersion); // 0xA8ECE0; 0x74FD60
			char const * failure = nullptr;
			int line = 0;
			if (version == 0) {
				failure = "TXT_DESTGAME_OUTDATED"; // 0x82C6FC
				line = 0x80B;
			} else if (version == 0xFFFFFFFFu) {
				failure = "TXT_YOURGAME_OUTDATED"; // 0x82C6E4
				line = 0x814;
			} else if (packet.RulesCRC != RulesCRC || packet.AICRC != AICRC || packet.ArtCRC != ArtCRC) { // +0x54, +0x5C, +0x58
				failure = "TXT_MISMATCH"; // 0x82C6D4
				line = 0x851;
			}
			if (failure != nullptr) {
				if (!quiet) {
					Host_Ok_Box(failure, line);
				}
				HeardAt = TickStopwatch::Instance.Value();
				return true;
			}
			session.CommProtocol = VersionClass::Version_Protocol(version); // 0xA8B24C; 0x74FD20
			char name[sizeof packet.Name + 1] = {};
			std::memcpy(name, packet.Name, sizeof packet.Name);
			// The colour as a signed byte, the side the packet's int at +0x19.
			Set_Guest(CharToWideRing(name), static_cast<signed char>(packet.Color), packet.Side); // 0x735120; 0x5B9550
			GuestJoined = true; // +0x20
			break;
		}
		case 0x66: { // "Received SignOff" (0x82CAB8)
			int const start = TickStopwatch::Instance.Value();
			// The elapsed ticks are compared unsigned.
			while (static_cast<unsigned>(TickStopwatch::Instance.Value() - start) < 0x3C) {
				Game::CallBack(); // 0x48D080
				modem.Service();  // 0x5F1C60
			}
			if (!quiet) {
				Host_Ok_Box("TXT_USER_SIGNED_OFF", 0x7F6); // 0x82C72C
			}
			HeardAt = TickStopwatch::Instance.Value();
			NullModemClass::Close_Modem(); // 0x5F0040
			return true;
		}
		case 0x68: { // "Received serial message" (0x82C660)
			char name[sizeof packet.Name + 1] = {};
			std::memcpy(name, packet.Name, sizeof packet.Name);
			WideChar const * const sender = CharToWideRing(name); // 0x735120
			int const color = packet.Stamp; // the chat line's colour, +0x18
			// The text (wide, unaligned at +0x19): copied out, bounded by
			// the packet's end here (the executable's swprintf reads on).
			WideChar text[(sizeof(ModemPacketType) - 0x19) / 2 + 1] = {};
			std::memcpy(text, reinterpret_cast<unsigned char const *>(&packet) + 0x19, sizeof text - sizeof(WideChar));
			if (void * const list = Platform::Get_Dialog_Item(Window, 0x53F)) { // GetDlgItem 0x7E14A8
				WideChar shown[0x100];
				Format(shown, 0x100, u"[%s] %s", sender, text); // 0x81B460; swprintf 0x7CA564
				NetShare::List_Add_Text(Color_Value(color), shown, list); // 0x5E2820
			}
			if (!quiet) {
				VocClass::PlayGlobal(RulesClass::Instance->IncomingMessage, 0x2000, 1.0f); // +0x6AC; 0x750920
			}
			break;
		}
		case 0x69: // "Received timing packet" (0x82C648)
			GuestResponseTime = static_cast<int>(packet.ResponseTime); // +0x10 from +0x9A
			if (!GuestJoined) {
				OptionsChanged = true; // +0x09
			}
			break;
		case 0x74: // "Received Accept Options" (0x82CA9C)
			// The OK button enabled (EnableWindow 0x7E14A0; the item not
			// checked).
			Platform::Enable_Window(Platform::Get_Dialog_Item(Window, 1), 1);
			break;
		case 0x77:
			Send_Preview(); // 0x5BB290
			HeardAt = TickStopwatch::Instance.Value();
			break;
		default: // 0x6A "Received score screen packet" (0x82C628), others "Received packet" (0x82C5EC)
			break;
		}
	}
	// The elapsed ticks are compared unsigned. "Timeout: %d ticks since
	// last incoming packet" (0x82C67C) is compiled out.
	if (static_cast<unsigned>(TickStopwatch::Instance.Value() - HeardAt) > static_cast<unsigned>(Timeout)) {
		if (!quiet) {
			Host_Ok_Box("TXT_SYSTEM_NOT_RESPONDING", 0x895);
		}
		return true;
	}
	return false;
}

// gamemd 0x5BB290 ModemHost::Send_Preview() (?)
void ModemHost::Send_Preview()
{
	if (Platform_Stricmp(SessionClass::Instance.ScenarioFilename, "RandMap.Sed") != 0) { // 0xA8B8E0, 0x82BC30; _stricmp
		return;
	}
	// The debug prints (0x4068E0) are compiled out: "Starting map preview
	// upload", the sizes, "Failed to get SERIAL_PREVIEW_ACK".
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	ModemPacketType offer; // zeroed
	offer.Command = 0x75;
	modem.Send_Message(&offer, sizeof offer, 1); // 0x5F1BF0
	Countdown sending{SystemTimer::GetTime(), 600};
	while (modem.Num_Send() > 0) { // 0x5F1EA0
		if (sending.Left() == 0) {
			break;
		}
		Game::CallBack(); // 0x48D080
	}
	Countdown waiting{SystemTimer::GetTime(), 0x708};
	do {
		Game::CallBack();
		int reply[0xFC / 4] = {}; // the executable's 0xFC bytes are not cleared
		int length = 0;
		if (modem.Get_Message(reply, &length) > 0 && reply[0] == 0x76) { // 0x5F1C30
			int bytes = 0;
			// The preview is called through unchecked.
			void * image = nullptr;
			if constexpr (Fixes::Enabled) {
				// FIX ModemSendNoPreview: the executable makes the picture
				// through the lobby's preview unchecked (null when there is
				// none); this takes no picture then (as for a preview
				// without one: null, 0 bytes).
				image = ModemLobby::Preview != nullptr
					? ModemLobby::Preview->CreatePalettedPreview(0x40, bytes) // 0xAC1154; 0x642130
					: nullptr;
			} else {
				image = ModemLobby::Preview->CreatePalettedPreview(0x40, bytes); // 0xAC1154; 0x642130
			}
			// The packed picture goes into a block of four times its size
			// (operator new 0x7C8E17) through an LZO pipe of 0x2000-byte
			// blocks. Quirk kept: `image` is never freed.
			void * const block = ::operator new(static_cast<std::size_t>(bytes) * 4);
			BufferPipe sink(block, bytes * 4); // vtable 0x7E6200, in line; Buffer 0x43AD00
			LZOPipe packer(0, 0x2000); // 0x55C2B0
			packer.Put_To(&sink); // 0x631CC0
			int packed = packer.Put(image, bytes); // 0x55C350
			packed += packer.Flush(); // slot 1
			RawFileClass file("Preview.bin"); // 0x82CC50; 0x65CA80
			if (file.Exists(false)) { // 0x65CBF0
				file.DeleteFile(); // 0x65D190
			}
			file.Open(FileAccessMode::Write); // 0x65CB50
			file.WriteBytes(&bytes, 4); // 0x65CDD0
			file.WriteBytes(block, packed);
			file.Close(); // 0x65CCA0
			::operator delete(block); // 0x7C8B3D
			Send_Remote_File("Preview.bin", 1, false, false); // 0x694760, its answer dropped
			// The file (0x65CA00), the packer (0x55C310), the block pipe's
			// buffer (0x43AE50) and the pipe (0x631C80) are destroyed on
			// the way out.
			return;
		}
	} while (waiting.Left() != 0);
}

// gamemd 0x5BAC60 ModemHost::Start_Game(bool) (?)
bool ModemHost::Start_Game(bool load)
{
	// "ModemHost::StartGame enter" and "LoadGame = %s" (0x82CC04,
	// 0x82CBF4) are compiled out, as the other debug prints here.
	if (load) {
		return false;
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	ScenarioClass & scenario = *ScenarioClass::Instance; // 0xA8B230
	scenario.TechLevel = session.Config.ScenarioIndex; // +0x1254 from 0xA8B254
	// strcpy of the chosen map's file name (MultiMission +0x58, the vector
	// read unchecked) into the scenario's (+0x125C); both are 0x104 bytes,
	// bounded here.
	::MultiMission const * const map = session.MultiMission.Items[session.Config.ScenarioIndex]; // 0xA8B8CC
	std::strncpy(scenario.FileName, map->FileName, sizeof scenario.FileName - 1);
	scenario.FileName[sizeof scenario.FileName - 1] = 0;
	scenario.Difficulty2 = 1; // +0x610
	scenario.Difficulty1 = 1; // +0x60C
	session.MPlayerCount = 0; // 0xA8B54C
	// The two players, as ModemGuest::Start_Game makes them (the bytes the
	// executable leaves as the allocator gave them are zero here; a node
	// the full list does not take is leaked, quirk kept).
	NodeNameType * const self = new NodeNameType(); // 0x7C8E17
	new (self->Address) IPXAddressClass(); // 0x53ECB0
	WideChar name[20] = {};
	// wcscpy (0x7CA489) of CharToWideRing (0x735120) of the handle;
	// bounded by the node's 20 characters here.
	Copy_Wide(name, 20, CharToWideRing(session.Handle));
	std::memcpy(self->Name, name, sizeof name);
	self->Country = session.idxSide;   // +0x4B from 0xA8B3AC
	self->Color = session.PlayerColor; // +0x53 from 0xA8B394
	self->Time = -1;                   // +0x73
	NodeNameType::Array.AddItem(self); // 0xA8DA74
	NodeNameType * const guest = new NodeNameType();
	new (guest->Address) IPXAddressClass();
	Copy_Wide(name, 20, GuestName); // +0x22
	std::memcpy(guest->Name, name, sizeof name);
	guest->Country = GuestCountry; // +0x50
	guest->Color = GuestColor;     // +0x4C
	guest->Time = -1;
	NodeNameType::Array.AddItem(guest);
	if (NodeNameType::Array.Count != 2) { // 0xA8DA84
		return false;
	}
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	ModemPacketType go; // zeroed
	go.Command = 0x67;
	unsigned response = modem.Response_Time(); // 0x5F1EE0
	// The guest's (+0x10) when it heard one (not the 10000 the dialog
	// starts with) and it is larger (compared unsigned).
	if (GuestResponseTime != 10000 && response < static_cast<unsigned>(GuestResponseTime)) {
		response = static_cast<unsigned>(GuestResponseTime);
	}
	go.ResponseTime = response; // +0x9A
	GameOptionsClass::Instance.GameSpeed = session.Config.GameSpeed; // 0xA8EB60 from 0xA8B268
	Game::Network::FrameSendRate = 5;  // 0xA8B554
	Game::Network::LatencyFudge = 0;   // 0xA8DB9C
	session.PrecalcMaxAhead = 0;        // 0xA8B56C
	session.PrecalcDesiredFrameRate = 0; // 0xA8B570
	if (session.CommProtocol == 2) { // 0xA8B24C
		unsigned const ahead = ((response >> 3) + 4) / 5 * 5; // compared unsigned
		Game::Network::MaxAhead = ahead > 10 ? static_cast<int>(ahead) : 10; // 0xA8B550
	} else {
		int const ahead = static_cast<int>(response >> 3); // compared signed
		Game::Network::MaxAhead = ahead > 5 ? ahead : 5;
	}
	go.Stamp = static_cast<unsigned char>(session.unknown_28F8); // 0xA8DB30
	modem.Send_Message(&go, sizeof go, 1); // 0x5F1BF0
	char const * const file = "D:\\ra2mdpost\\ModemHst.cpp"; // 0x82C9A4
	WideChar const * const text = StringTable::LoadString("TXT_SENDING_GO", nullptr, file, 0x9EC); // 0x82CBE4; 0x734E60
	void * const dialog = UI::BeginStatusDialog(text, nullptr, nullptr); // 0x623230
	if (dialog != nullptr) {
		UI::FocusOnWindow(dialog); // 0x622800
	}
	int start = TickStopwatch::Instance.Value(); // 0x887338, read in line
	for (;;) {
		// The elapsed ticks are compared unsigned: while packets wait,
		// until 1,800 ticks; then until 60 in all.
		if (modem.Num_Send() != 0) { // 0x5F1EA0
			if (static_cast<unsigned>(TickStopwatch::Instance.Value() - start) < 0x708) {
				Game::CallBack(); // 0x48D080
				Message_Pump();   // 0x5D4D50
				modem.Service();  // 0x5F1C60
				continue;
			}
		}
		if (static_cast<unsigned>(TickStopwatch::Instance.Value() - start) >= 0x3C) {
			break;
		}
		Game::CallBack();
		Message_Pump();
		modem.Service();
	}
	if (dialog != nullptr) {
		UI::SetDialogStatus(dialog, StringTable::LoadString("TXT_WAITING_GO", nullptr, file, 0x9FD)); // 0x82CBD4; 0x623310
	}
	start = TickStopwatch::Instance.Value();
	do {
		Game::CallBack();
		Message_Pump();
		modem.Service();
		alignas(4) unsigned char reply[0xFC] = {}; // the executable's are not cleared
		int length = 0;
		if (modem.Get_Message(reply, &length) > 0) { // 0x5F1C30
			int command = 0;
			std::memcpy(&command, reply, sizeof command);
			if (command == 0x72) { // "Received GO message"
				break;
			}
			if (command == 0x73) {
				WideChar const * const cancel = StringTable::LoadString("TXT_CANCEL", nullptr, file, 0xA16); // 0x825FD0
				WideChar const * const message = StringTable::LoadString("TXT_NO_EXPANSION_SCENARIO", nullptr, file, 0xA16); // 0x82CB70
				WWMessageBox box(u" "); // 0x82083C
				box.Process(message, cancel, nullptr, nullptr, false); // 0x5D3490
				HeardAt = TickStopwatch::Instance.Value(); // +0x14
				// "*** Guest doesn't have scenario!" Quirk kept: the status
				// dialog is left open.
				return false;
			}
			if (command == 0x6E) { // "About to call Send_Remote_File"
				Send_Remote_File(scenario.FileName, 1, false, false); // 0x694760, its answer dropped
				break;
			}
		}
	} while (static_cast<unsigned>(TickStopwatch::Instance.Value() - start) < 0x4B0);
	if (dialog != nullptr) {
		UI::EndDialog(dialog); // 0x622720
	}
	modem.Init_Send_Queue(); // 0x5F19C0
	session.InLobby = false;  // 0xA8D60E
	scenario.TechLevel = session.Config.ScenarioIndex;
	session.MPlayerCount = NodeNameType::Array.Count;
	unsigned const bridges = static_cast<unsigned>(session.Config.BridgeDestruction) & 1u; // 0xA8B260
	unsigned const truce = static_cast<unsigned>(session.Config.HarvesterTruce) & 1u;      // 0xA8B31D
	EventClass::SpecialFlags = ((bridges << 4 | truce) << 11) | (EventClass::SpecialFlags & 0xFFFF77FFu) | 0xC0u;
	Unsorted::CurrentFrame = 0; // 0xA8ED84
	session.CommProtocol = 2;   // 0xA8B24C
	scenario.SpecialFlags &= ~static_cast<unsigned>(ScenarioFlag::FixedAlliance);
	session.Config.AlliesAllowed = true; // 0xA8B31C
	// ScenarioFlags::Nothing (0x6B8B10): an empty function.
	return true;
}

// gamemd 0x5B8CE0 ModemHost::ReadDialog() (?)
bool ModemHost::ReadDialog()
{
	// The debug prints (0x4068E0) of each value are compiled out.
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	GameOptionsType & config = session.Config;
	int const players = NetShare::MapPlayerCount(config.ScenarioIndex); // 0xA8B254; 0x5E6520
	int needed = 2;
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x552)) {
		needed = Position(bar) + 2;
	}
	if (players < needed) {
		char const * const file = "D:\\ra2mdpost\\ModemHst.cpp"; // 0x82C9A4
		WideChar const * const format = StringTable::LoadString("TXT_SCENARIO_TOO_SMALL", nullptr, file, 0x2F7); // 0x82C9FC
		WideChar text[0x100];
		Format(text, 0x100, format, players); // swprintf 0x7CA564
		WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, file, 0x2F8); // 0x825FB0
		WWMessageBox box(u" "); // 0x82083C
		box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
		return false;
	}
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x5C1)) {
		// The executable's buffer is not cleared; a box that writes
		// nothing leaves an empty name here.
		WideChar name[0x15] = {};
		Platform::Send_Message(box, 0x4B3, 0x14, reinterpret_cast<std::intptr_t>(name));
		// WideToCharString with no limit (-1) into the 20-byte Handle;
		// bounded here to 19 characters and the NUL.
		WideToCharString(session.Handle, name, 0x13); // 0xA8B380; 0x735090
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x405)) {
		session.PlayerColor = static_cast<int>(Platform::Send_Message(combo, 0x147, 0, 0)); // CB_GETCURSEL; 0xA8B394
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x667)) {
		std::intptr_t const selected = Platform::Send_Message(combo, 0x147, 0, 0);
		session.idxSide = static_cast<int>(Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(selected), 0)); // CB_GETITEMDATA; 0xA8B3AC
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x669)) {
		config.UnitCount = Position(bar); // TBM_GETPOS; 0xA8B270
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x550)) {
		Unsorted::TechLevel = Position(bar); // 0x822CF4
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x402)) {
		config.Money = Position(bar); // 0xA8B25C
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x552)) {
		config.AIPlayers = Position(bar); // 0xA8B274
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x529)) {
		config.GameSpeed = 6 - Position(bar); // 0xA8B268
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x553)) {
		config.AIDifficulty = Position(bar); // 0xA8B278
	}
	struct Box
	{
		int Id;
		bool GameOptionsType::* Option;
	};
	// In the executable's order. The debug lines of SWAllowed and
	// BuildOffAlly print ShortGame (compiled out).
	static Box const boxes[] = {
		{0x66B, &GameOptionsType::MCVRedeploy},       // 0xA8B320
		{0x66A, &GameOptionsType::Bases},             // 0xA8B258
		{0x54C, &GameOptionsType::Crates},            // 0xA8B261
		{0x54D, &GameOptionsType::FogOfWar},          // 0xA8B31F
		{0x624, &GameOptionsType::BridgeDestruction}, // 0xA8B260
		{0x596, &GameOptionsType::HarvesterTruce},    // 0xA8B31D
		{0x54E, &GameOptionsType::ShortGame},         // 0xA8B262
		{0x69A, &GameOptionsType::SWAllowed},         // 0xA8B263
		{0x69D, &GameOptionsType::BuildOffAlly},      // 0xA8B264
		{0x551, &GameOptionsType::MultiEngineer},     // 0xA8B26C
	};
	for (Box const & entry : boxes) {
		if (void * const box = Platform::Get_Dialog_Item(Window, entry.Id)) {
			config.*entry.Option = Checked(box); // BM_GETCHECK is 1
		}
	}
	return true;
}

namespace {

// A trackbar given its range (TBM_SETRANGE 0x406, redrawn; `range` is the
// maximum << 16 | the minimum) and position (TBM_SETPOS 0x405, redrawn).
void Set_Bar(void * bar, std::uint32_t range, int position)
{
	Platform::Send_Message(bar, 0x406, 1, static_cast<std::intptr_t>(range));
	Platform::Send_Message(bar, 0x405, 1, position);
}

// The trackbar range of `minimum`..`maximum`: the executable reads the low
// word of each (a 16-bit load).
std::uint32_t Range(int minimum, int maximum)
{
	return (static_cast<std::uint32_t>(maximum) & 0xFFFFu) << 16 | (static_cast<std::uint32_t>(minimum) & 0xFFFFu);
}

} // namespace

// gamemd 0x5B4EE0 ModemGuest::InitDialog() (?)
void ModemGuest::InitDialog()
{
	// The debug prints (0x4068E0) of each value are compiled out.
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	GameOptionsType & config = session.Config;
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x5C1)) { // GetDlgItem 0x7E14A8
		Platform::Send_Message(box, 0xC5, 0x13, 0); // EM_LIMITTEXT; SendMessageA 0x7E14A4
		Platform::Send_Message(box, 0x4B2, 0, reinterpret_cast<std::intptr_t>(CharToWideRing(session.Handle))); // 0xA8B380; 0x735120
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x405)) {
		Platform::Send_Message(combo, 0x14B, 0, 0); // CB_RESETCONTENT
		static char const * const names[8] = {"TXT_GOLD", "TXT_RED", "TXT_BLUE", "TXT_GREEN", "TXT_ORANGE",
			"TXT_SKY_BLUE", "TXT_PURPLE", "TXT_PINK"}; // 0x82C528 .. 0x82C4D4
		for (int i = 0; i < 8; ++i) {
			WideChar const * const name = StringTable::LoadString(names[i], nullptr, "D:\\ra2mdpost\\ModemGst.cpp",
				0x118 + i); // 0x82C534; 0x734E60
			Platform::Send_Message(combo, 0x4C1, static_cast<std::uintptr_t>(-1), reinterpret_cast<std::intptr_t>(name));
		}
		for (int i = 0; i < 8; ++i) {
			Platform::Send_Message(combo, 0x498, static_cast<std::uintptr_t>(i), GDlgSupp::ColorValues[i]); // the swatches, 0x8316A8
		}
		session.PlayerColor = session.Color; // 0xA8B394 = 0xA8B3B4
		Platform::Send_Message(combo, 0x14E, static_cast<std::uintptr_t>(session.PlayerColor), 0); // CB_SETCURSEL
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x667)) {
		Platform::Send_Message(combo, 0x14B, 0, 0); // CB_RESETCONTENT
		for (int i = 0; i < HouseTypeClass::Array.Count; ++i) { // 0xA83C9C, the count read each turn
			int at = i;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 ListIndex (Ares 0.2): in ListIndex= order.
				at = Library::Gamma2::Listed_Country(i, HouseTypeClass::Array.Count);
				if (at < 0) {
					continue;
				}
			}
			HouseTypeClass const * const house = HouseTypeClass::Array.Items[at];
			if (house->Multiplay) { // +0x1A5
				std::intptr_t const index = Platform::Send_Message(combo, 0x4C2, 0,
					reinterpret_cast<std::intptr_t>(house->UIName)); // +0x60
				Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(index), at); // CB_SETITEMDATA
			}
		}
		int const selected = ComboData::Find(combo, -1, session.idxSide); // 0xA8B3AC; 0x776E10
		Platform::Send_Message(combo, 0x14E, static_cast<std::uintptr_t>(static_cast<unsigned>(selected)), 0);
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x669)) {
		RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
		Set_Bar(bar, Range(rules.MinUnitCount, rules.MaxUnitCount), config.UnitCount); // +0x1490, +0x1498; 0xA8B270
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x550)) {
		Set_Bar(bar, 0xA0001, Unsorted::TechLevel); // 1..10; 0x822CF4
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x402)) {
		RulesClass const & rules = *RulesClass::Instance;
		Set_Bar(bar, Range(rules.MinMoney, rules.MaxMoney), config.Money); // +0x1480, +0x1488; 0xA8B25C
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x552)) {
		Set_Bar(bar, 0x60000, config.AIPlayers); // 0..6; 0xA8B274
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x529)) {
		Set_Bar(bar, 0x60000, 6 - config.GameSpeed); // 0xA8B268
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x553)) {
		Set_Bar(bar, 0x20000, config.AIDifficulty); // 0..2; 0xA8B278
	}
	struct Box
	{
		int Id;
		bool GameOptionsType::* Option;
	};
	// In the executable's order (not ReadDialog's).
	static Box const boxes[] = {
		{0x66B, &GameOptionsType::MCVRedeploy},       // 0xA8B320
		{0x66A, &GameOptionsType::Bases},             // 0xA8B258
		{0x54E, &GameOptionsType::ShortGame},         // 0xA8B262
		{0x69A, &GameOptionsType::SWAllowed},         // 0xA8B263
		{0x69D, &GameOptionsType::BuildOffAlly},      // 0xA8B264
		{0x551, &GameOptionsType::MultiEngineer},     // 0xA8B26C
		{0x54C, &GameOptionsType::Crates},            // 0xA8B261
		{0x54D, &GameOptionsType::FogOfWar},          // 0xA8B31F
		{0x624, &GameOptionsType::BridgeDestruction}, // 0xA8B260
		{0x596, &GameOptionsType::HarvesterTruce},    // 0xA8B31D
	};
	for (Box const & entry : boxes) {
		if (void * const box = Platform::Get_Dialog_Item(Window, entry.Id)) {
			Platform::Send_Message(box, 0xF1, config.*entry.Option ? 1 : 0, 0); // BM_SETCHECK: the byte is 1
		}
	}
	VersionClass::Instance.Init_Clipping(); // 0xA8ECE0; 0x74FD50
	if (ModemLobby::Preview != nullptr) { // 0xAC1154
		delete ModemLobby::Preview; // ~PreviewClass 0x6406F0, operator delete 0x7C8B3D
		ModemLobby::Preview = nullptr;
	}
	char * const connect = NullModemDialogs::ConnectText; // 0xAC1288
	// strlen in the executable; bounded here to the 80-byte array (the
	// same length for any text that ends inside it).
	if (strnlen(connect, sizeof NullModemDialogs::ConnectText) > 0x4E) {
		connect[0x4F] = 0; // 0xAC12D7
	}
	if (connect[0] != 0) {
		// Show_Chat (0x5B6EB0) inlined with the empty wide string (0x887734)
		// as the text: its null test always passes.
		WideChar wide[0x400]; // the executable's 2,048-byte buffer
		// CharToWideString (0x735060) with no limit (-1); bounded here to
		// the buffer (the text is at most 79 characters).
		CharToWideString(wide, connect, 0x3FF);
		if (void * const list = Platform::Get_Dialog_Item(Window, 0x53F)) {
			WideChar shown[0x100];
			Format(shown, 0x100, u"[%s] %s", wide, u""); // 0x81B460; swprintf 0x7CA564
			NetShare::List_Add_Text(NoColorValue, shown, list); // 0x7EEF44; 0x5E2820
		}
	}
	connect[0] = 0;
	NullModemClass::Instance.Reset_Response_Time(true); // 0xA8EA70; 0x5F1F00
	session.InLobby = true;                              // 0xA8D60E
	NetShare::DeleteNodes(NodeNameType::Array);          // 0xA8DA74; 0x5C6120
	config.MapDescription[0] = 0;                        // 0xA8B322
}

// ---- Wave 22b: the two dialogs' loops, the guest's messages, options and
// preview, the host's init and map choice.

ModemHost * ModemHost::Active = nullptr; // 0xABF10C
bool ModemHost::FirstInit = true;        // 0x82C938

namespace {

// The guest's boxes (0x5B6020): as Host_Ok_Box, the source file
// ModemGst.cpp (0x82C534) at `line`.
void Guest_Ok_Box(char const * label, int line)
{
	WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, "D:\\ra2mdpost\\ModemGst.cpp", line); // 0x825FB0; 0x734E60
	WideChar const * const text = StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\ModemGst.cpp", line);
	WWMessageBox box(u" "); // 0x82083C
	box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
}

// A dialog template's integer resource name.
char const * Template(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

int Now()
{
	return TickStopwatch::Instance.Value(); // 0x887338 .. 0x887340
}

// The lobby's preview replaced by the random map's picture: the old one
// deleted (~PreviewClass 0x6406F0, operator delete), a new one (operator
// new(4), PreviewClass() 0x6406E0; null kept for a failed new in the
// executable, new throws here) reads RandMap.img (ReadPCXPreview,
// 0x641DB0, 0x829ABC); without a picture the preview fetched for
// `window` (NetShare::Fetch_Preview, 0x5E74E0).
void Random_Map_Preview(void * window)
{
	if (ModemLobby::Preview != nullptr) { // 0xAC1154
		delete ModemLobby::Preview;
	}
	ModemLobby::Preview = new PreviewClass();
	ModemLobby::Preview->ReadPCXPreview("RandMap.img"); // its answer dropped
	if (ModemLobby::Preview->ImageSurface == nullptr) { // +0x00
		NetShare::Fetch_Preview(window);
	}
}

// Whether the setup's chosen map (SessionClass::MultiMission at
// ScenarioIndex, read unchecked) is the random map (_stricmp 0x7C8D20 of
// its FileName, +0x58, with "RandMap.Sed", 0x82BC30).
bool Random_Map_Chosen()
{
	SessionClass const & session = SessionClass::Instance;
	return Platform_Stricmp(session.MultiMission.Items[session.Config.ScenarioIndex]->FileName, "RandMap.Sed") == 0;
}

} // namespace

// gamemd 0x5B4B10 ModemGuest::Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t ModemGuest::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	// The dialog's object (window long 8), read for every message and
	// never checked for null.
	ModemGuest * const self = reinterpret_cast<ModemGuest *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474
	SessionClass & session = SessionClass::Instance;
	if (message == 2) { // WM_DESTROY: the lobby's preview deleted (~PreviewClass 0x6406F0, then delete)
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			delete ModemLobby::Preview;
			ModemLobby::Preview = nullptr;
		}
		return 0;
	}
	if (message == 0xF) { // WM_PAINT
		if (ModemLobby::Preview != nullptr) {
			ModemLobby::Preview->DrawStartPoints(dialog); // 0x640710
		}
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	}
	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	int const id = static_cast<int>(wParam & 0xFFFF);
	unsigned const code = static_cast<unsigned>(wParam >> 16);
	switch (id) {
	case 1: { // OK: the button disabled and the options accepted (0x74, acknowledged)
		if (code != 0) {
			return 0;
		}
		if (void * const button = Platform::Get_Dialog_Item(self->Window, 1)) { // 0x7E14A8
			Platform::Enable_Window(button, 0); // 0x7E14A0
		}
		ModemPacketType packet = ModemPacketType{}; // 0xFA bytes cleared (rep stos)
		packet.Command = 0x74;
		NullModemClass::Instance.Send_Message(&packet, sizeof(packet), 1); // 0xA8EA70; 0x5F1BF0
		return 0;
	}
	case 2: // cancel: the dialog read, Result 2
		if (code != 0) {
			return 0;
		}
		self->ReadDialog(); // 0x5B56F0
		self->Result = 2;   // +0x04
		return 0;
	case 0x405: // the colour combo (CBN_SELCHANGE)
		if (code == 1) {
			self->Read_Color(); // 0x5B59B0
		}
		return 0;
	case 0x540: { // the chat box (0x501: the line entered)
		if (code != 0x501) {
			return 0;
		}
		void * const edit = Platform::Get_Dialog_Item(self->Window, 0x540);
		if (edit == nullptr) {
			return 0;
		}
		// The procedure's frame from the packet (esp+0x3C) to the line
		// (esp+0x138, 0x100 characters): the copy of the line into the
		// packet at +0x19 runs on into the line itself when it is longer
		// than the packet holds, as on the executable's stack.
		alignas(4) unsigned char frame[0xFC + 0x200] = {};
		unsigned char * const packetBytes = frame;
		WideChar * const text = reinterpret_cast<WideChar *>(frame + 0xFC);
		Platform::Send_Message(edit, 0x4B3, 0x100, reinterpret_cast<std::intptr_t>(text));
		Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(u"")); // 0x887734, the empty text
		if (text[0] == 0 || text[0] == 0xD) { // wcslen 0x7CA405; a lone carriage return
			return 0;
		}
		wcstrim(text); // 0x727D60 (its answer, the text, is tested for null)
		ModemPacketType packet = ModemPacketType{}; // 0xFA bytes cleared (rep stos)
		packet.Command = 0x68;
		Put_Handle(packet.Name); // strcpy of the Handle (0xA8B380)
		packet.Stamp = static_cast<unsigned char>(session.PlayerColor); // +0x18; 0xA8B394
		std::memcpy(packetBytes, &packet, sizeof(packet));
		if constexpr (Fixes::Enabled) {
			// FIX ModemGuestChatOverlap: the executable copies the whole
			// line (wcscpy 0x7CA489) into the 0xFA-byte packet at +0x19, a
			// longer line running on into the line's own buffer behind the
			// packet; this copies what the packet holds and leaves the line
			// as typed.
			std::size_t const units = (0xFA - 0x19) / 2;
			std::size_t n = 0;
			for (; n + 1 < units && text[n] != 0; ++n) {
				std::memcpy(packetBytes + 0x19 + 2 * n, &text[n], 2);
			}
			WideChar const end = 0;
			std::memcpy(packetBytes + 0x19 + 2 * n, &end, 2);
		} else {
			// wcscpy forward, unit by unit, within the frame.
			unsigned char * to = packetBytes + 0x19;
			unsigned char const * from = frame + 0xFC;
			for (;;) {
				WideChar unit;
				std::memcpy(&unit, from, 2);
				std::memmove(to, &unit, 2);
				to += 2;
				from += 2;
				if (unit == 0) {
					break;
				}
			}
		}
		NullModemClass & modem = NullModemClass::Instance;
		modem.Send_Message(packetBytes, 0xFA, 1); // 0x5F1BF0
		modem.Service(); // 0x5F1C60
		WideChar const * const name = CharToWideRing(session.Handle); // 0x735120
		self->Show_Chat(name, session.PlayerColor, text); // 0x5B6EB0
		return 0;
	}
	case 0x5C1: { // the name box (0x501 entered, 0x300 EN_CHANGE)
		if (code != 0x501 && code != 0x300) {
			return 0;
		}
		void * const box = Platform::Get_Dialog_Item(self->Window, 0x5C1);
		if (box == nullptr) {
			return 0;
		}
		WideChar name[0x16];
		Platform::Send_Message(box, 0x4B3, 0x15, reinterpret_cast<std::intptr_t>(name));
		wcstrim(name); // 0x727D60
		if (code != 0x300) {
			Platform::Send_Message(box, 0x4B2, 0, reinterpret_cast<std::intptr_t>(name));
		}
		if constexpr (Fixes::Enabled) {
			// FIX ModemGuestHandleBound: the executable narrows the name
			// with no limit (-1) into the 20-byte Handle; the box takes 19
			// characters (InitDialog), and this narrows at most 19.
			WideToCharString(session.Handle, name, 0x13); // 0xA8B380; 0x735090
		} else {
			WideToCharString(session.Handle, name, -1); // 0xA8B380; 0x735090
		}
		self->OptionsChanged = true;  // +0x09
		self->SettingsChanged = true; // +0x08
		return 0;
	}
	case 0x667: { // the side combo (CBN_SELCHANGE): Read_Side in line
		if (code != 1) {
			return 0;
		}
		void * const combo = Platform::Get_Dialog_Item(self->Window, 0x667);
		if (combo == nullptr) {
			return 0;
		}
		std::intptr_t const selected = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
		if (selected == -1) {
			return 0;
		}
		session.idxSide = static_cast<int>(Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(selected), 0)); // CB_GETITEMDATA; 0xA8B3AC
		self->OptionsChanged = true;
		self->SettingsChanged = true;
		return 0;
	}
	default:
		return 0;
	}
}

namespace {

// A check box of the host's dialog (when it has it) read into `option`;
// the options-changed flag set.
void Host_Box(ModemHost * self, int id, bool & option)
{
	void * const box = Platform::Get_Dialog_Item(self->Window, id); // 0x7E14A8
	if (box == nullptr) {
		return;
	}
	option = Checked(box); // BM_GETCHECK
	self->OptionsChanged = true; // +0x09
}

} // namespace

// gamemd 0x5B7970 ModemHost::Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
// gamemd 0x5B7B30 ModemHost::Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (no function starts there: inside the one above, mid-instruction)
std::intptr_t ModemHost::Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	// The dialog's object (window long 8), read for every message and
	// never checked for null.
	ModemHost * const self = reinterpret_cast<ModemHost *>(Platform::Get_Window_Long(dialog, 8)); // GetWindowLongA 0x7E1474
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	if (message == 0x114 || message == 0x115) { // WM_HSCROLL, WM_VSCROLL: a trackbar moved (lParam)
		void * const bar = reinterpret_cast<void *>(lParam);
		if (Platform::Get_Dialog_Item(dialog, 0x669) == bar) {
			// Read_Unit_Count in line.
			if (void * const units = Platform::Get_Dialog_Item(self->Window, 0x669)) {
				config.UnitCount = Position(units); // TBM_GETPOS; 0xA8B270
				self->OptionsChanged = true;
			}
		} else if (Platform::Get_Dialog_Item(dialog, 0x550) == bar) {
			self->Read_Tech_Level(); // 0x5B9680
		} else if (Platform::Get_Dialog_Item(dialog, 0x402) == bar) {
			self->Read_Money(); // 0x5B96B0
		} else if (Platform::Get_Dialog_Item(dialog, 0x552) == bar) {
			self->Read_AI_Players(); // 0x5B96E0
		} else if (Platform::Get_Dialog_Item(dialog, 0x553) == bar) {
			self->Read_AI_Difficulty(); // 0x5B9750
		} else if (Platform::Get_Dialog_Item(dialog, 0x529) == bar) {
			self->Read_Game_Speed(); // 0x5B9710
		}
		return 0;
	}
	if (message == 2) { // WM_DESTROY: the lobby's preview deleted (its deleting destructor 0x5BB560)
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			delete ModemLobby::Preview;
			ModemLobby::Preview = nullptr;
		}
		return 0;
	}
	if (message == 0xF) { // WM_PAINT
		if (ModemLobby::Preview != nullptr) {
			ModemLobby::Preview->DrawStartPoints(dialog); // 0x640710
		}
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 0;
	}
	if (message != 0x111) { // WM_COMMAND
		return 0;
	}
	int const id = static_cast<int>(wParam & 0xFFFF);
	unsigned const code = static_cast<unsigned>(wParam >> 16);
	// The ids from 0x5AA on through a byte table (0x5B81F8) into a jump
	// table (0x5B81D4); the check boxes take any notification.
	switch (id) {
	case 1: // OK: a dialog that reads sends the options and starts
		if (code == 0 && self->ReadDialog()) { // 0x5B8CE0
			self->Send_Options(); // 0x5BA660
			self->Result = 1;     // +0x04
		}
		return 0;
	case 2: // cancel: the dialog read (its answer dropped), Result 2
		if (code == 0) {
			self->ReadDialog();
			self->Result = 2;
		}
		return 0;
	case 0x405: { // the colour combo (CBN_SELCHANGE): Read_Color in line
		if (code != 1) {
			return 0;
		}
		void * const combo = Platform::Get_Dialog_Item(self->Window, 0x405);
		if (combo == nullptr) {
			return 0;
		}
		std::intptr_t const color = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
		if (color == -1) {
			return 0;
		}
		session.PlayerColor = static_cast<int>(color); // 0xA8B394
		self->OptionsChanged = true;
		self->SettingsChanged = true;
		// 0x8316A8 for 0..7, else the word at 0x7EEF44.
		Platform::Send_Message(combo, 0x498, 0, Color_Value(static_cast<int>(color)));
		return 0;
	}
	case 0x540: { // the chat box (0x501: the line entered)
		if (code != 0x501) {
			return 0;
		}
		WideChar text[0x100] = {}; // cleared first (rep stos 0x80 words)
		void * const edit = Platform::Get_Dialog_Item(self->Window, 0x540);
		if (edit == nullptr) {
			return 0;
		}
		Platform::Send_Message(edit, 0x4B3, 0x100, reinterpret_cast<std::intptr_t>(text));
		Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(u"")); // 0x887734, the empty text
		if (text[0] == 0 || text[0] == 0xD) { // wcslen 0x7CA405; a lone carriage return
			return 0;
		}
		wcstrim(text); // 0x727D60
		self->Send_Chat(text); // 0x5BA970
		return 0;
	}
	case 0x54C:
		Host_Box(self, 0x54C, config.Crates); // 0xA8B261
		return 0;
	case 0x54D:
		Host_Box(self, 0x54D, config.FogOfWar); // 0xA8B31F
		return 0;
	case 0x54E: { // short game: it needs bases, so the bases box is checked too
		void * const box = Platform::Get_Dialog_Item(self->Window, 0x54E);
		if (box == nullptr) {
			return 0;
		}
		config.ShortGame = Checked(box); // 0xA8B262
		self->OptionsChanged = true;
		if (config.ShortGame && Platform::Get_Dialog_Item(self->Window, 0x66A) != nullptr) {
			config.Bases = true; // 0xA8B258
			Platform::Send_Dialog_Item_Message(self->Window, 0x66A, 0xF1, 1, 0); // BM_SETCHECK; 0x7E1490
		}
		return 0;
	}
	case 0x551:
		Host_Box(self, 0x551, config.MultiEngineer); // 0xA8B26C
		return 0;
	case 0x596:
		Host_Box(self, 0x596, config.HarvesterTruce); // 0xA8B31D
		return 0;
	case 0x5AA: // the map button: the map list
		if (code == 0) {
			self->Select_Map(); // 0x5B9A60
		}
		return 0;
	case 0x5C1: { // the name box (0x501 entered, 0x300 EN_CHANGE)
		if (code != 0x501 && code != 0x300) {
			return 0;
		}
		void * const box = Platform::Get_Dialog_Item(self->Window, 0x5C1);
		if (box == nullptr) {
			return 0;
		}
		WideChar name[0x14];
		Platform::Send_Message(box, 0x4B3, 0x14, reinterpret_cast<std::intptr_t>(name));
		wcstrim(name); // 0x727D60
		if (code != 0x300) {
			Platform::Send_Message(box, 0x4B2, 0, reinterpret_cast<std::intptr_t>(name));
		}
		// Narrowed through the ring (0x7350C0) and copied in line (strcpy)
		// into the 20-byte Handle: the box gives at most 19 characters.
		char const * const narrow = WideToCharRing(name);
		std::strcpy(session.Handle, narrow); // 0xA8B380
		self->OptionsChanged = true;
		self->SettingsChanged = true;
		return 0;
	}
	case 0x624:
		Host_Box(self, 0x624, config.BridgeDestruction); // 0xA8B260
		return 0;
	case 0x667: { // the side combo (CBN_SELCHANGE): an item without data is ignored
		if (code != 1) {
			return 0;
		}
		void * const combo = Platform::Get_Dialog_Item(self->Window, 0x667);
		if (combo == nullptr) {
			return 0;
		}
		std::intptr_t const selected = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
		if (selected == -1) {
			return 0;
		}
		std::intptr_t const side = Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
		if (side == -1) {
			return 0;
		}
		session.idxSide = static_cast<int>(side); // 0xA8B3AC
		self->OptionsChanged = true;
		self->SettingsChanged = true;
		return 0;
	}
	case 0x66A: { // bases: without them no short game, so that box is cleared
		void * const box = Platform::Get_Dialog_Item(self->Window, 0x66A);
		if (box == nullptr) {
			return 0;
		}
		config.Bases = Checked(box); // 0xA8B258
		if (!config.Bases && Platform::Get_Dialog_Item(self->Window, 0x54E) != nullptr) {
			config.ShortGame = false; // 0xA8B262
			Platform::Send_Dialog_Item_Message(self->Window, 0x54E, 0xF1, 0, 0); // BM_SETCHECK
		}
		self->OptionsChanged = true;
		return 0;
	}
	case 0x66B:
		Host_Box(self, 0x66B, config.MCVRedeploy); // 0xA8B320
		return 0;
	case 0x69A:
		Host_Box(self, 0x69A, config.SWAllowed); // 0xA8B263
		return 0;
	case 0x69D:
		// Quirk kept: the build-off-ally box goes into ShortGame (0xA8B262),
		// as Read_Short_Game_Box does.
		Host_Box(self, 0x69D, config.ShortGame);
		return 0;
	default:
		return 0;
	}
}

// The map list's idle work (0x5E66F0) ends in it for a modem game.
// gamemd 0x5BB260 ModemHost::Lobby_Service() (?)
bool ModemHost::Lobby_Service()
{
	if (Active != nullptr) { // 0xABF10C
		Active->Process(false);         // 0x5B9F30
		Active->Handle_Message(true);   // 0x5BA060, its answer dropped
	}
	Game::CallBack(); // 0x48D080
	return false;
}

// gamemd 0x5B49B0 ModemGuest::Dialog() (?)
bool ModemGuest::Dialog()
{
	// The trace texts ("ModemGuest::Dialog enter", 0x82C36C, and the exit
	// line with "true" / "false") go to 0x4068E0, which prints nothing.
	Result = -1; // +0x04
	Window = UI::BeginDialog(Template(0xF2), &Dialog_Proc, 0); // 0x622650; the procedure 0x5B4B10
	if (Window == nullptr) {
		return false;
	}
	Platform::Set_Window_Long(Window, 8, reinterpret_cast<std::intptr_t>(this)); // SetWindowLongA 0x7E1470
	InitDialog();              // 0x5B4EE0
	UI::FocusOnWindow(Window); // 0x622800
	SettingsChanged = false;   // +0x08
	OptionsChanged = true;     // +0x09
	OptionsSentAt = Now();     // +0x0C
	unknown_10 = 10000;        // +0x10
	HeardAt = Now();           // +0x14
	Timeout = 0x4B0;           // +0x18
	HeartbeatAt = 0;           // +0x1C
	HostName[0] = 0;           // +0x20
	HostColor = -1;            // +0x48
	HostCountry = -1;          // +0x4C
	RulesCRC = Rules_INI_CRC(); // +0x50; 0x679D90
	Read_Art_INI();             // 0x679EE0
	ArtCRC = Art_INI_CRC();     // +0x54; 0x679EC0
	AICRC = AI_INI_CRC();       // +0x58; 0x679ED0
	while (Result < 0) {
		if (UI::Updated()) { // 0x623120
			break;
		}
		Process(false); // 0x5B5EF0
		if (Handle_Message()) { // 0x5B6020
			break;
		}
		Refresh_Dialog_Frame(false); // 0x532100
	}
	UI::EndDialog(Window); // 0x622720
	if (SettingsChanged) {
		SessionClass::Instance.Write_Settings(); // 0x6990A0
	}
	if (Result == 1) {
		return true;
	}
	if (Result == 2) {
		Sign_Off(); // 0x5B6F30
	}
	return false;
}

// gamemd 0x5B77E0 ModemHost::Dialog() (?)
bool ModemHost::Dialog()
{
	// The trace texts ("ModemHost::Dialog enter", 0x82C958, and the exit
	// line) go to 0x4068E0, which prints nothing.
	bool started = false;
	Result = -1; // +0x04
	Window = UI::BeginDialog(Template(0xF1), &Dialog_Proc, 0); // 0x622650; the procedure 0x5B7970
	if (Window == nullptr) {
		return false; // Result -1: no sign-off, no settings
	}
	Platform::Set_Window_Long(Window, 8, reinterpret_cast<std::intptr_t>(this)); // SetWindowLongA 0x7E1470
	InitDialog();              // 0x5B82F0
	UI::FocusOnWindow(Window); // 0x622800
	SettingsChanged = false;   // +0x08
	OptionsChanged = true;     // +0x09
	OptionsSentAt = Now();     // +0x0C
	GuestResponseTime = 10000; // +0x10
	HeardAt = Now();           // +0x14
	Timeout = 0x4B0;           // +0x18
	HeartbeatAt = 0;           // +0x1C
	GuestJoined = false;       // +0x20
	GuestName[0] = 0;          // +0x22
	GuestColor = -1;           // +0x4C
	GuestCountry = -1;         // +0x50
	Active = this;             // 0xABF10C
	RulesCRC = Rules_INI_CRC(); // +0x54; 0x679D90
	Read_Art_INI();             // 0x679EE0
	ArtCRC = Art_INI_CRC();     // +0x58; 0x679EC0
	AICRC = AI_INI_CRC();       // +0x5C; 0x679ED0
	for (;;) {
		Result = -1;
		do {
			if (UI::Updated()) { // 0x623120
				break;
			}
			Process(false); // 0x5B9F30
			if (Handle_Message(false)) { // 0x5BA060
				break;
			}
			Refresh_Dialog_Frame(false); // 0x532100
		} while (Result < 0);
		if (Result != 1) {
			break;
		}
		Platform::Show_Window(Window, 0); // SW_HIDE; ShowWindow 0x7E1498
		if (Start_Game(false)) { // 0x5BAC60
			started = true;
			break;
		}
		Platform::Show_Window(Window, 5); // SW_SHOW
	}
	UI::EndDialog(Window); // 0x622720
	Active = nullptr;
	if (SettingsChanged) {
		SessionClass::Instance.Write_Settings(); // 0x6990A0
	}
	if (Result == 2) {
		Sign_Off(); // 0x5BAB00
	}
	return started;
}

// gamemd 0x5B5BC0 ModemGuest::Show_Options() (?)
void ModemGuest::Show_Options()
{
	// The trace text (0x82C5D8) goes to 0x4068E0, which prints nothing.
	GameOptionsType const & config = SessionClass::Instance.Config; // 0xA8B238
	struct Bar
	{
		int Id;
		int Position;
	};
	Bar const bars[] = {
		{0x669, config.UnitCount},       // 0xA8B270
		{0x550, Unsorted::TechLevel},    // 0x822CF4
		{0x402, config.Money},           // 0xA8B25C
		{0x552, config.AIPlayers},       // 0xA8B274
		{0x529, 6 - config.GameSpeed},   // 0xA8B268
		{0x553, config.AIDifficulty},    // 0xA8B278
	};
	for (Bar const & entry : bars) {
		if (void * const bar = Platform::Get_Dialog_Item(Window, entry.Id)) { // GetDlgItem 0x7E14A8
			Platform::Send_Message(bar, 0x405, 1, entry.Position); // TBM_SETPOS, redrawn; SendMessageA 0x7E14A4
		}
	}
	struct Box
	{
		int Id;
		bool GameOptionsType::* Option;
	};
	// In the executable's order (neither InitDialog's nor ReadDialog's).
	static Box const boxes[] = {
		{0x66B, &GameOptionsType::MCVRedeploy},       // 0xA8B320
		{0x66A, &GameOptionsType::Bases},             // 0xA8B258
		{0x551, &GameOptionsType::MultiEngineer},     // 0xA8B26C
		{0x54E, &GameOptionsType::ShortGame},         // 0xA8B262
		{0x69A, &GameOptionsType::SWAllowed},         // 0xA8B263
		{0x69D, &GameOptionsType::BuildOffAlly},      // 0xA8B264
		{0x54C, &GameOptionsType::Crates},            // 0xA8B261
		{0x54D, &GameOptionsType::FogOfWar},          // 0xA8B31F
		{0x624, &GameOptionsType::BridgeDestruction}, // 0xA8B260
		{0x596, &GameOptionsType::HarvesterTruce},    // 0xA8B31D
	};
	for (Box const & entry : boxes) {
		if (void * const box = Platform::Get_Dialog_Item(Window, entry.Id)) {
			Platform::Send_Message(box, 0xF1, config.*entry.Option ? 1 : 0, 0); // BM_SETCHECK: the byte is 1
		}
	}
	if (void * const line = Platform::Get_Dialog_Item(Window, 0x5A8)) {
		Platform::Send_Message(line, 0x4B2, 0, reinterpret_cast<std::intptr_t>(config.MapDescription)); // 0xA8B322
	}
	if (ModemLobby::Preview == nullptr || ModemLobby::Preview->ImageSurface == nullptr) { // 0xAC1154; +0x00
		NetShare::Fetch_Preview(Window); // 0x5E74E0
	}
	if (void * const ok = Platform::Get_Dialog_Item(Window, 1)) {
		Platform::Enable_Window(ok, 1); // EnableWindow 0x7E14A0
	}
	VocClass::PlayGlobal(RulesClass::Instance->OptionsChanged, 0x2000, 1.0f); // +0x6B4; 0x750920
}

// gamemd 0x5B6020 ModemGuest::Handle_Message() (?)
bool ModemGuest::Handle_Message()
{
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	SessionClass & session = SessionClass::Instance;   // 0xA8B238
	modem.Service(); // 0x5F1C60
	// The executable's buffer (0xFC bytes) is not cleared; here it is, and
	// the packet is read from it.
	alignas(4) unsigned char buffer[0xFC] = {};
	int length = 0;
	if (modem.Get_Message(buffer, &length) > 0) { // 0x5F1C30
		ModemPacketType packet;
		std::memcpy(&packet, buffer, sizeof packet);
		HeardAt = Now();  // +0x14
		Timeout = 0x4B0;  // +0x18
		int const command = packet.Command;
		// Our own packet come back: its stamp's low byte against the
		// session's whole word ("Received our own packet back", 0x82C770,
		// compiled out).
		if (command >= 100 && command < 0x6D && command != 0x68
			&& static_cast<int>(packet.Stamp) == session.unknown_28F8) { // 0xA8DB30
			Guest_Ok_Box("TXT_SYSTEM_NOT_RESPONDING", 0x499); // 0x82C754
			return true;
		}
		switch (command) {
		case 0x65: { // "Received game options" (0x82C714)
			unsigned const version = VersionClass::Instance.Clip_Version(packet.MinVersion, packet.MaxVersion); // 0xA8ECE0; 0x74FD60
			char const * failure = nullptr;
			int line = 0;
			if (version == 0) {
				failure = "TXT_DESTGAME_OUTDATED"; // 0x82C6FC
				line = 0x4B9;
			} else if (version == 0xFFFFFFFFu) {
				failure = "TXT_YOURGAME_OUTDATED"; // 0x82C6E4
				line = 0x4BF;
			} else if (packet.RulesCRC != RulesCRC || packet.AICRC != AICRC || packet.ArtCRC != ArtCRC) { // +0x50, +0x58, +0x54
				failure = "TXT_MISMATCH"; // 0x82C6D4
				line = 0x4EE;
			}
			if (failure != nullptr) {
				Guest_Ok_Box(failure, line);
				HeardAt = Now();
				return true;
			}
			session.CommProtocol = VersionClass::Version_Protocol(version); // 0xA8B24C; 0x74FD20
			char name[sizeof packet.Name + 1] = {};
			std::memcpy(name, packet.Name, sizeof packet.Name);
			// The colour as a signed byte (+0x1D), the side the int at +0x19.
			Set_Host(CharToWideRing(name), static_cast<signed char>(packet.Color), packet.Side); // 0x735120; 0x5B5AD0
			if (Read_Options(packet)) { // 0x5B67F0
				Show_Options();         // 0x5B5BC0
			}
			break;
		}
		case 0x66: { // "Received SignOff" (0x82C740)
			int const start = Now();
			// The elapsed ticks are compared unsigned.
			while (static_cast<unsigned>(Now() - start) < 0x3C) {
				Game::CallBack(); // 0x48D080
				modem.Service();
			}
			Guest_Ok_Box("TXT_USER_SIGNED_OFF", 0x4A9); // 0x82C72C
			HeardAt = Now();
			NullModemClass::Close_Modem(); // 0x5F0040
			return true;
		}
		case 0x67:   // the go
		case 0x6B: { // the go, cancelled ("Received GO", 0x82C6C4)
			// The map's size (+0x8CC), digest (+0x8AA) and tournament flag
			// (+0x8D0) as the options packet left them.
			if (Find_Scenario_File(session.ScenarioFilename, session.unknown_8CC, session.unknown_8AA,
					session.unknown_8D0, true)) { // 0xA8B8E0; 0x6951F0
				ModemPacketType ack; // zeroed (0x3E words and a short)
				ack.Command = 0x72;  // (?) the map is here
				modem.Send_Message(&ack, sizeof ack, 1); // 0x5F1BF0
			} else if (session.unknown_8D0 && Platform_Stricmp(session.ScenarioFilename, "RandMap.Sed") != 0) { // 0x7C8D20; 0x82BC30
				ModemPacketType refusal; // zeroed
				refusal.Command = 0x73;  // (?) a tournament map that is not here
				modem.Send_Message(&refusal, sizeof refusal, 1);
				Game::CallBack();
				modem.Service();
				Guest_Ok_Box("TXT_UNABLE_PLAY_WAAUGH", 0x51C); // 0x82C6AC
				HeardAt = Now();
				return true;
			} else {
				// The host's file name comes into ScenarioFilename.
				if (!Get_Scenario_From_Host(session.ScenarioFilename, 1, false)) { // 0x693B70
					return true;
				}
				HeardAt = Now();
			}
			// strcpy into the scenario's FileName (+0x125C) in the
			// executable; bounded here to the field.
			char (&file)[sizeof ScenarioClass::Instance->FileName] = ScenarioClass::Instance->FileName; // 0xA8B230
			std::strncpy(file, session.ScenarioFilename, sizeof file - 1);
			file[sizeof file - 1] = 0;
			Game::Network::FrameSendRate = 5;    // 0xA8B554
			Game::Network::LatencyFudge = 0;     // 0xA8DB9C
			session.PrecalcMaxAhead = 0;         // 0xA8B56C
			session.PrecalcDesiredFrameRate = 0; // 0xA8B570
			unsigned const response = packet.ResponseTime; // +0x9A
			if (session.CommProtocol == 2) { // 0xA8B24C
				unsigned const ahead = ((response >> 3) + 4) / 5 * 5; // compared unsigned
				Game::Network::MaxAhead = ahead > 10 ? static_cast<int>(ahead) : 10; // 0xA8B550
			} else {
				int const ahead = static_cast<int>(response >> 3); // compared signed
				Game::Network::MaxAhead = ahead > 5 ? ahead : 5;
			}
			Result = Start_Game(command == 0x6B) ? 1 : 2; // 0x5B7090
			break;
		}
		case 0x68: { // "Received serial message" (0x82C660)
			char name[sizeof packet.Name + 1] = {};
			std::memcpy(name, packet.Name, sizeof packet.Name);
			WideChar const * const sender = CharToWideRing(name); // 0x735120
			int const color = packet.Stamp; // the chat line's colour, +0x18
			// The text (wide, unaligned at +0x19): copied out, bounded by
			// the packet's end here (the executable's swprintf reads on).
			WideChar text[(sizeof(ModemPacketType) - 0x19) / 2 + 1] = {};
			std::memcpy(text, reinterpret_cast<unsigned char const *>(&packet) + 0x19, sizeof text - sizeof(WideChar));
			// The text's null test (its address, +0x19) always passes.
			if (void * const list = Platform::Get_Dialog_Item(Window, 0x53F)) { // GetDlgItem 0x7E14A8
				WideChar shown[0xF8]; // the executable's 0x1F0-byte buffer
				Format(shown, 0xF8, u"[%s] %s", sender, text); // 0x81B460; swprintf 0x7CA564
				NetShare::List_Add_Text(Color_Value(color), shown, list); // 0x5E2820
			}
			VocClass::PlayGlobal(RulesClass::Instance->IncomingMessage, 0x2000, 1.0f); // +0x6AC; 0x750920
			break;
		}
		case 0x6A: // "Received score screen packet" (0x82C628)
			OptionsChanged = true;  // +0x09
			OptionsSentAt = Now();  // +0x0C
			break;
		case 0x75: // the host offers the preview (0x82C600)
			Receive_Preview(); // 0x5B7360
			HeardAt = Now();
			break;
		default: // 0x69 "Received timing packet" (0x82C648), others "Received packet" (0x82C5EC)
			break;
		}
	}
	// The elapsed ticks are compared unsigned. "Timeout: %d ticks since
	// last incoming packet" (0x82C67C) is compiled out.
	if (static_cast<unsigned>(Now() - HeardAt) > static_cast<unsigned>(Timeout)) {
		Guest_Ok_Box("TXT_SYSTEM_NOT_RESPONDING", 0x56F);
		return true;
	}
	return false;
}

// gamemd 0x5B7360 ModemGuest::Receive_Preview() (?)
void ModemGuest::Receive_Preview()
{
	// The debug texts ("Received preview mode packet", ...) go to
	// 0x4068E0, which prints nothing. The executable also starts an
	// unused countdown on the system clock first.
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	ModemPacketType ack; // zeroed (0x3E words and a short)
	ack.Command = 0x76;  // (?) the preview offer taken
	modem.Send_Message(&ack, sizeof ack, 1); // 0x5F1BF0
	Countdown wait{SystemTimer::GetTime(), 600}; // 0x6C8C40
	while (modem.Num_Send() > 0) { // 0x5F1EA0
		if (wait.Left() == 0) {
			break;
		}
		Game::CallBack(); // 0x48D080
	}
	char name[256]; // filled by the fetch
	if constexpr (Fixes::Enabled) {
		// FIX ModemPreviewNameUnset: the executable leaves the name as the
		// stack had it until the fetch fills it; this starts it empty.
		name[0] = 0;
	}
	if (!Get_Scenario_From_Host(name, 1, false)) { // 0x693B70
		return;
	}
	RawFileClass file(name); // 0x65CA80
	int const size = file.GetFileSize(); // 0x65D0D0
	// operator new(size), left as the heap gave it: the straw below is
	// told the whole size from +4 (quirk kept, as in
	// NetShare::Download_Preview) and so may read 4 bytes past the block.
	// FIX ModemPreviewBlockBound: the executable's straw may read the 4
	// heap bytes past the file's block (garbage C++ cannot reproduce);
	// this allocates four zeroed bytes more.
	std::size_t const dataBytes = static_cast<std::size_t>(size > 0 ? size : 0);
	std::unique_ptr<unsigned char[]> const data(Fixes::Enabled ? new unsigned char[dataBytes + 4]() : new unsigned char[dataBytes]);
	file.ReadBytes(data.get(), size); // 0x65CCE0
	int count = 0;
	std::memcpy(&count, data.get(), sizeof(count)); // the first word: the bytes the picture unpacks to
	BufferStraw packed(data.get() + 4, size); // 0x43AD00, Index 0
	LZOStraw unpack(1, 0x2000);                // 0x55C720
	unpack.Get_From(&packed);                  // 0x6C9890
	// operator new(count * 2), of which `count` bytes are unpacked (quirk
	// kept); the rest is left as the heap gave it.
	// FIX ModemPreviewPictureBytes: the executable leaves the picture
	// block's bytes past the unpacked ones as the heap gave them (garbage
	// C++ cannot reproduce, read by a picture whose header asks for more);
	// this zeroes them.
	std::size_t const pictureBytes = static_cast<std::size_t>(count > 0 ? count : 0) * 2;
	std::unique_ptr<unsigned char[]> const picture(Fixes::Enabled ? new unsigned char[pictureBytes]() : new unsigned char[pictureBytes]);
	unpack.Get(picture.get(), count); // 0x55C7C0
	if (ModemLobby::Preview != nullptr) { // 0xAC1154 (tested twice in the executable)
		delete ModemLobby::Preview;       // 0x6406F0, 0x7C8B3D
	}
	// operator new(4) and PreviewClass() 0x6406E0 (null kept for a failed
	// new in the executable; new throws here).
	ModemLobby::Preview = new PreviewClass();
	ModemLobby::Preview->CreatePreviewSurface(picture.get()); // 0x6425F0
	Platform::Invalidate_Rect(Window, nullptr, 0); // InvalidateRect 0x7E149C
	// The executable frees the two blocks (0x7C8B3D) here; they go with
	// the straws and the file at the end of the scope.
}

// gamemd 0x5B82F0 ModemHost::InitDialog() (?)
void ModemHost::InitDialog()
{
	// The debug prints (0x4068E0) of each value are compiled out.
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	GameOptionsType & config = session.Config;
	if (FirstInit) { // 0x82C938
		FirstInit = false;
		// ScenarioFlags (0x6B8B20 on EventClass::SpecialFlags, 0xA8E960):
		// an empty function.
		RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
		config.Money = rules.Money;                        // 0xA8B25C from +0x1484
		config.Bases = rules.Bases;                        // 0xA8B258 from +0x14AF
		config.BridgeDestruction = rules.BridgeDestruction; // 0xA8B260 from +0x14AC
		config.Crates = rules.Crates;                      // 0xA8B261 from +0x14B1
		config.AIPlayers = 0;                              // 0xA8B274
		config.UnitCount = rules.UnitCount;                // 0xA8B270 from +0x1494
		config.ShortGame = false;                          // 0xA8B262
		config.SWAllowed = rules.SuperWeaponsAllowed;      // 0xA8B263 from +0x14B9
		config.BuildOffAlly = rules.BuildOffAlly;          // 0xA8B264 from +0x14BA
		config.GameSpeed = GameOptionsClass::Instance.GameSpeed; // 0xA8B268 from 0xA8EB60
		config.MultiEngineer = false;                      // 0xA8B26C
	}
	if (void * const box = Platform::Get_Dialog_Item(Window, 0x5C1)) { // GetDlgItem 0x7E14A8
		Platform::Send_Message(box, 0xC5, 0x13, 0); // EM_LIMITTEXT; SendMessageA 0x7E14A4
		Platform::Send_Message(box, 0x4B2, 0, reinterpret_cast<std::intptr_t>(CharToWideRing(session.Handle))); // 0xA8B380; 0x735120
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x405)) {
		Platform::Send_Message(combo, 0x14B, 0, 0); // CB_RESETCONTENT
		static char const * const names[8] = {"TXT_GOLD", "TXT_RED", "TXT_BLUE", "TXT_GREEN", "TXT_ORANGE",
			"TXT_SKY_BLUE", "TXT_PURPLE", "TXT_PINK"}; // 0x82C528 .. 0x82C4D4
		for (int i = 0; i < 8; ++i) {
			WideChar const * const name = StringTable::LoadString(names[i], nullptr, "D:\\ra2mdpost\\ModemHst.cpp",
				0x197 + i); // 0x82C9A4; 0x734E60
			Platform::Send_Message(combo, 0x4C1, static_cast<std::uintptr_t>(-1), reinterpret_cast<std::intptr_t>(name));
		}
		for (int i = 0; i < 8; ++i) {
			Platform::Send_Message(combo, 0x498, static_cast<std::uintptr_t>(i), GDlgSupp::ColorValues[i]); // the swatches, 0x8316A8
		}
		session.PlayerColor = session.Color; // 0xA8B394 = 0xA8B3B4
		Platform::Send_Message(combo, 0x14E, static_cast<std::uintptr_t>(session.PlayerColor), 0); // CB_SETCURSEL
	}
	if (void * const combo = Platform::Get_Dialog_Item(Window, 0x667)) {
		Platform::Send_Message(combo, 0x14B, 0, 0); // CB_RESETCONTENT
		for (int i = 0; i < HouseTypeClass::Array.Count; ++i) { // 0xA83C9C, the count read each turn
			int at = i;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 ListIndex (Ares 0.2): in ListIndex= order.
				at = Library::Gamma2::Listed_Country(i, HouseTypeClass::Array.Count);
				if (at < 0) {
					continue;
				}
			}
			HouseTypeClass const * const house = HouseTypeClass::Array.Items[at];
			if (house->Multiplay) { // +0x1A5
				std::intptr_t const index = Platform::Send_Message(combo, 0x4C2, 0,
					reinterpret_cast<std::intptr_t>(house->UIName)); // +0x60
				Platform::Send_Message(combo, 0x151, static_cast<std::uintptr_t>(index), at); // CB_SETITEMDATA
			}
		}
		int const selected = ComboData::Find(combo, -1, session.idxSide); // 0xA8B3AC; 0x776E10
		Platform::Send_Message(combo, 0x14E, static_cast<std::uintptr_t>(static_cast<unsigned>(selected)), 0);
	}
	RulesClass const & rules = *RulesClass::Instance;
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x669)) {
		Set_Bar(bar, Range(rules.MinUnitCount, rules.MaxUnitCount), config.UnitCount); // +0x1490, +0x1498; 0xA8B270
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x550)) {
		Set_Bar(bar, 0xA0001, Unsorted::TechLevel); // 1..10; 0x822CF4
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x402)) {
		Set_Bar(bar, Range(rules.MinMoney, rules.MaxMoney), config.Money); // +0x1480, +0x1488; 0xA8B25C
		Platform::Send_Message(bar, 0x4AB, 0, 0xFA); // (?) the bar's step
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x552)) {
		Set_Bar(bar, 0x60000, config.AIPlayers); // 0..6; 0xA8B274
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x529)) {
		// The game options' speed (0xA8EB60), not the setup's.
		Set_Bar(bar, 0x60000, 6 - GameOptionsClass::Instance.GameSpeed);
	}
	if (void * const bar = Platform::Get_Dialog_Item(Window, 0x553)) {
		Set_Bar(bar, 0x20000, config.AIDifficulty); // 0..2; 0xA8B278
	}
	struct Box
	{
		int Id;
		bool GameOptionsType::* Option;
	};
	// In the executable's order (the guest's InitDialog has another).
	static Box const boxes[] = {
		{0x66B, &GameOptionsType::MCVRedeploy},       // 0xA8B320
		{0x66A, &GameOptionsType::Bases},             // 0xA8B258
		{0x54C, &GameOptionsType::Crates},            // 0xA8B261
		{0x54D, &GameOptionsType::FogOfWar},          // 0xA8B31F
		{0x624, &GameOptionsType::BridgeDestruction}, // 0xA8B260
		{0x596, &GameOptionsType::HarvesterTruce},    // 0xA8B31D
		{0x54E, &GameOptionsType::ShortGame},         // 0xA8B262
		{0x69A, &GameOptionsType::SWAllowed},         // 0xA8B263
		{0x69D, &GameOptionsType::BuildOffAlly},      // 0xA8B264
		{0x551, &GameOptionsType::MultiEngineer},     // 0xA8B26C
	};
	for (Box const & entry : boxes) {
		if (void * const box = Platform::Get_Dialog_Item(Window, entry.Id)) {
			Platform::Send_Message(box, 0xF1, config.*entry.Option ? 1 : 0, 0); // BM_SETCHECK: the byte is 1
		}
	}
	VersionClass::Instance.Init_Clipping(); // 0xA8ECE0; 0x74FD50
	CRT_srand(static_cast<unsigned>(Randomizer::Global.RandomRanged(1, 0x7FFF))); // 0x886B88; 0x65C7E0; srand 0x7CB49D
	Unsorted::Seed = CRT_rand(); // 0xA8ED94; rand 0x7CB4AA
	// CaptureTheFlag (+0x14B2, its low bit) into the special flags' bit 4.
	EventClass::SpecialFlags = (EventClass::SpecialFlags & ~0x10u)
		| (static_cast<unsigned>(static_cast<unsigned char>(rules.CaptureTheFlag)) & 1u) << 4; // 0xA8E960
	if (ModemLobby::Preview != nullptr) { // 0xAC1154
		delete ModemLobby::Preview; // ~PreviewClass 0x6406F0, operator delete 0x7C8B3D
		ModemLobby::Preview = nullptr;
	}
	NetShare::DeleteNodes(NodeNameType::Array); // 0xA8DA74; 0x5C6120
	NetShare::Choose_Scenario(0);               // 0x5E7BF0
	config.ScenarioIndex = 0;                   // 0xA8B254
	// The description line is not checked for (SendMessageA takes a null
	// window).
	Platform::Send_Message(Platform::Get_Dialog_Item(Window, 0x5A8), 0x4B2, 0,
		reinterpret_cast<std::intptr_t>(config.MapDescription)); // 0xA8B322
	session.InLobby = true; // 0xA8D60E
	bool exists = false;
	{
		CCFileClass file(session.ScenarioFilename); // 0x4739F0 on 0xA8B8E0
		exists = file.Exists(false);                // slot +0x14
	}
	if (exists) {
		// operator new(4) and PreviewClass() 0x6406E0 (null kept for a
		// failed new in the executable; new throws here). The old one was
		// deleted above.
		ModemLobby::Preview = new PreviewClass();
		ModemLobby::Preview->ReadPreview(session.ScenarioFilename); // 0x641EE0, its answer dropped
		Platform::Post_Message(Window, 0xF, 0, 0); // WM_PAINT; PostMessageA 0x7E14AC
	}
	char * const connect = NullModemDialogs::ConnectText; // 0xAC1288
	// strlen in the executable; bounded here to the 80-byte array (the
	// same length for any text that ends inside it).
	if (strnlen(connect, sizeof NullModemDialogs::ConnectText) > 0x4E) {
		connect[0x4F] = 0; // 0xAC12D7
	}
	if (connect[0] != 0) {
		// Show_Chat inlined with the empty wide string (0x887734) as the
		// text, as the guest's InitDialog has it.
		WideChar wide[0x400]; // the executable's 2,048-byte buffer
		// CharToWideString (0x735060) with no limit (-1); bounded here to
		// the buffer (the text is at most 79 characters).
		CharToWideString(wide, connect, 0x3FF);
		if (void * const list = Platform::Get_Dialog_Item(Window, 0x53F)) {
			WideChar shown[0x100];
			Format(shown, 0x100, u"[%s] %s", wide, u""); // 0x81B460; swprintf 0x7CA564
			NetShare::List_Add_Text(NoColorValue, shown, list); // 0x7EEF44; 0x5E2820
		}
	}
	connect[0] = 0;
	if (void * const ok = Platform::Get_Dialog_Item(Window, 1)) {
		Platform::Enable_Window(ok, 0); // EnableWindow 0x7E14A0
	}
	NullModemClass::Instance.Reset_Response_Time(true); // 0xA8EA70; 0x5F1F00
}

// gamemd 0x5B9A60 ModemHost::Select_Map() (?)
void ModemHost::Select_Map()
{
	// The trace texts (0x82CA54, 0x82CA34) go to 0x4068E0, which prints
	// nothing. The executable also copies ScenarioFilename (strcpy) and
	// the map description (wcscpy) to its stack and never reads them.
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int const kept = session.Config.ScenarioIndex;   // 0xA8B254
	Platform::Show_Window(Window, 0); // SW_HIDE; ShowWindow 0x7E1498
	if (NetShare::Map_Dialog(Game::hWnd) == 2) { // 0xB73550; 0x5E68A0
		session.Config.ScenarioIndex = kept;
		NetShare::Choose_Scenario(kept); // 0x5E7BF0, its answer dropped
		NetShare::Fetch_Preview(Window); // 0x5E74E0
		Platform::Show_Window(Window, 5); // SW_SHOW
		if (Random_Map_Chosen()) {
			Random_Map_Preview(Window);
			Platform::Invalidate_Rect(Window, nullptr, 0); // InvalidateRect 0x7E149C
			Platform::Invalidate_Rect(Window, nullptr, 0);
		} else {
			NetShare::Fetch_Preview(Window);
			Platform::Invalidate_Rect(Window, nullptr, 0);
		}
	} else {
		Platform::Show_Window(Window, 5);
		if (NetShare::Choose_Scenario(session.Config.ScenarioIndex)) {
			// The description line is not checked for.
			Platform::Send_Message(Platform::Get_Dialog_Item(Window, 0x5A8), 0x4B2, 0,
				reinterpret_cast<std::intptr_t>(session.Config.MapDescription)); // 0xA8B322
			if (Random_Map_Chosen()) {
				// Only an old preview is replaced by the random map's here;
				// without one the executable tests the picture of none (a
				// read of address 0).
				if constexpr (Fixes::Enabled) {
					// FIX ModemSelectNoPreview: the executable makes the
					// random map's preview only in place of an old one and
					// then reads the picture through the preview, null when
					// there was none; this makes the new preview either way.
					Random_Map_Preview(Window);
				} else {
					if (ModemLobby::Preview != nullptr) { // 0xAC1154
						delete ModemLobby::Preview;   // 0x6406F0, 0x7C8B3D
						ModemLobby::Preview = new PreviewClass(); // operator new(4), 0x6406E0
						ModemLobby::Preview->ReadPCXPreview("RandMap.img"); // 0x641DB0
					}
					if (ModemLobby::Preview->ImageSurface == nullptr) { // +0x00, unchecked
						NetShare::Fetch_Preview(Window); // 0x5E74E0
					}
				}
				Platform::Invalidate_Rect(Window, nullptr, 0);
			} else {
				NetShare::Fetch_Preview(Window); // no repaint
			}
		} else {
			session.Config.ScenarioIndex = kept;
		}
	}
	OptionsChanged = true; // +0x09
}

// gamemd 0x5B9C90 ModemHost::Select_Random_Map() (?)
void ModemHost::Select_Random_Map()
{
	// The trace texts (0x82CA78, 0x82CA34) go to 0x4068E0, which prints
	// nothing.
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	WOL::PreviewReady = false; // 0x8316D4
	if (Random_Map_Dialog(&ModemHost::Lobby_Service) == 1) { // 0x595BC0, a __fastcall; 0x5BB260
		WOL::PreviewReady = true;
		MapSeedClass & seed = MapSeedClass::Instance; // 0xABDFD8
		seed.Save("RandMap.Sed"); // 0x597730; 0x82BC30
		if (ModemLobby::Preview != nullptr) { // 0xAC1154
			delete ModemLobby::Preview; // 0x6406F0, 0x7C8B3D
			ModemLobby::Preview = nullptr;
		}
		// The description line is not checked for.
		Platform::Send_Message(Platform::Get_Dialog_Item(Window, 0x5A8), 0x4B2, 0,
			reinterpret_cast<std::intptr_t>(seed.DescriptionBuffer)); // 0xABE050; 0x7E14A8, 0x7E14A4
		DynamicVectorClass< ::MultiMission *> & missions = session.MultiMission; // 0xA8B8C8
		bool found = false;
		int index = 0;
		for (; index < missions.Count; ++index) { // 0xA8B8D8, read each time
			// Is_Random_Map in line: _stricmp (0x7C8D20) of FileName (+0x58).
			if (Platform_Stricmp(missions.Items[index]->FileName, "RandMap.Sed") == 0) {
				found = true;
				break;
			}
		}
		char * const hash = NetShare::Settings_Hash_Text(); // 0x5E84D0
		if (found) {
			missions.Items[index]->Set_Digest(hash);                    // 0x69AD80
			missions.Items[index]->Set_Description(seed.DescriptionBuffer); // 0x69ACD0
		} else {
			::MultiMission * const mission = new (std::nothrow) ::MultiMission("RandMap.Sed",
				seed.DescriptionBuffer, hash, true, nullptr, 2, 4); // operator new(0x1BC), 0x69A980
			// AddItem in line (slot 2 SetCapacity when full); kept out (and
			// not freed: a leak kept) when the list may not grow. The index
			// stays the old count either way.
			missions.AddItem(mission);
		}
		::operator delete(hash); // 0x7C8B3D, in both cases (Set_Digest copies it)
		if (NetShare::Choose_Scenario(index)) { // 0x5E7BF0
			session.Config.ScenarioIndex = index; // 0xA8B254
			std::strcpy(session.ScenarioFilename, "RandMap.Sed"); // 0xA8B8E0, an inline strcpy
			bool haveScenario = true;
			if constexpr (Fixes::Enabled) {
				// FIX ModemRandomMapNoInstance: the executable copies the
				// file name into the scenario object unchecked (null before
				// one is made); this passes it over then.
				haveScenario = ScenarioClass::Instance != nullptr;
			}
			if (haveScenario) {
				std::strcpy(ScenarioClass::Instance->FileName, session.ScenarioFilename); // 0xA8B230 +0x125C, an inline strcpy
			}
			bool exists = false;
			{
				CCFileClass file(session.ScenarioFilename); // 0x4739F0
				exists = file.Exists(false);                // slot +0x14
			}
			if (exists) {
				// operator new(4) and PreviewClass() 0x6406E0 (null kept for a
				// failed new in the executable; new throws here).
				ModemLobby::Preview = new PreviewClass();
				ModemLobby::Preview->ReadPCXPreview("RandMap.img"); // 0x641DB0; 0x829ABC, its answer dropped
				Platform::Post_Message(Window, 0xF, 0, 0); // WM_PAINT; PostMessageA 0x7E14AC
			}
		}
		OptionsChanged = true; // +0x09
	}
	WOL::PreviewReady = true;
}


// ---- Wave 26 (w26a11): the dialog procedures' handlers out of line. No
// caller in the executable reaches them; each is converted from its own
// pseudocode and disassembly.

namespace {

// The chat box's line sent and shown (0x5B57D0 and 0x5B9250, the dialog
// procedures' 0x540 handlers out of line). The frame from the packet
// (0xFC bytes) to the line (0x100 characters), as on the executable's
// stack: the line copied into the packet at +0x19 runs on into the line
// itself when it is longer than the packet holds.
void Send_Entered_Line(void * window)
{
	SessionClass & session = SessionClass::Instance;
	alignas(4) unsigned char frame[0xFC + 0x200] = {};
	unsigned char * const packetBytes = frame;
	WideChar * const text = reinterpret_cast<WideChar *>(frame + 0xFC);
	void * const edit = Platform::Get_Dialog_Item(window, 0x540);
	if (edit == nullptr) {
		return;
	}
	Platform::Send_Message(edit, 0x4B3, 0x100, reinterpret_cast<std::intptr_t>(text));
	Platform::Send_Message(edit, 0x4B2, 0, reinterpret_cast<std::intptr_t>(u"")); // 0x887734, the empty text
	if (text[0] == 0 || text[0] == 0xD) { // wcslen 0x7CA405; a lone carriage return
		return;
	}
	wcstrim(text); // 0x727D60 (its answer, the text, is tested for null)
	ModemPacketType packet = ModemPacketType{}; // 0xFA bytes cleared (rep stos)
	packet.Command = 0x68;
	Put_Handle(packet.Name); // strcpy of the Handle (0xA8B380)
	packet.Stamp = static_cast<unsigned char>(session.PlayerColor); // +0x18; 0xA8B394
	std::memcpy(packetBytes, &packet, sizeof(packet));
	if constexpr (Fixes::Enabled) {
		// FIX ModemChatLineOverlap: the executable copies the whole line
		// (wcscpy 0x7CA489) into the 0xFA-byte packet at +0x19, a longer
		// line running on into the line's own buffer behind the packet;
		// this copies what the packet holds and leaves the line as typed.
		std::size_t const units = (0xFA - 0x19) / 2;
		std::size_t n = 0;
		for (; n + 1 < units && text[n] != 0; ++n) {
			std::memcpy(packetBytes + 0x19 + 2 * n, &text[n], 2);
		}
		WideChar const end = 0;
		std::memcpy(packetBytes + 0x19 + 2 * n, &end, 2);
	} else {
		// wcscpy forward, unit by unit, within the frame.
		unsigned char * to = packetBytes + 0x19;
		unsigned char const * from = frame + 0xFC;
		for (;;) {
			WideChar unit;
			std::memcpy(&unit, from, 2);
			std::memmove(to, &unit, 2);
			to += 2;
			from += 2;
			if (unit == 0) {
				break;
			}
		}
	}
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	modem.Send_Message(packetBytes, 0xFA, 1); // 0x5F1BF0
	modem.Service(); // 0x5F1C60
	WideChar const * const name = CharToWideRing(session.Handle); // 0x735120
	if (void * const list = Platform::Get_Dialog_Item(window, 0x53F)) {
		WideChar shown[0x100];
		Format(shown, 0x100, u"[%s] %s", name, text); // 0x81B460; swprintf 0x7CA564
		NetShare::List_Add_Text(Color_Value(session.PlayerColor), shown, list); // 0x8316A8, 0x7EEF44; 0x5E2820
	}
}

} // namespace

// gamemd 0x5B57D0 ModemGuest::Send_Line() (?)
void ModemGuest::Send_Line()
{
	Send_Entered_Line(Window); // +0x00; the line not cleared first (zero here)
}

// gamemd 0x5B5A50 ModemGuest::Read_Name(bool) (?)
void ModemGuest::Read_Name(bool changing)
{
	void * const box = Platform::Get_Dialog_Item(Window, 0x5C1);
	if (box == nullptr) {
		return;
	}
	WideChar name[0x16] = {}; // 44 bytes, not cleared in the executable
	Platform::Send_Message(box, 0x4B3, 0x15, reinterpret_cast<std::intptr_t>(name));
	wcstrim(name); // 0x727D60
	if (!changing) {
		Platform::Send_Message(box, 0x4B2, 0, reinterpret_cast<std::intptr_t>(name));
	}
	if constexpr (Fixes::Enabled) {
		// FIX ModemGuestHandleBound: the executable narrows the name with
		// no limit (-1) into the 20-byte Handle; this narrows at most 19.
		WideToCharString(SessionClass::Instance.Handle, name, 0x13); // 0xA8B380; 0x735090
	} else {
		WideToCharString(SessionClass::Instance.Handle, name, -1); // 0xA8B380; 0x735090
	}
	OptionsChanged = true;  // +0x09
	SettingsChanged = true; // +0x08
}

// gamemd 0x5B5E90 ModemGuest::Accept_Options() (?)
void ModemGuest::Accept_Options()
{
	if (void * const button = Platform::Get_Dialog_Item(Window, 1)) { // 0x7E14A8
		Platform::Enable_Window(button, 0); // 0x7E14A0
	}
	ModemPacketType packet = ModemPacketType{}; // 0xFA bytes cleared (rep stos)
	packet.Command = 0x74;
	NullModemClass::Instance.Send_Message(&packet, sizeof(packet), 1); // 0xA8EA70; 0x5F1BF0
}

// gamemd 0x5B6DA0 ModemGuest::Send_Chat(WideChar const *) (?)
void ModemGuest::Send_Chat(WideChar const * text)
{
	if (text == nullptr) {
		return;
	}
	SessionClass & session = SessionClass::Instance;
	ModemPacketType packet = ModemPacketType{}; // 0xFA bytes cleared (rep stos)
	packet.Command = 0x68;
	Put_Handle(packet.Name);
	packet.Stamp = static_cast<unsigned char>(session.PlayerColor); // 0xA8B394
	// The packet as it lies on the executable's stack (esp+0x14): its 0xFA
	// bytes, two of padding and the 0x200-byte shown line (esp+0x110), 0x2FC
	// bytes to the end of the locals.
	alignas(4) unsigned char frame[0x2FC] = {};
	std::memcpy(frame, &packet, sizeof(packet));
	// The line (wide, unaligned) at +0x19, after the colour at +0x18.
	if constexpr (Fixes::Enabled) {
		// FIX ModemGuestChatBound: the executable copies the whole text there
		// (wcscpy 0x7CA489), a text of 112 units or more running on past the
		// packet's end (no terminator in the packet, its last byte the low
		// byte of unit 112); this copies 111 units and the terminator, as
		// ModemHost::Send_Chat's conversion does.
		WideChar line[0x70] = {};
		Copy_Wide(line, 0x70, text);
		std::memcpy(frame + 0x19, line, sizeof(line));
	} else {
		// wcscpy forward, unit by unit, stopped here at the locals' end (a
		// longer text overwrites the executable's saved registers and
		// return address; the chat box gives at most 0xFF units).
		for (std::size_t i = 0, at = 0x19; at + 2 <= sizeof(frame); ++i, at += 2) {
			std::memcpy(frame + at, &text[i], 2);
			if (text[i] == 0) {
				break;
			}
		}
	}
	NullModemClass & modem = NullModemClass::Instance;
	modem.Send_Message(frame, sizeof(packet), 1); // 0x5F1BF0
	modem.Service(); // 0x5F1C60
	WideChar const * const name = CharToWideRing(session.Handle); // 0x735120
	if (void * const list = Platform::Get_Dialog_Item(Window, 0x53F)) {
		WideChar shown[0x100];
		Format(shown, 0x100, u"[%s] %s", name, text); // 0x81B460
		NetShare::List_Add_Text(Color_Value(session.PlayerColor), shown, list); // 0x5E2820
	}
}

// gamemd 0x5B9250 ModemHost::Send_Line() (?)
void ModemHost::Send_Line()
{
	Send_Entered_Line(Window); // +0x00; the line cleared first (rep stos 0x80 dwords)
}

// gamemd 0x5B93F0 ModemHost::Read_Side() (?)
void ModemHost::Read_Side()
{
	void * const combo = Platform::Get_Dialog_Item(Window, 0x667);
	if (combo == nullptr) {
		return;
	}
	std::intptr_t const selected = Platform::Send_Message(combo, 0x147, 0, 0); // CB_GETCURSEL
	if (selected == -1) {
		return;
	}
	std::intptr_t const side = Platform::Send_Message(combo, 0x150, static_cast<std::uintptr_t>(selected), 0); // CB_GETITEMDATA
	if (side == -1) {
		return;
	}
	SessionClass::Instance.idxSide = static_cast<int>(side); // 0xA8B3AC
	OptionsChanged = true;  // +0x09
	SettingsChanged = true; // +0x08
}

// gamemd 0x5B94C0 ModemHost::Read_Name(bool) (?)
void ModemHost::Read_Name(bool changing)
{
	void * const box = Platform::Get_Dialog_Item(Window, 0x5C1);
	if (box == nullptr) {
		return;
	}
	WideChar name[0x14] = {}; // 40 bytes, not cleared in the executable
	Platform::Send_Message(box, 0x4B3, 0x14, reinterpret_cast<std::intptr_t>(name));
	wcstrim(name); // 0x727D60
	if (!changing) {
		Platform::Send_Message(box, 0x4B2, 0, reinterpret_cast<std::intptr_t>(name));
	}
	// Narrowed through the ring (0x7350C0) and copied in line (strcpy) into
	// the 20-byte Handle: the box gives at most 19 characters.
	char const * const narrow = WideToCharRing(name);
	std::strcpy(SessionClass::Instance.Handle, narrow); // 0xA8B380
	OptionsChanged = true;
	SettingsChanged = true;
}

// gamemd 0x5BAA80 ModemHost::Show_Chat(WideChar const *, int, WideChar const *) (?)
void ModemHost::Show_Chat(WideChar const * name, int color, WideChar const * text)
{
	if (text == nullptr) {
		return;
	}
	if (void * const list = Platform::Get_Dialog_Item(Window, 0x53F)) {
		WideChar shown[0x100];
		Format(shown, 0x100, u"[%s] %s", name, text); // 0x81B460; swprintf 0x7CA564
		NetShare::List_Add_Text(Color_Value(color), shown, list); // 0x8316A8, 0x7EEF44; 0x5E2820
	}
}
