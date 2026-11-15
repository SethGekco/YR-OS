#include "session/sessionclass.h"

#include "platform/stricmp.h"

SessionClass SessionClass::Instance;

// gamemd 0x69BBE0 SessionClass::IsInGameFrameActive() const
bool SessionClass::IsInGameFrameActive() const
{
	return InGameFrameActive;
}

#include "house/houseclass.h"
#include "platform/wcsicmp.h"

// gamemd 0x697E70 SessionClass::Am_I_Master(HouseClass*)
bool SessionClass::Am_I_Master(HouseClass * who) const
{
	if (who == nullptr) {
		who = HouseClass::CurrentPlayer;
	}
	// On the internet the master is the house recorded by id, or by name
	// when no id is set.
	if (GameMode == static_cast<int>(::GameMode::Internet) && who != nullptr) {
		if (MasterPlayerID != -1) {
			return who->ArrayIndex == MasterPlayerID;
		}
		if (Platform_Wcsicmp(who->UIName, MasterPlayerName) == 0) {
			return true;
		}
	}
	// Otherwise the first human house still in the game is the master.
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass const * house = HouseClass::ArrayItems[i];
		if (house->IsHumanPlayer && !house->Defeated) {
			return who == house;
		}
	}
	return false;
}

#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"

// gamemd 0x69B700 SessionClass::GetChosenSide() const (?)
int SessionClass::GetChosenSide() const
{
	return idxSide2 != -2 ? idxSide : -2; // +0x178, +0x174
}

// gamemd 0x69B720 SessionClass::GetChosenColor() const (?)
int SessionClass::GetChosenColor() const
{
	return unknown_160 != -2 ? PlayerColor : -2; // +0x160, +0x15C
}

// gamemd 0x69AE70 SessionClass::IsRandomMap() const (?)
bool SessionClass::IsRandomMap() const
{
	return Platform_Stricmp(ScenarioFilename, "RandMap.Sed") == 0; // +0x6A8; the string at 0x82BC30
}

// gamemd 0x69B760 SessionClass::SetSide(int, bool) (?)
void SessionClass::SetSide(int side, bool random)
{
	if (side == -2) {
		Side = random ? ScenarioClass::Instance->Random.RandomRanged(0, 9) : 0; // 0xA8B230 +0x218; 0x65C7E0; +0x184
		Side2 = -2; // +0x188
	} else {
		Side = side;
		Side2 = -1;
	}
	idxSide = Side;   // +0x174
	idxSide2 = Side2; // +0x178
}

// gamemd 0x69B7E0 SessionClass::SetColor(int, bool) (?)
void SessionClass::SetColor(int color, bool random)
{
	if (color == -2) {
		if (!random) {
			Color = 0; // +0x17C
		} else {
			// The lobby's list is this session's member at +0x283C
			// (NodeNameType::Array, 0xA8DA74, of the one session).
			auto const taken = [](int candidate) {
				for (int i = 0; i < NodeNameType::Array.Count; ++i) { // +0x284C
					NodeNameType const * const node = NodeNameType::Array.Items[i]; // +0x2840
					int const used = node->InitialColor == -2 && node->Color == -1 ? -2 : node->Color; // +0x57, +0x53
					if (used == candidate) {
						return true;
					}
				}
				return false;
			};
			int candidate;
			for (;;) {
				candidate = ScenarioClass::Instance->Random.RandomRanged(0, 7); // 0x65C7E0
				if (candidate == -2) { // never: the range is 0 to 7
					break;
				}
				if (taken(candidate)) {
					continue;
				}
				bool aiHasIt = false;
				for (int slot = 0; slot < 8; ++slot) {
					if (Config.AISlots.Colors[slot] == candidate) { // +0x84
						aiHasIt = true;
						break;
					}
				}
				if (!aiHasIt) {
					break;
				}
			}
			Color = candidate;
		}
		Color2 = -2; // +0x180
	} else {
		Color = color;
		Color2 = -1;
	}
	PlayerColor = Color;  // +0x15C
	unknown_160 = Color2; // +0x160
}

#include "text/stringtable.h"

#include <cstdlib>

