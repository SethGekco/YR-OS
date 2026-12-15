#include "unit/unitclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

char const Section[] = "Units"; // 0x7F5C38 -> 0x8458F0

// The next comma-separated token of the line strtok holds (0x7C9CC2,
// delimiters at 0x817F70).
char * Next_Token()
{
	return std::strtok(nullptr, ",");
}

// atoi (0x7C9BFD) of a token.
// FIX UnitIniShortLine: the executable passes strtok's null on for a
// missing token, so a [Units] line too short faults in atoi; this reads a
// missing token as 0.
int Number(char const * token)
{
	if constexpr (Fixes::Enabled) {
		if (token == nullptr) {
			return 0;
		}
	}
	return std::atoi(token);
}

} // namespace

// gamemd 0x743270 UnitClass::ReadINI(CCINIClass*)
void UnitClass::ReadINI(CCINIClass * ini)
{
	ini->Reset(); // 0x526B00
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): followers by [Units] line.
		Library::Delta4::Follow_Start();
	}
	// The followed-unit index of each line that has one, in line order
	// (a DynamicVectorClass<int> on the stack, vtable 0x7E4E78, growing by
	// 10; AddItem inlined).
	DynamicVectorClass<int> follows;
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int line = 0; line < count; ++line) {
		char buffer[0x80];
		ini->ReadString(Section, ini->GetKeyName(Section, line), nullptr, buffer, sizeof(buffer)); // 0x526CC0; 0x528A10
		char const * const houseName = std::strtok(buffer, ",");
		// FIX UnitIniEmptyLine: the executable compares a null name (an
		// empty line) with the houses' names (a fault); this skips the
		// line.
		// (LIBRARY Delta4 (Phobos 0.4): <Player @ X> as the owner on a
		// skirmish or multiplayer map.)
		int const houseIndex = !Fixes::Enabled || houseName != nullptr
			? (Library::Points ? Library::Delta4::Placed_Owner(houseName) : HouseClass::FindIndexByName(houseName)) // 0x50C170
			: -1;
		if (houseIndex == -1) {
			continue;
		}
		// A missing type field is null, which FindIndex answers with -1
		// (it tests for null itself).
		int const typeIndex = UnitTypeClass::FindIndex(Next_Token()); // 0x747370
		HouseClass * const house = HouseClass::ArrayItems[houseIndex]; // 0xA8022C
		if (typeIndex == -1) {
			continue;
		}
		// operator new(0x8E8) (0x7C8E17), then the constructor (0x7353C0);
		// GameNew answers null when nothing could be made.
		UnitClass * const unit = GameNew<UnitClass>(UnitTypeClass::Array.Items[typeIndex], house); // 0xA83CE4
		if (unit == nullptr) {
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
		CoordStruct coords{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		int const facing = Number(Next_Token());
		Mission const mission = static_cast<Mission>(MissionControlClass::FindIndex(Next_Token())); // 0x5B3910
		TagTypeClass * const tagType = TagTypeClass::FindByNameOrID(Next_Token()); // 0x6E5E70
		if (tagType != nullptr) {
			TagClass * const tag = TagClass::GetInstance(tagType); // 0x6E52A0
			if (tag != nullptr) {
				unit->AttachTrigger(tag); // 0x5F5B50
			}
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			unit->Veterancy.SetPercent(std::atoi(token)); // +0x150; 0x7500E0
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			unit->Group = std::atoi(token); // +0x214
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			unit->OnBridge = std::atoi(token) != 0; // +0x8C
			if (unit->OnBridge) {
				coords.Z = MapClass::Instance.GetZPos(coords) + Unsorted::BridgeHeight; // 0x578080; 0xB1D0AC
			}
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			follows.AddItem(std::atoi(token));
			if constexpr (Library::Points) {
				Library::Delta4::Follow_Index(line, std::atoi(token)); // LIBRARY Delta4
			}
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			unit->RecruitableA = std::atoi(token) != 0; // +0x421
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			unit->RecruitableB = std::atoi(token) != 0; // +0x422
		}
		if (!unit->Unlimbo(coords, static_cast<DirType>(facing))) { // slot 54
			delete unit; // slot 8 with 1
			continue;
		}
		// fild health; fimul Strength; fmul 1/256 (0x7E1740); _ftol.
		ObjectTypeClass const * const type = unit->Type; // +0x6C4
		unit->Health = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(health),
			static_cast<double>(type->Strength)), 0x1p-8)); // +0x6C; +0xA0
		if (unit->Health > type->Strength - 3) {
			unit->Health = type->Strength;
		}
		if (unit->Health == 0) {
			unit->Health = 1;
		}
		unit->EstimatedHealth = unit->Health; // +0x70
		unit->QueueMission(mission, false); // slot 122
		if (unit->ReadyToNextMission()) { // slot 128
			unit->NextMission(); // slot 123
		}
		if constexpr (Library::Points) {
			Library::Delta4::Follow_Made(line, unit); // LIBRARY Delta4
		}
	}
	// Each vehicle of Array takes the vehicle the line at its own position
	// named (the positions of Array and of the lines need not agree: a
	// vehicle made before, a line without a follower index or a vehicle
	// deleted all shift them, as in the executable). The executable reads
	// the index list unchecked; a position past its end reads as -1 here.
	// LIBRARY Delta4 (Phobos 0.4): by [Units] line instead.
	if constexpr (Library::Points) {
		if (!Library::Delta4::Link_Followers()) {
			for (int i = 0; i < Array.Count; ++i) {
				int const index = i < follows.Count ? follows.Items[i] : -1;
				UnitClass * const unit = Array.Items[i];
				if (index != -1 && static_cast<unsigned>(index) < static_cast<unsigned>(Array.Count)) {
					UnitClass * const follower = Array.Items[index];
					unit->FollowerCar = follower;
					follower->IsFollowerCar = true;
				} else {
					unit->FollowerCar = nullptr;
				}
			}
		}
	} else {
		for (int i = 0; i < Array.Count; ++i) {
			int const index = i < follows.Count ? follows.Items[i] : -1;
			UnitClass * const unit = Array.Items[i];
			if (index != -1 && static_cast<unsigned>(index) < static_cast<unsigned>(Array.Count)) {
				UnitClass * const follower = Array.Items[index];
				unit->FollowerCar = follower; // +0x6C8
				follower->IsFollowerCar = true; // +0x6D0
			} else {
				unit->FollowerCar = nullptr;
			}
		}
	}
}

