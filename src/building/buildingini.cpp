// BuildingClass's scenario reader (wave 19a) and writer (wave 18b): the
// [Structures] section.
#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

char const Section[] = "Structures"; // 0x7E3E88 -> 0x818CE8

// The next comma-separated token of the line strtok holds (0x7C9CC2,
// delimiters at 0x817F70).
char * Next_Token()
{
	return std::strtok(nullptr, ",");
}

// atoi (0x7C9BFD) of a token the executable passes unchecked: a line too
// short for it hands atoi a null and faults.
int Number(char const * token)
{
	if constexpr (Fixes::Enabled) {
		// FIX BuildingINIMissingToken: the executable hands atoi the null of a
		// missing token (a fault); this reads it as 0.
		if (token == nullptr) {
			return 0;
		}
	}
	return std::atoi(token);
}

// The turret picture's frame for each of the 32 facings: the table at
// 0x7F4890 (BuildingClass::Place and UpdateAnimations read it too).
int const TurretFrames[32] = {
	28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13,
	12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 31, 30, 29,
};

} // namespace

// gamemd 0x44F820 BuildingClass::ReadINI(CCINIClass*)
void BuildingClass::ReadINI(CCINIClass * ini)
{
	ini->Reset(); // 0x526B00
	// The frame as the executable lays it out in the loop (from ESP +
	// 0x44): the three upgrade indices, the building's coordinates, the
	// coordinates the last upgrade was put down at, then the line's text.
	// An upgrade count above 3 reads the words after the indices as more
	// indices. Modelling: the two coordinates start at zero (stack words
	// the executable never set before the first line that reaches them).
	struct Frame {
		int Upgrades[3];           // +0x44
		CoordStruct Coords;        // +0x50
		CoordStruct UpgradeCoords; // +0x5C
		char Line[0x80];           // +0x68
	} frame{};
	static_assert(offsetof(Frame, Coords) == 0x0C && offsetof(Frame, UpgradeCoords) == 0x18
		&& offsetof(Frame, Line) == 0x24);
	// Quirk kept: the three upgrade indices start at -1 once, before the
	// first line; a line without an upgrade name keeps the index the
	// line before left there.
	int * const upgrades = frame.Upgrades;
	upgrades[0] = upgrades[1] = upgrades[2] = -1;
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int line = 0; line < count; ++line) {
		char * const buffer = frame.Line;
		ini->ReadString(Section, ini->GetKeyName(Section, line), nullptr, buffer, sizeof(frame.Line)); // 0x526CC0; 0x528A10
		char const * const houseName = std::strtok(buffer, ",");
		// The executable looks a null name (an empty line) up and faults.
		if constexpr (Fixes::Enabled) {
			// FIX BuildingINIEmptyLine: the executable compares a null house
			// name (a line with no token) and faults; this skips the line.
			if (houseName == nullptr) {
				continue;
			}
		}
		// LIBRARY Delta4 (Phobos 0.4): <Player @ X> as the owner on a
		// skirmish or multiplayer map.
		int const houseIndex = Library::Points ? Library::Delta4::Placed_Owner(houseName)
			: HouseClass::FindIndexByName(houseName); // 0x50C170
		if (houseIndex == -1) {
			continue;
		}
		HouseClass * const house = HouseClass::ArrayItems[houseIndex]; // 0xA8022C
		if (house == nullptr) {
			continue;
		}
		// A multiplayer game leaves out the player's own buildings.
		if (SessionClass::Instance.GameMode != 0 && house == HouseClass::CurrentPlayer) { // 0xA8B238; 0xA83D4C
			continue;
		}
		int const typeIndex = BuildingTypeClass::FindIndex(Next_Token()); // 0x45E7B0
		if (typeIndex == -1) {
			continue;
		}
		int health = Number(Next_Token());
		CellStruct cell;
		if (ScenarioClass::NewINIFormat < 4) { // 0xA8ED7C
			// One number: x in its low seven bits (the remainder keeps the
			// sign), y the quotient by 128 toward zero.
			int const packed = Number(Next_Token());
			cell.X = static_cast<short>(packed % 128);
			cell.Y = static_cast<short>(packed / 128);
		} else {
			cell.X = static_cast<short>(Number(Next_Token()));
			cell.Y = static_cast<short>(Number(Next_Token()));
		}
		int const facing = Number(Next_Token());
		char const * const tagName = Next_Token();
		bool sellable = false; // AI_SELLABLE
		if (char const * const token = Next_Token(); token != nullptr) {
			sellable = std::atoi(token) != 0;
		}
		bool rebuildable = false; // AI_REBUILDABLE
		if (char const * const token = Next_Token(); token != nullptr) {
			rebuildable = std::atoi(token) != 0;
		}
		bool powered = true;
		if (char const * const token = Next_Token(); token != nullptr) {
			powered = std::atoi(token) != 0;
		}
		int upgradeCount = 0;
		if (char const * const token = Next_Token(); token != nullptr) {
			upgradeCount = std::atoi(token);
		}
		int spotlight = 1; // Sweep
		if (char const * const token = Next_Token(); token != nullptr) {
			spotlight = std::atoi(token);
		}
		for (int i = 0; i < 3; ++i) {
			if (char const * const token = Next_Token(); token != nullptr) {
				upgrades[i] = BuildingTypeClass::FindIndex(token);
			}
		}
		bool repairable = false; // AI_REPAIRABLE
		if (char const * const token = Next_Token(); token != nullptr) {
			repairable = std::atoi(token) != 0;
		}
		bool nominal = false; // ShowRealName
		if (char const * const token = Next_Token(); token != nullptr) {
			nominal = std::atoi(token) != 0;
		}

		// operator new(0x720) (0x7C8E17), then the constructor (0x43B740).
		BuildingClass * const building = GameNew<BuildingClass>(BuildingTypeClass::ArrayItems[typeIndex], house); // 0xA83C6C
		if (building == nullptr) {
			continue;
		}
		TagTypeClass * const tagType = TagTypeClass::FindByNameOrID(tagName); // 0x6E5E70
		if (tagType != nullptr) {
			TagClass * const tag = TagClass::GetInstance(tagType); // 0x6E52A0
			if (tag != nullptr) {
				building->AttachTrigger(tag); // 0x5F5B50
			}
		}
		building->AI_Sellable = sellable;      // +0x6DC
		building->BeingProduced = rebuildable; // +0x6CA
		building->ShouldRebuild = repairable;  // +0x6CB
		building->ShowRealName = nominal;      // +0x6C9
		if (health >= 0x100) {
			health = 0x100;
		}
		// fild health; fmul 1/256 (0x7E1740); fimul Strength; _ftol. No
		// floor of 1 here (the other [Units]-style readers have one).
		BuildingTypeClass const * const type = building->Type; // +0x520
		building->Health = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(health), 0x1p-8),
			static_cast<double>(type->Strength))); // +0x6C; +0xA0
		if (building->Health > type->Strength - 3) {
			building->Health = type->Strength;
		}
		building->EstimatedHealth = building->Health; // +0x70
		frame.Coords = CoordStruct{cell.X * 256 + 0x80, cell.Y * 256 + 0x80, 0};
		CoordStruct const coords = frame.Coords;
		if (!building->Unlimbo(frame.Coords, static_cast<DirType>(facing))) { // slot 54
			delete building; // slot 8 with 1
			continue;
		}
		if (building->Spotlight != nullptr) { // +0x600
			building->Spotlight->SetBehaviour(static_cast<SpotlightBehaviour>(spotlight)); // 0x436BE0
		}
		if (powered) {
			building->GoOnline(); // 0x452260, inlined
		} else {
			building->GoOffline(); // 0x452360
		}
		building->unknown_bool_41D = false; // +0x41D
		if (building->Type->NeedsEngineer && !building->HasEngineer) { // +0x1552; +0x6CC
			building->DisableStuff(); // 0x452480
		}
		// Each upgrade the count asks for, at the same place and facing;
		// one that does not go down is left in limbo (not deleted). The
		// executable takes `upgradeCount` indices from the three in the
		// frame and, for a count above 3, the words after them (the
		// coordinates, then the line's text) as more indices.
		if constexpr (Fixes::Enabled) {
			// FIX BuildingINIUpgradeCount: the executable reads the words
			// after the three upgrade indices (the coordinates, the text)
			// as more indices for a count above 3, indexing the type array
			// with them; this takes at most three.
			if (upgradeCount > 3) {
				upgradeCount = 3;
			}
		}
		for (int i = 0; i < upgradeCount; ++i) {
			int index;
			std::memcpy(&index, reinterpret_cast<char const *>(&frame) + i * 4, sizeof(index)); // past the three: the words after them
			if (index == -1) {
				continue;
			}
			BuildingTypeClass * const upgradeType = BuildingTypeClass::ArrayItems[index];
			BuildingClass * const upgrade = GameNew<BuildingClass>(upgradeType, house);
			if constexpr (Fixes::Enabled) {
				// FIX BuildingINIUpgradeNoMemory: the executable puts down
				// the null answer of a failed allocation (a fault); this
				// makes nothing.
				if (upgrade == nullptr) {
					continue;
				}
			}
			frame.UpgradeCoords = coords;
			upgrade->Unlimbo(frame.UpgradeCoords, static_cast<DirType>(facing)); // slot 54; the answer is not used
		}
		// The turret picture stands on the frame of the building's facing
		// (32 steps) and does not step on its own. HasTurret is asked
		// twice.
		if (building->HasTurret() && building->HasTurret() // slot 255
			&& building->Anims[static_cast<int>(BuildingAnimSlot::Turret)] != nullptr) { // +0x580
			DirStruct const current = building->PrimaryFacing.Current(); // +0x388; 0x4C93D0
			AnimClass * const turret = building->Anims[static_cast<int>(BuildingAnimSlot::Turret)];
			turret->Animation.Value = TurretFrames[(((current.Raw >> 10) + 1) >> 1) & 0x1F]; // +0xAC
			turret->Animation.Step = 0; // +0xC4
		}
	}
}