// gamemd 0x6977C0 SessionClass::LoadWaitTexts() (?)
void SessionClass::LoadWaitTexts()
{
	static char const * const labels[4] = {
		"TXT_CWAIT_STAR70", "TXT_CWAIT_70NUM", "TXT_CWAIT_1170", "TXT_CUSTOM", // 0x83ED04
	};
	for (char const * label : labels) {
		WideChar const * const text = StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\Session.CPP", 0x251); // 0x734E60
		// _wcsdup (0x7DDE13): wcslen, malloc, wcscpy; null when malloc fails.
		std::size_t length = 0;
		while (text[length] != 0) {
			++length;
		}
		WideChar * const copy = static_cast<WideChar *>(std::malloc((length + 1) * sizeof(WideChar)));
		if (copy != nullptr) {
			for (std::size_t i = 0; i <= length; ++i) {
				copy[i] = text[i];
			}
		}
		// DynamicVectorClass::AddItem inlined (+0x292C): grown by its
		// increment through the SetCapacity slot when full.
		WaitTexts.AddItem(copy);
	}
}

#include "audio/volumestruct.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ui/wwmouseclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/game.h"
#include "movie/movie.h"
#include "ui/tooltipmanager.h"

int SessionClass::SavedGameSpeed = -1;             // 0x83ED20
AudioLevelsTag * SessionClass::PausedLevels = nullptr; // 0x87E758

// gamemd 0x69BAB0 SessionClass::Resume()
void SessionClass::Resume()
{
	if (InGameFrameActive || !Game::IsActive) { // +0x30D8; 0xA8E9A0
		return;
	}
	InGameFrameActive = true;
	if (SavedGameSpeed == -1) {
		SavedGameSpeed = GameOptionsClass::Instance.GameSpeed; // 0xA8EB60
	}
	if (GameMode == static_cast<int>(::GameMode::Campaign)) { // +0x00
		GameOptionsClass::Instance.GameSpeed = 2;
	}
	if (!ScenarioClass::Instance->UserInputLocked) { // 0xA8B230; +0x35A2
		ScenarioClass::LockUserInput();                                   // 0x684240
		ScenarioClass::InputUnlockFrame = Unsorted::CurrentFrame + 3;    // 0xB07784; 0xA8ED84
	}
	if (!WWMouseClass::Instance->IsCaptured()) { // 0x887640; slot 7
		WWMouseClass::Instance->CaptureMouse();   // slot 6
	}
	// A tail jump; the pointer is not checked.
	PausedLevels->Volume.Set(0x4000); // 0x407150
}

// gamemd 0x69BB40 SessionClass::Pause() (?)
void SessionClass::Pause()
{
	if (!InGameFrameActive) { // +0x30D8
		return;
	}
	InGameFrameActive = false;
	if (SavedGameSpeed != -1) { // 0x83ED20
		GameOptionsClass::Instance.GameSpeed = SavedGameSpeed; // 0xA8EB60
		SavedGameSpeed = -1;
	}
	Game::PauseStub();           // 0x532130
	Game::StopInGameMovies();    // 0x5BF450
	Audio::StopEffects();        // 0x406E80
	VocClass::StopAllTracked();  // 0x750FA0
	VoxClass::Reset();           // 0x7535D0
	VoxClass::HaltSecondStream(); // 0x752CA0
	// The pointer is not checked, as in Resume.
	PausedLevels->Volume.Set(0x4000); // 0x407150
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTipManager::GameInstance->SetState(false); // 0x7241A0
	}
	if (WWMouseClass::Instance->IsCaptured()) { // 0x887640; slot 7
		WWMouseClass::Instance->ReleaseMouse();  // slot 5
	}
	WWMouseClass::Instance->HideCursor(); // slot 3
	ScenarioClass::InputUnlockFrame = 0;  // 0xB07784
}

#include "session/nodenametype.h"

// gamemd 0x69BC20 SessionClass::Port_Of_House(int) const (?)
unsigned short SessionClass::Port_Of_House(int house) const
{
	// The answer is a word; the executable leaves the loop counter's high
	// half above it.
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
		if (NodeNameType::Array.Items[i]->HouseIndex == house) { // +0x6F
			return i < 8 ? Ports[i] : 0; // +0x307A; past the eighth the executable reads on
		}
	}
	return 0;
}

