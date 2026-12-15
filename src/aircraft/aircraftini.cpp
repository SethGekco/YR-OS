// The [Aircraft] section of a scenario: read and written (wave 13a).
#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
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

char const Section[] = "Aircraft"; // 0x7E2248 -> 0x817460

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
		// FIX AircraftINIMissingToken: the executable hands atoi the null of a
		// missing token (a fault); this reads it as 0.
		if (token == nullptr) {
			return 0;
		}
	}
	return std::atoi(token);
}

} // namespace

// gamemd 0x41B110 AircraftClass::ReadINI(CCINIClass*)
void AircraftClass::ReadINI(CCINIClass * ini)
{
	ini->Reset(); // 0x526B00
	int const count = ini->GetKeyCount(Section); // 0x526960
	for (int line = 0; line < count; ++line) {
		char buffer[0x80];
		ini->ReadString(Section, ini->GetKeyName(Section, line), nullptr, buffer, sizeof(buffer)); // 0x526CC0; 0x528A10
		char const * const houseName = std::strtok(buffer, ",");
		// The executable looks a null name (an empty line) up and faults.
		if constexpr (Fixes::Enabled) {
			// FIX AircraftINIEmptyLine: the executable compares a null house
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
		int const typeIndex = AircraftTypeClass::FindIndex(Next_Token()); // 0x41CAA0
		if (typeIndex == -1) {
			continue;
		}
		HouseClass * const house = HouseClass::ArrayItems[houseIndex]; // 0xA8022C
		// operator new(0x6D8) (0x7C8E17), then the constructor (0x413D20);
		// GameNew answers null when nothing could be made.
		AircraftClass * const aircraft = GameNew<AircraftClass>(AircraftTypeClass::Array.Items[typeIndex], house); // 0xA8B21C
		if (aircraft == nullptr) {
			continue;
		}
		int const health = Number(Next_Token());
		CellStruct cell;
		if (ScenarioClass::NewINIFormat >= 4) { // 0xA8ED7C
			cell.X = static_cast<short>(Number(Next_Token()));
			cell.Y = static_cast<short>(Number(Next_Token()));
		} else {
			// One number: x in its low seven bits (the remainder keeps the
			// sign), y the quotient by 128 toward zero.
			int const packed = Number(Next_Token());
			cell.X = static_cast<short>(packed % 128);
			cell.Y = static_cast<short>(packed / 128);
		}
		CoordStruct const coords{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		int const facing = Number(Next_Token());
		Mission const mission = static_cast<Mission>(MissionControlClass::FindIndex(Next_Token())); // 0x5B3910
		TagTypeClass * const tagType = TagTypeClass::FindByNameOrID(Next_Token()); // 0x6E5E70
		if (tagType != nullptr) {
			TagClass * const tag = TagClass::GetInstance(tagType); // 0x6E52A0
			if (tag != nullptr) {
				aircraft->AttachTrigger(tag); // 0x5F5B50
			}
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			aircraft->Veterancy.SetPercent(std::atoi(token)); // +0x150; 0x7500E0
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			aircraft->Group = std::atoi(token); // +0x214
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			aircraft->RecruitableA = std::atoi(token) != 0; // +0x421
		}
		if (char const * const token = Next_Token(); token != nullptr) {
			aircraft->RecruitableB = std::atoi(token) != 0; // +0x422
		}
		if (!aircraft->Unlimbo(coords, static_cast<DirType>(facing))) { // slot 54
			delete aircraft; // slot 8 with 1
			continue;
		}
		// fild health; fimul Strength; fmul 1/256 (0x7E1740); _ftol.
		AircraftTypeClass const * const type = aircraft->Type; // +0x6C4
		aircraft->Health = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(health),
			static_cast<double>(type->Strength)), 0x1p-8)); // +0x6C; +0xA0
		if (aircraft->Health > type->Strength - 3) {
			aircraft->Health = type->Strength;
		}
		if (aircraft->Health == 0) {
			aircraft->Health = 1;
		}
		aircraft->EstimatedHealth = aircraft->Health; // +0x70
		aircraft->QueueMission(mission, false); // slot 122
		aircraft->NextMission();                // slot 123, whether ready or not
	}
}

// gamemd 0x41AF80 AircraftClass::WriteINI(CCINIClass*)
void AircraftClass::WriteINI(CCINIClass * ini)
{
	ini->Clear(Section, nullptr); // 0x5257C0
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E394, the count re-read each pass
		AircraftClass * const aircraft = Array.Items[i];
		if (aircraft == nullptr || aircraft->InLimbo || !aircraft->IsAlive) { // +0x81; +0x90
			continue;
		}
		char key[12];
		std::snprintf(key, sizeof(key), "%d", i); // 0x7C8EF4; 0x817F6C
		char const * tag = "None"; // 0x817F64
		if (aircraft->AttachedTag != nullptr) { // +0x34
			// The executable takes the tag type's name (+0x24, +0x24)
			// unchecked; a tag without a type writes "None" here.
			if (aircraft->AttachedTag->Type != nullptr) {
				tag = aircraft->AttachedTag->Type->ID;
			}
		}
		// The facing in 256 steps, rounded (the word read as a dword; the
		// mask drops what the high half adds).
		unsigned const raw = aircraft->PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
		int const facing = static_cast<int>((((raw >> 7) + 1) >> 1) & 0xFF);
		int const veterancy = aircraft->Veterancy.GetPercent(); // 0x7500D0
		char const * const mission = MissionControlClass::GetNameOf(aircraft->GetCurrentMission()); // slot 97; 0x5B3950
		CellStruct where;
		short const y = aircraft->GetMapCoords(&where)->Y; // slot 110
		short const x = aircraft->GetMapCoords(&where)->X;
		int const health = FPU::Ftol(FPU::Chop_Multiply(aircraft->GetHealthPercentage(), 256.0)); // 0x5F5C60; 0x7E1710
		char value[0x80];
		// The executable's sprintf has no size; every field fits the 128
		// bytes for names of their lengths.
		std::snprintf(value, sizeof(value), "%s,%s,%d,%d,%d,%d,%s,%s,%d,%d,%d,%d", // 0x817F40
			aircraft->Owner->PlainName, aircraft->Type->ID, health, x, y, facing, mission, tag, veterancy, // +0x21C; +0x15FF4; +0x6C4
			aircraft->Group, aircraft->RecruitableA ? 1 : 0, aircraft->RecruitableB ? 1 : 0);
		ini->WriteString(Section, key, value); // 0x528660
	}
}
