#include "ipx/modemlobby.h"

#include "audio/vocclass.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "game/buildinfo.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/nullmodemclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/wcsicmp.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "session/multimission.h"
#include "session/netsharechat.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "wol/options.h"

#include <cstdarg>
#include <cstdint>
#include <cstring>

namespace {

// The colours' COLORREFs (GDlgSupp's table at 0x8316A8; private to
// gdlgsupp.cpp, MERGE: read GDlgSupp's once it is exposed) and the one
// for a colour outside 0..7 (the constant at 0x7EEF44).
int const ColorValues[8] = {0x0DE2DD, 0x1919FF, 0xE2742A, 0x2ED13E, 0x19A0FF, 0xE6D732, 0xBD2895, 0xEB9AFF};
int const NoColorValue = 0x40FFFF;

int Color_Value(int color)
{
	return color >= 0 && color < 8 ? ColorValues[color] : NoColorValue;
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
	ModemPacketType packet;
	packet.Command = 0x68;
	Put_Handle(packet.Name);
	// The chat line's text (wide, unaligned) at +0x19, after the colour
	// at +0x18: wcscpy there, bounded here by the packet's end.
	WideChar line[0x70] = {};
	Copy_Wide(line, 0x70, text);
	std::memcpy(reinterpret_cast<unsigned char *>(&packet) + 0x19, line, sizeof(line));
	packet.Stamp = static_cast<unsigned char>(session.PlayerColor); // 0xA8B394
	NullModemClass & modem = NullModemClass::Instance;
	modem.Send_Message(&packet, sizeof(packet), 1); // 0x5F1BF0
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
