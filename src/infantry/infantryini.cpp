// The [Infantry] section of a scenario: read (wave 21a).
#include "infantry/infantryclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

char const Section[] = "Infantry"; // 0x7EAEF8 -> 0x8173D0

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
		// FIX InfantryINIMissingToken: the executable hands atoi the null of a
		// missing token (a fault); this reads it as 0.
		if (token == nullptr) {
			return 0;
		}
	}
	return std::atoi(token);
}

} // namespace

// gamemd 0x51FB00 InfantryClass::ReadINI(CCINIClass *) (?)
void InfantryClass::ReadINI(CCINIClass * ini)
{
	ini->Reset(); // 0x526B00
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int line = 0; line < count; ++line) {
		char buffer[0x80];
		ini->ReadString(Section, ini->GetKeyName(Section, line), nullptr, buffer, sizeof(buffer)); // 0x526CC0; 0x528A10
		char const * const houseName = std::strtok(buffer, ",");
		// The executable looks a null name (an empty line) up and faults.
		if constexpr (Fixes::Enabled) {
			// FIX InfantryINIEmptyLine: the executable compares a null house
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
		int const typeIndex = InfantryTypeClass::FindIndex(Next_Token()); // 0x523C90
		if (typeIndex == -1) {
			continue;
		}
		// operator new(0x6F0) (0x7C8E17), then the constructor (0x517A50);
		// GameNew answers null when nothing could be made.
		InfantryClass * const soldier = GameNew<InfantryClass>(InfantryTypeClass::Array.Items[typeIndex], house); // 0xA8E34C
		if (soldier == nullptr) {
			continue;
		}
		int const health = Number(Next_Token());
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
		// The cell's centre, taken back to its corner (toward zero) and
		// moved to the sub-position: the table at 0x89E9F0 read at any
		// index the file gives.
		int spot = Number(Next_Token());
		if constexpr (Fixes::Enabled) {
			// FIX InfantryIniSpotBound: the executable reads the
			// sub-position table at any index (the data around it, which
			// this cannot reproduce); this takes one outside 0 to 4 as the
			// centre.
			if (spot < 0 || spot > 4) {
				spot = 0;
			}
		}
		int const centreX = cell.X * 256 + 128;
		int const centreY = cell.Y * 256 + 128;
		CoordStruct coords{((centreX + ((centreX >> 31) & 0xFF)) >> 8) * 256 + CellClass::SubpositionOffset[spot].X,
			((centreY + ((centreY >> 31) & 0xFF)) >> 8) * 256 + CellClass::SubpositionOffset[spot].Y,
			CellClass::SubpositionOffset[spot].Z};
		Mission const mission = static_cast<Mission>(MissionControlClass::FindIndex(Next_Token())); // 0x5B3910
		char const * token = Next_Token();
		int const facing = token != nullptr ? std::atoi(token) : 0;
		if (token = Next_Token(); token != nullptr) {
			if (TagTypeClass * const tagType = TagTypeClass::FindByNameOrID(token)) { // 0x6E5E70
				if (TagClass * const tag = TagClass::GetInstance(tagType)) { // 0x6E52A0
					soldier->AttachTrigger(tag); // 0x5F5B50
				}
			}
		}
		if (token = Next_Token(); token != nullptr) {
			soldier->Veterancy.SetPercent(std::atoi(token)); // +0x150; 0x7500E0
		}
		if (token = Next_Token(); token != nullptr) {
			soldier->Group = std::atoi(token); // +0x214
		}
		if (token = Next_Token(); token != nullptr) {
			// With the field the soldier stands on the ground, or a bridge's
			// height above it.
			soldier->OnBridge = std::atoi(token) != 0; // +0x8C
			coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
			if (soldier->OnBridge) {
				coords.Z += InitialValues::g_a8f234; // 0xA8F234, a bridge's height
			}
		}
		if (token = Next_Token(); token != nullptr) {
			soldier->RecruitableA = std::atoi(token) != 0; // +0x421
		}
		if (token = Next_Token(); token != nullptr) {
			soldier->RecruitableB = std::atoi(token) != 0; // +0x422
		}
		if (MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}) == &MapClass::InvalidCell // 0x565730; 0xABDC50
			|| !soldier->Unlimbo(coords, static_cast<DirType>(facing))) { // slot 54
			delete soldier; // slot 8 with 1
			continue;
		}
		// fild health; fmul 1/256 (0x7E1740); fimul Strength; _ftol.
		InfantryTypeClass const * const type = soldier->Type; // +0x6C0
		soldier->Health = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(health), 0x1p-8),
			static_cast<double>(type->Strength))); // +0x6C; +0xA0
		if (soldier->Health > type->Strength - 3) {
			soldier->Health = type->Strength;
		}
		if (soldier->Health < 1) {
			soldier->Health = 1;
		}
		soldier->EstimatedHealth = soldier->Health; // +0x70
		soldier->QueueMission(mission, false); // slot 122
		soldier->NextMission();                // slot 123, whether ready or not
	}
}

