#include "session/sessionclass.h"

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
