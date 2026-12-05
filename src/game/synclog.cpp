// The multiplayer sync log (wave 17a).

#include "game/synclog.h"

#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "abstract/abstractclass.h"
#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "layer/layerclass.h"
#include "layer/logicclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/framecrc.h"
#include "session/nodenametype.h"
#include "text/convert.h"
#include "text/stricmp.h"
#include "types/objecttypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <new>

namespace Game {

bool EnableMPSyncDebug = false;
int FrameRandom = 0;
// gamemd 0x646E10 Game::SyncLog initializer (?)
// gamemd 0x646E60 Game::SyncLog exit routine (?)
SyncLogFrame SyncLog[256] = {};

} // namespace Game

// gamemd 0x646C90 SyncLogFrame::SyncLogFrame() (?)
SyncLogFrame::SyncLogFrame() = default;

// gamemd 0x646CE0 SyncLogFrame::~SyncLogFrame() (?)
SyncLogFrame::~SyncLogFrame()
{
	if (Buffer != nullptr) {
		::operator delete(Buffer); // 0x7C8B3D
	}
}

namespace {

// Not game functions: the pieces every record of LogFrameCRC repeats
// inline.

// X / 10 plus Y / 10 times 0x10000 (idiv, toward zero; the sum wraps).
int PackCoords(CoordStruct const & where)
{
	return static_cast<int>(static_cast<unsigned>(where.X / 10) + (static_cast<unsigned>(where.Y / 10) << 16));
}

// A facing in 256 steps, rounded. The executable shifts the whole dword
// of the DirStruct (the padding word above Raw), which cannot reach the
// byte kept.
unsigned char FacingByte(DirStruct const & facing)
{
	return static_cast<unsigned char>(((static_cast<unsigned>(facing.Raw) >> 7) + 1) >> 1);
}

// The id of what a techno aims at or heads for: a techno's slot 16 answer,
// a cell's position (Y in the high word, the X sign-extended over it), 0
// for anything else; then its RTTI name.
void LogTarget(AbstractClass const * target, int & id, char (&kind)[0x17], char & end)
{
	if (target == nullptr) {
		id = 0;
		kind[0] = '\0';
		return;
	}
	int value = 0;
	if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
		value = target->GetArrayIndex(); // slot 16
	} else if (target->WhatAmI() == AbstractType::Cell) { // slot 11
		CellClass const * const cell = static_cast<CellClass const *>(target);
		value = static_cast<int>((static_cast<unsigned>(static_cast<int>(cell->MapCoords.Y)) << 16) // +0x26
			| static_cast<unsigned>(static_cast<int>(cell->MapCoords.X))); // +0x24
	}
	char const * const name = AbstractClass::GetRTTIName(target->WhatAmI()); // 0x40DCB0
	end = '\0';
	id = value;
	std::strncpy(kind, name, sizeof(kind));
}

// What every techno record starts with: the place, the body's facing and
// the mission.
void LogPlace(SyncLogTechno & record, TechnoClass const & techno)
{
	record.Coords = PackCoords(techno.Location); // +0x9C
	record.Facing = FacingByte(techno.PrimaryFacing.Current()); // +0x388; 0x4C93D0
}

// A foot's speed: SpeedPercentage (+0x578) times 256.0 (0x7E1710),
// truncated (_ftol), its low byte.
unsigned char SpeedByte(FootClass const & foot)
{
	return static_cast<unsigned char>(FPU::Ftol(FPU::Chop_Multiply(foot.SpeedPercentage, 256.0)));
}

// A display layer's or the logic list's objects, from `cursor`; the count
// logged. An animation whose Fetch_ID is -2 is skipped.
int LogObjects(DynamicVectorClass<ObjectClass *> const & list, SyncLogObject *& cursor)
{
	int logged = 0;
	for (int i = 0; i < list.Count; ++i) { // the count read anew each time
		ObjectClass const * const object = list.Items[i];
		if (object->WhatAmI() == AbstractType::Anim && object->Fetch_ID() == -2) { // IRTTITypeInfo slot 4
			continue;
		}
		SyncLogObject & record = *cursor;
		record.Coords = PackCoords(object->Location); // +0x9C
		AbstractType const kind = object->WhatAmI(); // asked three times in the original
		record.Kind = static_cast<short>(kind);
		if (kind == AbstractType::Wave || kind == AbstractType::BuildingLight) {
			record.TypeIndex = -1;
			record.TypeID[0] = '\0';
		} else {
			ObjectTypeClass const * const type = object->GetType(); // slot 34, asked twice
			record.TypeIndex = type->GetArrayIndex(); // slot 16
			record.TypeIDEnd = '\0';
			std::strncpy(record.TypeID, type->ID, sizeof(record.TypeID)); // +0x24
		}
		HouseClass const * const house = object->GetOwningHouse(); // slot 15
		record.House = house != nullptr ? static_cast<unsigned char>(house->ArrayIndex) : 0xFF; // +0x30
		++cursor;
		++logged;
	}
	return logged;
}

} // namespace