// gamemd 0x69BBF0 SessionClass::Remove_Port(int) (?)
void SessionClass::Remove_Port(int index)
{
	// A negative index moves the words before Ports in the executable
	// (the loop starts there); from 0 here.
	for (int i = index < 0 ? 0 : index; i < 7; ++i) {
		Ports[i] = Ports[i + 1]; // +0x307A
	}
}

#include "text/convert.h"

// gamemd 0x69BC60 SessionClass::Row_Of_Node(int) (?)
int SessionClass::Row_Of_Node(int node) const
{
	for (int row = 0; row < 8; ++row) { // 0xA8DA90 .. 0xA8DAB0
		// Both names through the text ring, the node's first (read
		// unchecked, as the executable does).
		char const * const name = WideToCharRing(NodeNameType::Array.Items[node]->Name); // 0xA8DA78; 0x7350C0
		NodeNameType const * const entry = PlayerRowNodes[row];
		char const * const rowName = entry != nullptr ? WideToCharRing(entry->Name) : nullptr;
		// Deliberate: an empty row matches nothing (the executable hands
		// _stricmp the null text).
		if (rowName != nullptr && Platform_Stricmp(name, rowName) == 0) { // 0x7C8D20
			return row;
		}
	}
	return 0;
}

#include "platform/com.h"
#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x69B560 GameOptionsType::Save(IStream *) (?)
bool GameOptionsType::Save(IStream * stream) const
{
	if (stream == nullptr) {
		return false;
	}
	unsigned char size[4];
	TriggerImage::Put32(size, 0, ImageSize);
	if (static_cast<int>(stream->Write(size, 4, nullptr)) < 0) { // slot +0x10
		return false;
	}
	// The second write's length is the word just written (read back from
	// the local), 0x12C.
	unsigned char image[ImageSize];
	Pack_Image(image);
	return static_cast<int>(stream->Write(image, TriggerImage::Get32(size, 0), nullptr)) >= 0;
}

// gamemd 0x69B5B0 GameOptionsType::Load(IStream *) (?)
bool GameOptionsType::Load(IStream * stream)
{
	if (stream == nullptr) {
		return false;
	}
	// The size goes into the stack slot of the stream argument, so a short
	// read leaves the rest of that address there (here the slot starts as
	// the stream's low 32 bits; any such word but 0x12C fails below).
	unsigned char size[4];
	TriggerImage::Put32(size, 0, TriggerImage::IdOf(stream));
	if (static_cast<int>(stream->Read(size, 4, nullptr)) < 0) { // slot +0x0C
		return false;
	}
	if (TriggerImage::Get32(size, 0) != static_cast<unsigned>(ImageSize)) {
		return false;
	}
	// The bytes are read over the object itself: a short or failed read
	// leaves the rest as it was.
	unsigned char image[ImageSize];
	Pack_Image(image);
	long const result = stream->Read(image, ImageSize, nullptr);
	Unpack_Image(image);
	ScenarioIndex = -1; // +0x04, before the read's answer is looked at
	return static_cast<int>(result) >= 0;
}

void GameOptionsType::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	std::memset(image, 0, ImageSize);
	Put32(image, 0x00, static_cast<unsigned>(MPModeIndex));
	Put32(image, 0x04, static_cast<unsigned>(ScenarioIndex));
	image[0x08] = Bases ? 1 : 0;
	Put32(image, 0x0C, static_cast<unsigned>(Money));
	image[0x10] = BridgeDestruction ? 1 : 0;
	image[0x11] = Crates ? 1 : 0;
	image[0x12] = ShortGame ? 1 : 0;
	image[0x13] = SWAllowed ? 1 : 0;
	image[0x14] = BuildOffAlly ? 1 : 0;
	Put32(image, 0x18, static_cast<unsigned>(GameSpeed));
	image[0x1C] = MultiEngineer ? 1 : 0;
	Put32(image, 0x20, static_cast<unsigned>(UnitCount));
	Put32(image, 0x24, static_cast<unsigned>(AIPlayers));
	Put32(image, 0x28, static_cast<unsigned>(AIDifficulty));
	int const * const slots[5] = {AISlots.Difficulties, AISlots.Countries, AISlots.Colors, AISlots.Starts,
		AISlots.Allies};
	for (int list = 0; list < 5; ++list) {
		for (int i = 0; i < 8; ++i) {
			Put32(image, 0x2C + 0x20 * list + 4 * i, static_cast<unsigned>(slots[list][i]));
		}
	}
	image[0xCC] = AlliesAllowed ? 1 : 0;
	image[0xCD] = HarvesterTruce ? 1 : 0;
	image[0xCE] = CaptureTheFlag ? 1 : 0;
	image[0xCF] = FogOfWar ? 1 : 0;
	image[0xD0] = MCVRedeploy ? 1 : 0;
	for (int i = 0; i < 45; ++i) {
		Put16(image, 0xD2 + 2 * i, MapDescription[i]);
	}
}