// gamemd 0x51FEF0 InfantryClass::WriteINI(CCINIClass *) (?)
void InfantryClass::WriteINI(CCINIClass * ini)
{
	ini->Clear(Section, nullptr); // 0x5257C0
	for (int i = 0; i < Array.Count; ++i) { // 0xA83DF8, the count re-read each pass
		InfantryClass * const soldier = Array.Items[i]; // 0xA83DEC
		// Only InLimbo is asked (not IsAlive, unlike the aircraft's); a
		// null entry, read unchecked by the original, is passed over here.
		if (soldier == nullptr || soldier->InLimbo) { // +0x81
			continue;
		}
		char key[12];
		std::snprintf(key, sizeof(key), "%d", i); // 0x7C8EF4; 0x817F6C
		char const * tag = "None"; // 0x817F64
		if (soldier->AttachedTag != nullptr) { // +0x34
			// The executable takes the tag type's name (+0x24, +0x24)
			// unchecked; a tag without a type writes "None" here.
			if (soldier->AttachedTag->Type != nullptr) {
				tag = soldier->AttachedTag->Type->ID;
			}
		}
		// The current mission (slot 97, asked twice), the queued one when
		// that is None.
		Mission mission = soldier->GetCurrentMission();
		if (mission == Mission::None) {
			mission = soldier->QueuedMission; // +0xB4
		} else {
			mission = soldier->GetCurrentMission();
		}
		// The facing in 256 steps, rounded (the word read as a dword; the
		// mask drops what the high half adds).
		unsigned const raw = soldier->PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
		int const facing = static_cast<int>((((raw >> 7) + 1) >> 1) & 0xFF);
		CoordStruct const where = soldier->Location; // +0x9C, a copy
		int const veterancy = soldier->Veterancy.GetPercent(); // +0x150; 0x7500D0
		char const * const missionName = MissionControlClass::GetNameOf(mission); // 0x5B3950
		int const position = CellClass::OccupationBitOfPosition(where); // 0x4810A0
		CellStruct cell;
		short const y = soldier->GetMapCoords(&cell)->Y; // slot 110
		short const x = soldier->GetMapCoords(&cell)->X;
		int const health = FPU::Ftol(FPU::Chop_Multiply(soldier->GetHealthPercentage(), 256.0)); // 0x5F5C60; 0x7E1710
		char value[0x80];
		// The executable's sprintf has no size; every field fits the 128
		// bytes for names of their lengths.
		std::snprintf(value, sizeof(value), "%s,%s,%d,%d,%d,%d,%s,%d,%s,%d,%d,%d,%d,%d", // 0x825584
			soldier->Owner->PlainName, soldier->Type->ID, health, x, y, position, missionName, facing, tag, // +0x21C; +0x15FF4; +0x6C0
			veterancy, soldier->Group, soldier->OnBridge ? 1 : 0, // +0x214; +0x8C
			soldier->RecruitableA ? 1 : 0, soldier->RecruitableB ? 1 : 0); // +0x421; +0x422
		ini->WriteString(Section, key, value); // 0x528660
	}
}