// gamemd 0x44FE60 BuildingClass::WriteINI(CCINIClass*)
void BuildingClass::WriteINI(CCINIClass * ini)
{
	ini->Clear(Section, nullptr); // 0x5257C0
	for (int i = 0; i < Array.Count; ++i) { // 0xA8EB50, the count re-read each pass
		BuildingClass * const building = Array.Items[i]; // 0xA8EB44
		if (building->InLimbo || building->Type->LaserFence) { // +0x81; +0x520, +0x16BF
			continue;
		}
		building->WriteINILine(ini);
	}
}

// gamemd 0x44FEC0 BuildingClass::WriteINILine(CCINIClass*) (?)
void BuildingClass::WriteINILine(CCINIClass * ini)
{
	char key[12];
	// The id through the IRTTITypeInfo interface (its slot 4, Fetch_ID).
	std::snprintf(key, sizeof(key), "%d", Fetch_ID()); // 0x7C8EF4; 0x817F6C
	int const spotlight = Spotlight != nullptr ? static_cast<int>(Spotlight->BehaviourMode) : 0; // +0x600; +0xDC
	char const * tag = "None"; // 0x817F64
	// The tag type's name (+0x24 of the tag, +0x24 of its type); a tag
	// without a type writes "None" as well.
	if (AttachedTag != nullptr && AttachedTag->Type != nullptr) { // +0x34
		tag = AttachedTag->Type->ID;
	}
	// The facing in 256 steps, rounded (the word read as a dword; the mask
	// drops what the high half adds).
	unsigned const raw = PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
	int const facing = static_cast<int>((((raw >> 7) + 1) >> 1) & 0xFF);
	CellStruct where;
	short const y = GetMapCoords(&where)->Y; // slot 110
	short const x = GetMapCoords(&where)->X;
	// fmul 256 (0x7E1710), fadd 0.5 (0x7E1738), _ftol.
	int const health = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(GetHealthPercentage(), 256.0), 0.5)); // 0x5F5C60
	// The executable's sprintf calls have no size: 128 bytes hold every
	// line with names of their lengths; here each piece is cut at the end
	// of the buffer instead.
	char value[0x80];
	std::snprintf(value, sizeof(value), "%s,%s,%d,%d,%d,%d,%s,%d,%d,%d,%d,%d", // 0x8190E4
		Owner->PlainName, Type->ID, health, x, y, facing, tag, // +0x21C, +0x15FF4; +0x520, +0x24
		AI_Sellable, BeingProduced, HasPower, static_cast<signed char>(UpgradeLevel), spotlight); // +0x6DC, +0x6CA, +0x660, +0x702
	for (int i = 0; i < 3; ++i) {
		std::size_t const used = std::strlen(value);
		std::snprintf(value + used, sizeof(value) - used, ",%s", Upgrades[i] != nullptr ? Upgrades[i]->ID : "None"); // +0x5EC; 0x8190E0
	}
	std::size_t used = std::strlen(value);
	std::snprintf(value + used, sizeof(value) - used, ",%d", ShouldRebuild ? 1 : 0); // +0x6CB; 0x8190DC
	used = std::strlen(value);
	std::snprintf(value + used, sizeof(value) - used, ",%d", ShowRealName ? 1 : 0); // +0x6C9
	ini->WriteString(Section, key, value); // 0x528660
}