void GameOptionsType::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	MPModeIndex = static_cast<int>(Get32(image, 0x00));
	ScenarioIndex = static_cast<int>(Get32(image, 0x04));
	Bases = image[0x08] != 0;
	Money = static_cast<int>(Get32(image, 0x0C));
	BridgeDestruction = image[0x10] != 0;
	Crates = image[0x11] != 0;
	ShortGame = image[0x12] != 0;
	SWAllowed = image[0x13] != 0;
	BuildOffAlly = image[0x14] != 0;
	GameSpeed = static_cast<int>(Get32(image, 0x18));
	MultiEngineer = image[0x1C] != 0;
	UnitCount = static_cast<int>(Get32(image, 0x20));
	AIPlayers = static_cast<int>(Get32(image, 0x24));
	AIDifficulty = static_cast<int>(Get32(image, 0x28));
	int * const slots[5] = {AISlots.Difficulties, AISlots.Countries, AISlots.Colors, AISlots.Starts, AISlots.Allies};
	for (int list = 0; list < 5; ++list) {
		for (int i = 0; i < 8; ++i) {
			slots[list][i] = static_cast<int>(Get32(image, 0x2C + 0x20 * list + 4 * i));
		}
	}
	AlliesAllowed = image[0xCC] != 0;
	HarvesterTruce = image[0xCD] != 0;
	CaptureTheFlag = image[0xCE] != 0;
	FogOfWar = image[0xCF] != 0;
	MCVRedeploy = image[0xD0] != 0;
	for (int i = 0; i < 45; ++i) {
		MapDescription[i] = static_cast<unsigned short>(Get16(image, 0xD2 + 2 * i));
	}
}

#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "pending/seams_net.h"
#include "platform/sleep.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "ui/inputmanagerclass.h"
#include "ui/progressscreenclass.h"

namespace {

// ScenarioClass::IsRandom (+0x34BD, YRpp's name): not declared by
// scenario/scenarioclass.h yet (MERGE: the read becomes direct once it
// is); false meanwhile.
template<class Scenario>
bool Is_Random_Of(Scenario const * scenario)
{
	if constexpr (requires { scenario->IsRandom; }) {
		return scenario->IsRandom;
	} else {
		(void)scenario;
		return false;
	}
}

// The loading screen's own share in percent, truncated (fmul 100.0,
// _ftol 0x7C5F00).
int Own_Percent()
{
	return FPU::Ftol(FPU::Chop_Multiply(ProgressScreenClass::Instance.GetPlayerShare(0), 100.0)); // 0x643E90
}

// SetProgress's wait: a countdown of 240 ticks (inline, its StartTime from
// SystemTimer::GetTime as the wait began): true while time is left.
bool Wait_Left(unsigned start)
{
	int left = 0xF0;
	if (start != 0xFFFFFFFFu) {
		int const elapsed = static_cast<int>(SystemTimer::GetTime() - start); // 0x6C8C40
		if (elapsed >= left) {
			return false;
		}
		left -= elapsed;
	}
	return left > 0;
}

} // namespace