// gamemd 0x650A90 Game::LogFrameCRC(int)
void Game::LogFrameCRC(int slot)
{
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	if (!EnableMPSyncDebug) { // 0xB04880
		FrameRandom = random.Random(); // 0x65C780; 0xAFA26C
		return;
	}
	SyncLogFrame & frame = SyncLog[slot]; // 0xAC6660, 0x33C bytes each
	frame.CRC = EventClass::CurrentFrameCRC; // 0xAC51FC
	frame.Random = random.Random();
	frame.Frame = Unsorted::CurrentFrame; // 0xA8ED84

	// The players.
	for (int i = 0; i < 8; ++i) {
		SyncLogHouse & line = frame.Houses[i];
		line.Index = -1;
		if (i >= HouseClass::ArrayCount) { // 0xA80238
			continue;
		}
		HouseClass const * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		line.Name[0] = '\0';
		// The lobby's players of this house index: the last one's name.
		for (int node = 0; node < NodeNameType::Array.Count; ++node) { // 0xA8DA84
			NodeNameType * const entry = NodeNameType::Array.Items[node]; // 0xA8DA78
			if (entry->HouseIndex == i) { // +0x6F
				std::strncpy(line.Name, WideToCharRing(entry->Name), sizeof(line.Name)); // 0x7350C0
			}
		}
		char const * const country = house->Type->ID; // +0x34, +0x24
		if (line.Name[0] == '\0'
			&& (Game_stricmp(country, "Neutral") == 0 || Game_stricmp(country, "Special") == 0)) { // 0x7C8D20; 0x82BA08, 0x817318
			std::strcpy(line.Name, country); // inline; seven characters, as the names matched
		}
		line.ColorSchemeEnd = '\0';
		line.IsHuman = static_cast<char>(house->IsHumanPlayer); // +0x1EC
		std::strncpy(line.ColorScheme, ColorScheme::Array.Items[house->ColorSchemeIndex]->ID, // 0xB054D4; +0x16054; +0x304
			sizeof(line.ColorScheme));
		line.Index = i;
		line.CountryEnd = '\0';
		std::strncpy(line.Country, HouseTypeClass::ArrayItems[house->Type->TypeIndex]->ID, sizeof(line.Country)); // 0xA83C9C; +0xB4
	}

	// The buffer: room for every techno and every listed object, plus 1 KB.
	int const technos = InfantryClass::Array.Count + UnitClass::Array.Count + AircraftClass::Array.Count
		+ BuildingClass::Array.Count; // 0xA83DF8, 0x8B4118, 0xA8E3A0, 0xA8EB50
	int objects = LogicClass::Instance.Count; // 0x87F788
	for (LayerClass const & layer : LayerArray) { // 0x8A0360, five
		objects += layer.Count;
	}
	if (frame.Buffer == nullptr) {
		// The first frame of this slot allocates the size the slot holds
		// (128 KB from the start-up, 0x646E10, until it is grown).
		frame.Buffer = static_cast<unsigned char *>(::operator new(frame.BufferSize)); // 0x7C8E17
	}
	unsigned const needed = static_cast<unsigned>(objects * 0x28 + technos * 0x68);
	if (needed + 0x400u > frame.BufferSize) {
		::operator delete(frame.Buffer); // 0x7C8B3D
		frame.BufferSize = (needed + 0xFFFFu) & 0xFFFF0000u;
		// "Adjusted allocation of log %d to %dKb\n" to the compiled-out
		// debug print (0x4068E0).
		frame.Buffer = static_cast<unsigned char *>(::operator new(frame.BufferSize));
	}

	SyncLogTechno * techno = reinterpret_cast<SyncLogTechno *>(frame.Buffer);
	frame.Technos = techno;
	int logged = 0;

	// Infantry.
	frame.InfantryCount = InfantryClass::Array.Count;
	for (int i = 0; i < InfantryClass::Array.Count; ++i) {
		InfantryClass const * const soldier = InfantryClass::Array.Items[i]; // 0xA83DEC
		SyncLogTechno & record = *techno;
		LogPlace(record, *soldier);
		record.Mission = static_cast<unsigned char>(soldier->GetCurrentMission()); // slot 97
		record.TypeIndex = soldier->Type->ArrayIndex; // +0x6C0, +0xDF8
		record.Speed = SpeedByte(*soldier);
		record.TypeIDEnd = '\0';
		record.House = static_cast<unsigned char>(soldier->Owner->ArrayIndex); // +0x21C, +0x30
		std::strncpy(record.TypeID, soldier->Type->ID, sizeof(record.TypeID));
		LogTarget(soldier->Destination, record.DestinationID, record.DestinationKind, record.DestinationKindEnd); // +0x5A4
		LogTarget(soldier->Target, record.TargetID, record.TargetKind, record.TargetKindEnd); // +0x2B4
		++techno;
		++logged;
	}

	// Vehicles, with the turret's facing and the locomotor's track.
	frame.UnitCount = UnitClass::Array.Count;
	for (int i = 0; i < UnitClass::Array.Count; ++i) {
		UnitClass const * const unit = UnitClass::Array.Items[i]; // 0x8B410C
		SyncLogTechno & record = *techno;
		LogPlace(record, *unit);
		record.TurretFacing = FacingByte(unit->SecondaryFacing.Current()); // +0x3A0
		record.Mission = static_cast<unsigned char>(unit->GetCurrentMission());
		record.TypeIndex = unit->Type->ArrayIndex; // +0x6C4, +0xDF8
		record.Speed = SpeedByte(*unit);
		record.House = static_cast<unsigned char>(unit->Owner->ArrayIndex);
		// A vehicle without a locomotor (+0x674) raises a COM error
		// (0x7DC720 with E_POINTER).
		bool asked = true;
		if constexpr (Fixes::Enabled) {
			// FIX SyncLogNoLocomotor: the executable asks the locomotor
			// through the COM pointer, raising E_POINTER without one; this
			// leaves the three words as the buffer held them.
			asked = unit->Locomotor != nullptr;
		} else if (unit->Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		if (asked) {
			record.TrackNumber = static_cast<short>(unit->Locomotor->Get_Track_Number()); // ILocomotion slot 47
			record.TrackIndex = static_cast<short>(unit->Locomotor->Get_Track_Index()); // slot 48
			record.SpeedAccum = unit->Locomotor->Get_Speed_Accum(); // slot 49
		}
		record.TypeIDEnd = '\0';
		std::strncpy(record.TypeID, unit->Type->ID, sizeof(record.TypeID));
		LogTarget(unit->Destination, record.DestinationID, record.DestinationKind, record.DestinationKindEnd);
		LogTarget(unit->Target, record.TargetID, record.TargetKind, record.TargetKindEnd);
		++techno;
		++logged;
	}

	// Aircraft.
	frame.AircraftCount = AircraftClass::Array.Count;
	for (int i = 0; i < AircraftClass::Array.Count; ++i) {
		AircraftClass const * const plane = AircraftClass::Array.Items[i]; // 0xA8E394
		SyncLogTechno & record = *techno;
		LogPlace(record, *plane);
		record.Mission = static_cast<unsigned char>(plane->GetCurrentMission());
		record.TypeIndex = plane->Type->ArrayIndex; // +0x6C4, +0xDF8
		record.Speed = SpeedByte(*plane);
		record.TypeIDEnd = '\0';
		record.House = static_cast<unsigned char>(plane->Owner->ArrayIndex);
		std::strncpy(record.TypeID, plane->Type->ID, sizeof(record.TypeID));
		LogTarget(plane->Destination, record.DestinationID, record.DestinationKind, record.DestinationKindEnd);
		LogTarget(plane->Target, record.TargetID, record.TargetKind, record.TargetKindEnd);
		++techno;
		++logged;
	}

	// Buildings: no destination.
	frame.BuildingCount = BuildingClass::Array.Count;
	for (int i = 0; i < BuildingClass::Array.Count; ++i) {
		BuildingClass const * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
		SyncLogTechno & record = *techno;
		LogPlace(record, *building);
		record.Mission = static_cast<unsigned char>(building->GetCurrentMission());
		record.TypeIndex = building->Type->ArrayIndex; // +0x520, +0xDF8
		record.DestinationID = 0;
		record.House = static_cast<unsigned char>(building->Owner->ArrayIndex);
		record.DestinationKind[0] = '\0';
		record.TypeIDEnd = '\0';
		std::strncpy(record.TypeID, building->Type->ID, sizeof(record.TypeID));
		LogTarget(building->Target, record.TargetID, record.TargetKind, record.TargetKindEnd);
		++techno;
		++logged;
	}
	frame.TechnoCount = logged;

	// The display layers' objects, then the logic list's.
	SyncLogObject * object = reinterpret_cast<SyncLogObject *>(techno);
	for (int layer = 0; layer < 5; ++layer) {
		frame.Layers[layer] = object;
		frame.LayerCounts[layer] = LogObjects(LayerArray[layer], object);
	}
	frame.Logic = object;
	frame.LogicCount = LogObjects(LogicClass::Instance, object);
}

namespace {

// The step ComputeFrameCRC repeats inline (shr 31, lea [carry + crc * 2],
// add): Game::Add_CRC's (0x64DE80) on EventClass::CurrentFrameCRC.
void Add_To_CRC(unsigned term)
{
	Game::Add_CRC(&EventClass::CurrentFrameCRC, static_cast<int>(term)); // 0xAC51FC
}

// A display layer's or the logic list's objects into the CRC: the place
// plus the kind (asked a second time), animations whose Fetch_ID is -2
// skipped. The count is read anew each round.
void Add_Objects_To_CRC(DynamicVectorClass<ObjectClass *> const & list)
{
	for (int i = 0; i < list.Count; ++i) {
		ObjectClass const * const object = list.Items[i];
		if (object->WhatAmI() == AbstractType::Anim && object->Fetch_ID() == -2) { // slot 11; IRTTITypeInfo slot 4
			continue;
		}
		unsigned const place = static_cast<unsigned>(PackCoords(object->Location)); // +0x9C
		Add_To_CRC(place + static_cast<unsigned>(object->WhatAmI()));
	}
}

} // namespace

// gamemd 0x64DAB0 Game::ComputeFrameCRC()
void Game::ComputeFrameCRC()
{
	EventClass::CurrentFrameCRC = 0; // 0xAC51FC

	for (int i = 0; i < InfantryClass::Array.Count; ++i) { // 0xA83DF8
		InfantryClass const * const soldier = InfantryClass::Array.Items[i]; // 0xA83DEC
		unsigned const place = static_cast<unsigned>(PackCoords(soldier->Location)); // +0x9C
		Add_To_CRC(place + FacingByte(soldier->PrimaryFacing.Current())); // +0x388; 0x4C93D0
	}
	for (int i = 0; i < UnitClass::Array.Count; ++i) { // 0x8B4118
		UnitClass const * const unit = UnitClass::Array.Items[i]; // 0x8B410C
		unsigned const place = static_cast<unsigned>(PackCoords(unit->Location));
		unsigned const body = FacingByte(unit->PrimaryFacing.Current());     // +0x388
		unsigned const turret = FacingByte(unit->SecondaryFacing.Current()); // +0x3A0
		Add_To_CRC(place + body + turret);
	}
	for (int i = 0; i < BuildingClass::Array.Count; ++i) { // 0xA8EB50
		BuildingClass const * const building = BuildingClass::Array.Items[i]; // 0xA8EB44
		unsigned const place = static_cast<unsigned>(PackCoords(building->Location));
		Add_To_CRC(place + FacingByte(building->PrimaryFacing.Current()));
	}
	// HouseClass::Array (0xA80228) as its two words; the count is read once
	// here (a down-counter).
	int const houses = HouseClass::ArrayCount; // 0xA80238
	for (int i = 0; i < houses; ++i) {
		Add_To_CRC(static_cast<unsigned char>(HouseClass::ArrayItems[i]->MapIsClear)); // 0xA8022C; +0x241
	}
	for (int layer = 0; layer < 5; ++layer) { // 0x8A0360, 0x18 bytes each
		Add_Objects_To_CRC(LayerArray[layer]);
	}
	Add_Objects_To_CRC(LogicClass::Instance); // 0x87F778
	Add_To_CRC(static_cast<unsigned>(ScenarioClass::Instance->Random.Random())); // 0xA8B230 +0x218; 0x65C780

	LogFrameCRC(Unsorted::CurrentFrame % 256); // 0xA8ED84; 0x650A90
}