// gamemd 0x7436E0 UnitClass::WriteINI(CCINIClass*)
void UnitClass::WriteINI(CCINIClass * ini)
{
	ini->Clear(Section, nullptr); // 0x5257C0
	for (int i = 0; i < Array.Count; ++i) {
		UnitClass * const unit = Array.Items[i];
		if (unit == nullptr || unit->InLimbo || !unit->IsAlive) { // +0x81; +0x90
			continue;
		}
		char key[12];
		std::snprintf(key, sizeof(key), "%d", i); // 0x7C8EF4; 0x817F6C
		int follows = -1;
		if (unit->FollowerCar != nullptr) { // +0x6C8; FindItemIndex inlined
			for (int k = 0; k < Array.Count; ++k) {
				if (Array.Items[k] == unit->FollowerCar) {
					follows = k;
					break;
				}
			}
		}
		char const * tag = "None"; // 0x817F64
		if (unit->AttachedTag != nullptr && unit->AttachedTag->Type != nullptr) { // +0x34; +0x24
			tag = unit->AttachedTag->Type->ID; // +0x24
		}
		// The facing in 256 steps, rounded (the word read as a dword; the
		// mask drops what the high half adds).
		unsigned const raw = unit->PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
		int const facing = static_cast<int>((((raw >> 7) + 1) >> 1) & 0xFF);
		int const veterancy = unit->Veterancy.GetPercent(); // 0x7500D0
		char const * const mission = MissionControlClass::GetNameOf(unit->GetCurrentMission()); // slot 97; 0x5B3950
		CellStruct where;
		short const y = unit->GetMapCoords(&where)->Y; // slot 110
		short const x = unit->GetMapCoords(&where)->X;
		int const health = FPU::Ftol(FPU::Chop_Multiply(unit->GetHealthPercentage(), 256.0)); // 0x5F5C60; 0x7E1710
		char value[0x80];
		// The executable's sprintf has no size; every field fits the 128
		// bytes for names of their lengths.
		std::snprintf(value, sizeof(value), "%s,%s,%d,%d,%d,%d,%s,%s,%d,%d,%d,%d,%d,%d", // 0x845910
			unit->Owner->PlainName, unit->Type->ID, health, x, y, facing, mission, tag, veterancy, // +0x21C; +0x15FF4; +0x6C4
			unit->Group, unit->OnBridge ? 1 : 0, follows, unit->RecruitableA ? 1 : 0, unit->RecruitableB ? 1 : 0);
		ini->WriteString(Section, key, value); // 0x528660
	}
}