// gamemd 0x69AE90 SessionClass::SetProgress(int)
void SessionClass::SetProgress(int percent)
{
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	int value = percent;
	if (Is_Random_Of(ScenarioClass::Instance)) { // 0xA8B230; +0x34BD
		value /= 2;
	}
	double const share = FPU::Chop_Multiply(ProgressScreenClass::Instance.GetPlayerShare(0), 100.0); // 0x643E90; 0x7E2AC0
	if (share < static_cast<double>(value)) {
		Seam::ProgressScreenClass_SetPlayerProgress(&ProgressScreenClass::Instance, 0, static_cast<double>(value), -1, -1); // 0x643C50
	}
	if (NodeNameType::Array.Count == 1) { // +0x284C: 0xA8DA84
		return;
	}
	unsigned const start = SystemTimer::GetTime(); // 0x6C8C40
	switch (GameMode) { // +0x00
	case 1:
	case 2: {
		unsigned char packet[0xFA] = {};
		int const kind = 0x6C;
		std::memcpy(packet, &kind, 4);
		int const own = Own_Percent();
		std::memcpy(packet + 0x19, &own, 4);
		packet[0x18] = static_cast<unsigned char>(unknown_28F8); // 0xA8DB30
		NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
		modem.Send_Message(packet, 0xFA, 0); // 0x5F1BF0
		modem.Service();                     // 0x5F1C60
		while (modem.Num_Send() > 5) {       // 0x5F1EA0
			if (!Wait_Left(start)) {
				break;
			}
			Platform::Sleep_For(20); // Sleep, 0x7E11F0
			// Deliberate: no input manager, no check (read unchecked).
			if (InputManagerClass::Instance != nullptr) { // 0x87F770
				InputManagerClass::Instance->Check(); // 0x54F000
			}
			modem.Service();
		}
		break;
	}
	case 3:
	case 4: {
		unsigned char packet[0x1C7] = {};
		int const kind = 0x0F;
		std::memcpy(packet, &kind, 4);
		int const own = Own_Percent();
		std::memcpy(packet + 0x2F, &own, 4);
		// strcpy of the first node's name (narrowed through the text ring,
		// 0x7350C0) to +4. Deliberate: bounded by the packet (a node name
		// is 20 characters at most).
		char const * const name = NodeNameType::Array.Count > 0 // Deliberate: the first node read unchecked
			? WideToCharRing(NodeNameType::Array.Items[0]->Name) // 0xA8DA78
			: nullptr;
		if (name != nullptr) {
			std::size_t const length = std::strlen(name);
			std::memcpy(packet + 4, name, length + 1 < sizeof(packet) - 4 ? length + 1 : sizeof(packet) - 5);
		}
		// The share as the packet holds it (fild of +0x2F) against 99.95
		// (0x7F12F0).
		if (static_cast<double>(own) < 99.95) {
			IPXManagerClass::Instance.Send_Global_Message(packet, 0x33, 0, nullptr, 0, 0); // 0x5410F0
		} else {
			for (int node = 1; node < NodeNameType::Array.Count; ++node) {
				// "Sending guarenteed progress message" (0x83F674; the print
				// 0x4068E0 is compiled out).
				IPXManagerClass::Instance.Send_Named_Message(packet, 0x33, 1,
					NodeNameType::Array.Items[node]->Name); // 0x541260
			}
		}
		Game::CallBack(); // 0x48D080
		while (IPXManagerClass::Instance.Global_Num_Send() > 5) { // 0x5422D0
			if (!Wait_Left(start)) {
				break;
			}
			Platform::Sleep_For(20);
			Message_Pump();   // 0x5D4D50
			Game::CallBack();
		}
		break;
	}
	default:
		break;
	}
	Game::CallBack();
}

#include "file/rawfileclass.h"
#include "ini/cciniclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

// gamemd 0x698F90 SessionOptionsClass::Write(INIClass *, char const *) const (?)
void SessionOptionsClass::Write(INIClass * ini, char const * section) const
{
	ini->WriteInteger(section, "GameMode", MPGameMode, 0); // 0x5275C0
	ini->WriteInteger(section, "ScenIndex", ScenIndex, 0);
	ini->WriteInteger(section, "GameSpeed", GameSpeed, 0);
	ini->WriteInteger(section, "Credits", Credits, 0);
	ini->WriteInteger(section, "UnitCount", UnitCount, 0);
	ini->WriteBool(section, "ShortGame", ShortGame); // 0x529560
	ini->WriteBool(section, "SuperWeaponsAllowed", SuperWeaponsAllowed);
	ini->WriteBool(section, "BuildOffAlly", BuildOffAlly);
	ini->WriteBool(section, "MCVRepacks", MCVRepacks);
	ini->WriteBool(section, "CratesAppear", CratesAppear);
	for (int slot = 1; slot < 8; ++slot) {
		char key[16];
		std::snprintf(key, sizeof(key), "Slot%02d", slot); // sprintf 0x7C8EF4
		ini->Write3Integers(section, key, SlotData[slot][0], SlotData[slot][1], SlotData[slot][2]); // 0x477510
	}
}

