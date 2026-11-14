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