// gamemd 0x697F10 SessionOptionsClass::Read(INIClass *, char const *, int, int) (?)
void SessionOptionsClass::Read(INIClass * ini, char const * section, int slotDefault, int firstSlotDefault)
{
	ini->Reset(); // 0x526B00
	// Deliberate guard: without any game mode the default is 0 (the
	// original reads the first mode's index unchecked).
	MPGameModeClass const * const first = MPGameModeClass::FirstMode(); // 0x5D5E10
	MPGameMode = ini->ReadInteger(section, "GameMode", first != nullptr ? first->MPModeIndex : 0); // +0x28; 0x5276D0
	ScenIndex = ini->ReadInteger(section, "ScenIndex", 0);
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	GameSpeed = ini->ReadInteger(section, "GameSpeed", rules->GameSpeed);  // +0x14A0
	Credits = ini->ReadInteger(section, "Credits", rules->Money);          // +0x1484
	UnitCount = ini->ReadInteger(section, "UnitCount", rules->UnitCount);  // +0x1494
	ShortGame = ini->ReadBool(section, "ShortGame", rules->ShortGame);     // +0x14B6; 0x5295F0
	SuperWeaponsAllowed = ini->ReadBool(section, "SuperWeaponsAllowed", rules->SuperWeaponsAllowed); // +0x14B9
	BuildOffAlly = ini->ReadBool(section, "BuildOffAlly", rules->BuildOffAlly); // +0x14BA
	MCVRepacks = ini->ReadBool(section, "MCVRepacks", rules->MCVRedeploys);     // +0x14B8
	CratesAppear = ini->ReadBool(section, "CratesAppear", rules->Crates);       // +0x14B1
	for (int slot = 1; slot < 8; ++slot) {
		char key[16];
		std::snprintf(key, sizeof(key), "Slot%02d", slot); // sprintf 0x7C8EF4; 0x83EF9C
		int first3 = slot == 1 ? firstSlotDefault : slotDefault;
		int second = -2;
		int third = -2;
		ini->Read3Integers(section, key, &first3, &second, &third); // 0x477440
		SlotData[slot][0] = first3; // +0x1C + slot * 12
		SlotData[slot][1] = second;
		SlotData[slot][2] = third;
	}
}

namespace {

// CCINIClass::INI_RA2MD (0x8870C0, YRpp's name): not declared by
// ini/cciniclass.h yet (MERGE: the object becomes direct once it is); none
// meanwhile.
template<class INI = CCINIClass>
INI * RA2MD_INI()
{
	if constexpr (requires { INI::INI_RA2MD; }) {
		return &INI::INI_RA2MD;
	} else {
		return nullptr;
	}
}

// The dial methods' letters (the pointers at 0x83ECFC). Deliberate: any
// other index writes "" (the executable reads on into the next table).
char const * Dial_Method_Name(int method)
{
	static char const * const names[2] = {"T", "P"};
	return method >= 0 && method < 2 ? names[method] : "";
}

} // namespace

// gamemd 0x6990A0 SessionClass::Write_Settings() (?)
void SessionClass::Write_Settings()
{
	RawFileClass file("RA2MD.INI"); // 0x65CA80; 0x826444
	CCINIClass * const ini = RA2MD_INI();
	if (ini == nullptr) {
		return;
	}
	Write_Settings_To(*ini);
	Seam::CCINIClass_WriteCCFile(ini, &file, false); // 0x474430
	// The file's destructor 0x65CA00.
}

// gamemd 0x699450 SessionClass::Write_Chat_Settings() (?)
void SessionClass::Write_Chat_Settings()
{
	RawFileClass file("RA2MD.INI"); // 0x65CA80; 0x826444
	CCINIClass * const ini = RA2MD_INI();
	if (ini == nullptr) {
		return;
	}
	Write_Chat_Settings_To(*ini);
	Seam::CCINIClass_WriteCCFile(ini, &file, false); // 0x474430
	// The file's destructor 0x65CA00.
}

void SessionClass::Write_Chat_Settings_To(CCINIClass & ini) const
{
	char const * const multi = "MultiPlayer"; // 0x82642C
	ini.WriteBool(multi, "WOLTaunts", WOLTaunts); // +0x1ED9; 0x529560
	ini.WriteBool(multi, "LANTaunts", LANTaunts); // +0x1ED8
	ini.WriteBool(multi, "WOLScrollText", AnimateInternetMessages); // +0x1FC1
	ini.WriteBool(multi, "LANScrollText", AnimateLanMessages);      // +0x1FC0
}

void SessionClass::Write_Settings_To(CCINIClass & ini) const
{
	char const * const multi = "MultiPlayer"; // 0x82642C
	ini.WriteInteger(multi, "PhoneIndex", PhoneIndex, 0); // +0x2884; 0x5275C0
	ini.WriteBool(multi, "WOLLimitResolution", WOLLimitResolution); // +0x308; 0x529560
	ini.WriteInteger(multi, "LastNickSlot", LastNickSlot, 0); // +0x30C
	ini.WriteUnicodeString(multi, "Handle", CharToWideRing(Handle)); // +0x148; 0x735120, 0x528E00
	ini.WriteInteger(multi, "Color", Color, 0);    // +0x17C
	ini.WriteInteger(multi, "ColorEx", Color2, 0); // +0x180
	ini.WriteHouseType(multi, "Side", Side);       // +0x184; 0x475610
	ini.WriteInteger(multi, "SideEx", Side2, 0);   // +0x188
	ini.WriteInteger(multi, "GameMode", MPGameMode != nullptr ? MPGameMode->MPModeIndex : 0, 0); // +0x04; +0x28
	Skirmish.Write(&ini, "Skirmish"); // +0x18C; 0x698F90
	LAN.Write(&ini, "LAN");           // +0x208
	WOL.Write(&ini, "WonlinePref");   // +0x284

	char const * const serial = "SerialDefaults"; // 0x83F0D8
	ini.Clear(serial, nullptr); // 0x5257C0
	SerialSettingsType const & settings = SerialDefaults; // +0x2888
	ini.WriteString(serial, "CallWaitString", settings.CallWaitString); // +0x28A8; 0x528660
	ini.WriteInteger(serial, "CallWaitStringIndex", settings.CallWaitStringIndex, 0); // +0x289C
	ini.WriteInteger(serial, "InitStringIndex", settings.InitStringIndex, 0); // +0x2898
	ini.WriteString(serial, "DialMethod", Dial_Method_Name(settings.DialMethod)); // +0x2894
	ini.WriteInteger(serial, "Baud", settings.Baud, 0); // +0x2890
	ini.WriteInteger(serial, "IRQ", settings.IRQ, 0);   // +0x288C
	ini.WriteInteger(serial, "Port", settings.Port, 1); // +0x2888, in hexadecimal
	ini.WriteInteger(serial, "Compression", settings.Compression, 0); // +0x28A0
	ini.WriteInteger(serial, "ErrorCorrection", settings.ErrorCorrection, 0); // +0x28A4
	ini.WriteString(serial, "ModemName", settings.ModemName); // +0x28B8

	char key[12];
	ini.Clear("InitStrings", nullptr); // 0x83F05C
	for (int i = 0; i < InitStrings.Count; ++i) { // +0x2924
		std::snprintf(key, sizeof(key), "%03d", i); // wsprintfA 0x7E14B0; 0x81898C
		ini.WriteString("InitStrings", key, InitStrings.Items[i]); // +0x2918
	}
	ini.Clear("PhoneBook", nullptr); // 0x83F050
	for (int i = PhoneBook.Count - 1; i >= 0; --i) { // +0x290C
		PhoneEntryType const * const entry = PhoneBook.Items[i]; // +0x2900
		SerialSettingsType const & phone = entry->Settings;
		// wsprintfA into 128 bytes (0x83F384). Deliberate: cut at the
		// buffer's end (wsprintfA writes up to 1,024).
		char value[0x80];
		std::snprintf(value, sizeof(value), "%s|%s|%x|%d|%d|%d|%d|%s|%d|%d|%s", entry->Name, entry->Number,
			static_cast<unsigned>(phone.Port), phone.IRQ, phone.Baud, phone.Compression, phone.ErrorCorrection,
			Dial_Method_Name(phone.DialMethod), phone.InitStringIndex, phone.CallWaitStringIndex,
			phone.CallWaitString);
		std::snprintf(key, sizeof(key), "%03d", i);
		ini.WriteString("PhoneBook", key, value);
	}
}

// gamemd 0x69B540 GameOptionsType::Clear_AI_Players() (?)
void GameOptionsType::Clear_AI_Players()
{
	AIPlayers = 0; // +0x24
	for (int slot = 0; slot < 8; ++slot) {
		AISlots.Countries[slot] = -1; // +0x4C
		AISlots.Colors[slot] = -1;    // +0x6C
	}
}

// gamemd 0x69B600 SessionClass::Is_Color_Taken(int) const (?)
bool SessionClass::Is_Color_Taken(int color) const
{
	if (color == -2) {
		return false;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) { // +0x284C
		if (NodeNameType::Array.Items[i]->GetPickedColor() == color) { // +0x2840; inline 0x696F30
			return true;
		}
	}
	for (int slot = 0; slot < 8; ++slot) {
		if (Config.AISlots.Colors[slot] == color) { // +0x84
			return true;
		}
	}
	return false;
}

// gamemd 0x69B670 SessionClass::Random_Side() (?)
int SessionClass::Random_Side()
{
	return ScenarioClass::Instance->Random.RandomRanged(0, 9); // 0xA8B230 +0x218; 0x65C7E0
}

// gamemd 0x69B690 SessionClass::Random_Color() const (?)
int SessionClass::Random_Color() const
{
	for (;;) {
		int const candidate = ScenarioClass::Instance->Random.RandomRanged(0, 7); // 0x65C7E0
		if (candidate == -2) { // never: the range is 0 to 7
			return candidate;
		}
		bool taken = false;
		for (int i = 0; i < NodeNameType::Array.Count && !taken; ++i) { // +0x284C
			taken = NodeNameType::Array.Items[i]->GetPickedColor() == candidate; // +0x2840; inline 0x696F30
		}
		if (taken) {
			continue;
		}
		for (int slot = 0; slot < 8 && !taken; ++slot) {
			taken = Config.AISlots.Colors[slot] == candidate; // +0x84
		}
		if (!taken) {
			return candidate;
		}
	}
}

// gamemd 0x69B8C0 SessionClass::Process_Random_Assignments() (?)
void SessionClass::Process_Random_Assignments()
{
	// "Processing Random Assignments..." (0x4068E0, compiled out).
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	int const count = NodeNameType::Array.Count; // +0x284C, read once
	for (int i = 0; i < count; ++i) {
		NodeNameType * const node = NodeNameType::Array.Items[i]; // +0x2840
		if (node->InitialCountry == -3 || node->Country == -3) { // +0x4F, +0x4B: an observer
			node->Country = -3;
			node->InitialCountry = -1;
			node->Color = 8;          // +0x53
			node->InitialColor = -1;  // +0x57
		} else {
			if (node->InitialCountry == -2) {
				node->InitialCountry = -1;
				node->Country = MPGameMode != nullptr ? MPGameMode->RandomHumanCountryIndex() // +0x04; slot 27
					: random.RandomRanged(0, 9); // 0x65C7E0
			}
			if (node->InitialColor == -2) {
				node->InitialColor = -1;
				node->Color = -1;
				int color = 0;
				do {
					color = random.RandomRanged(0, 7);
				} while (Is_Color_Taken(color)); // 0x69B600
				node->Color = color;
			}
		}
		if (i == 0) {
			PlayerColor = node->Color; // +0x15C
		}
		// A print of the player's name (narrowed through the text ring,
		// 0x7350C0), side and colour (0x4068E0) is compiled out.
	}
	for (int slot = 0; slot < 8; ++slot) {
		int & country = Config.AISlots.Countries[slot]; // +0x64
		if (country == -2) {
			country = MPGameMode != nullptr ? MPGameMode->RandomAICountryIndex() // slot 28
				: random.RandomRanged(0, 9);
		}
		int & color = Config.AISlots.Colors[slot]; // +0x84
		if (color == -2) {
			color = Random_Color(); // inline: drawn again while taken
		}
		// A print of the slot, its side and colour is compiled out.
	}
}
