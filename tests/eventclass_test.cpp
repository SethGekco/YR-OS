// VERIFIES 0x4C66C0, VERIFIES 0x4C65A0, VERIFIES 0x4C65E0, VERIFIES 0x4C6650,
// VERIFIES 0x4C6780, VERIFIES 0x4C6800, VERIFIES 0x4C6860, VERIFIES 0x4C68E0,
// VERIFIES 0x4C6970, VERIFIES 0x4C69E0, VERIFIES 0x4C6A60, VERIFIES 0x4C6AE0,
// VERIFIES 0x4C6B60 and VERIFIES 0x4C6BE0 (the EventClass constructors).
// Expected bytes worked out by hand from each constructor's stores; the
// layout is checked through the raw buffer as well as the named members.
#include "event/eventclass.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "target/targetclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class Thing : public AbstractClass
{
public:
	explicit Thing(int id) { UniqueID = id; }
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

// The raw bytes of an event from `offset`, as a little-endian word.
unsigned Word(EventClass const & event, int offset)
{
	unsigned char bytes[4];
	std::memcpy(bytes, reinterpret_cast<char const *>(&event) + offset, 4);
	return bytes[0] | (bytes[1] << 8) | (bytes[2] << 16) | (static_cast<unsigned>(bytes[3]) << 24);
}

unsigned char Byte(EventClass const & event, int offset)
{
	return static_cast<unsigned char>(reinterpret_cast<char const *>(&event)[offset]);
}

bool Header(EventClass const & event, EventType type, int house, unsigned frame)
{
	return event.Type == type && event.HouseIndex == house && event.Frame == frame
		&& Byte(event, 0) == static_cast<unsigned char>(type) && Byte(event, 2) == static_cast<unsigned char>(house)
		&& Word(event, 3) == frame;
}

} // namespace

int main()
{
	Unsorted::CurrentFrame = 0x12345;
	unsigned const frame = 0x12345;

	Thing unit(77);
	Thing building(1234);
	CellClass cell;
	cell.MapCoords = CellStruct{12, 34};
	TargetClass const unitTarget(&unit);
	TargetClass const buildingTarget(&building);
	TargetClass const cellTarget(&cell);
	TargetClass const none(nullptr);
	Check("a cell target is X + 1000 Y of kind Cell", cellTarget.m_ID == 34012 && cellTarget.m_RTTI == 11);

	Check("names table", std::strcmp(EventClass::EventNames[0], "EMPTY") == 0
		&& std::strcmp(EventClass::EventNames[0x2E], "ABANDON_ALL") == 0
		&& std::strcmp(EventClass::EventNames[static_cast<int>(EventType::MegaMissionF)], "MEGAMISSION_F") == 0);

	// Type only
	{
		EventClass event(3, EventType::Destruct);
		Check("type only", Header(event, EventType::Destruct, 3, frame));
	}
	// A negative house makes an Empty event for house -1
	{
		EventClass event(-1, EventType::Destruct);
		Check("negative house: empty for -1", Header(event, EventType::Empty, -1, frame) && Byte(event, 2) == 0xFF);
		EventClass place(-5, EventType::Place, AbstractType::BuildingType, 4, 1, CellStruct{1, 2});
		Check("negative house on a data event", Header(place, EventType::Empty, -1, frame));
	}
	// Special
	{
		EventClass event(2, 0x55AA);
		Check("special flags", Header(event, EventType::Special, 2, frame) && event.Special.SpecialFlags == 0x55AA
			&& Word(event, 7) == 0x55AA);
	}
	// Target
	{
		EventClass event(1, EventType::Sell, 0x01020304, 0x1FF);
		Check("target id and kind byte", Header(event, EventType::Sell, 1, frame) && event.Target.Whom.ID == 0x01020304
			&& event.Target.Whom.RTTI == 0xFF && Word(event, 7) == 0x01020304 && Byte(event, 0xB) == 0xFF);
	}
	// SellCell
	{
		EventClass event(0, EventType::SellCell, CellStruct{-3, 7});
		Check("sell cell", Header(event, EventType::SellCell, 0, frame) && event.SellCell.Location.X == -3
			&& event.SellCell.Location.Y == 7 && Word(event, 7) == 0x0007FFFDu);
	}
	// Archive
	{
		EventClass event(4, EventType::Archive, buildingTarget, cellTarget);
		Check("archive two targets", Header(event, EventType::Archive, 4, frame)
			&& event.Archive.Whom1.ID == 1234 && event.Archive.Whom1.RTTI == 52
			&& event.Archive.Whom2.ID == 34012 && event.Archive.Whom2.RTTI == 11
			&& Word(event, 7) == 1234 && Byte(event, 0xB) == 52 && Word(event, 0xC) == 34012 && Byte(event, 0x10) == 11);
	}
	// Animation
	{
		EventClass event(5, 17, 2, Point2D{640, -480});
		Check("animation", Header(event, EventType::Animation, 5, frame) && event.Animation.AnimID == 17
			&& event.Animation.HouseID == 2 && event.Animation.Location.X == 640 && event.Animation.Location.Y == -480
			&& Word(event, 7) == 17 && Word(event, 0xB) == 2 && Word(event, 0xF) == 640 && Word(event, 0x13) == 0xFFFFFE20u);
	}
	// MegaMission
	{
		EventClass event(6, unitTarget, 0x1F, buildingTarget, cellTarget, none);
		event.MegaMission._gap_ = 0x5A; // not written by the constructor
		Check("mega mission", Header(event, EventType::MegaMission, 6, frame)
			&& event.MegaMission.Whom.ID == 77 && event.MegaMission.Whom.RTTI == 52 && event.MegaMission.Mission == 0x1F
			&& event.MegaMission.Target.ID == 1234 && event.MegaMission.Destination.ID == 34012
			&& event.MegaMission.Destination.RTTI == 11 && event.MegaMission.Follow.ID == 0 && event.MegaMission.Follow.RTTI == 0
			&& !event.MegaMission.IsPlanningEvent
			&& Word(event, 7) == 77 && Byte(event, 0xB) == 52 && Byte(event, 0xC) == 0x1F && Byte(event, 0xD) == 0x5A
			&& Word(event, 0xE) == 1234 && Byte(event, 0x12) == 52 && Word(event, 0x13) == 34012 && Byte(event, 0x17) == 11
			&& Word(event, 0x18) == 0 && Byte(event, 0x1C) == 0 && Byte(event, 0x1D) == 0);
	}
	// MegaMission_F
	{
		EventClass event(7, unitTarget, 9, cellTarget, buildingTarget, 3, 250);
		Check("mega mission f", Header(event, EventType::MegaMissionF, 7, frame)
			&& event.MegaMissionF.Whom.ID == 77 && event.MegaMissionF.Mission == 9
			&& event.MegaMissionF.Target.ID == 34012 && event.MegaMissionF.Target.RTTI == 11
			&& event.MegaMissionF.Destination.ID == 1234 && event.MegaMissionF.Destination.RTTI == 52
			&& event.MegaMissionF.Speed == 3 && event.MegaMissionF.MaxSpeed == 250
			&& Byte(event, 0xC) == 9 && Word(event, 0xD) == 34012 && Byte(event, 0x11) == 11
			&& Word(event, 0x12) == 1234 && Byte(event, 0x16) == 52 && Word(event, 0x17) == 3 && Word(event, 0x1B) == 250);
	}
	// Produce
	{
		EventClass event(1, EventType::Produce, 6, 42, 1);
		Check("produce", Header(event, EventType::Produce, 1, frame) && event.Produce.RTTIType == 6
			&& event.Produce.HeapID == 42 && event.Produce.IsNaval == 1
			&& Word(event, 7) == 6 && Word(event, 0xB) == 42 && Word(event, 0xF) == 1);
	}
	// Place without a heap id (YRpp Unknown_LongLong)
	{
		EventClass event(2, EventType::Place, AbstractType::Building, CellStruct{5, 6});
		Check("place without heap id", Header(event, EventType::Place, 2, frame) && event.Place.RTTIType == 6
			&& event.Place.HeapID == -1 && event.Place.IsNaval == 0 && event.Place.Location.X == 5 && event.Place.Location.Y == 6
			&& Word(event, 0xB) == 0xFFFFFFFFu && Word(event, 0xF) == 0 && Word(event, 0x13) == 0x00060005u);
	}
	// Place without the naval flag (YRpp Unknown_Tuple)
	{
		EventClass event(2, EventType::Place, AbstractType::Unit, 9, CellStruct{-1, 1});
		Check("place without naval flag", Header(event, EventType::Place, 2, frame) && event.Place.RTTIType == 1
			&& event.Place.HeapID == 9 && event.Place.IsNaval == 0 && event.Place.Location.X == -1 && event.Place.Location.Y == 1
			&& Word(event, 0x13) == 0x0001FFFFu);
	}
	// Place
	{
		EventClass event(3, EventType::Place, AbstractType::BuildingType, 12, 1, CellStruct{100, 200});
		Check("place", Header(event, EventType::Place, 3, frame) && event.Place.RTTIType == 7 && event.Place.HeapID == 12
			&& event.Place.IsNaval == 1 && event.Place.Location.X == 100 && event.Place.Location.Y == 200
			&& Word(event, 7) == 7 && Word(event, 0xB) == 12 && Word(event, 0xF) == 1 && Word(event, 0x13) == 0x00C80064u);
	}
	// SpecialPlace
	{
		EventClass event(0, EventType::SpecialPlace, 3, CellStruct{8, 9});
		Check("special place", Header(event, EventType::SpecialPlace, 0, frame) && event.SpecialPlace.ID == 3
			&& event.SpecialPlace.Location.X == 8 && event.SpecialPlace.Location.Y == 9
			&& Word(event, 7) == 3 && Word(event, 0xB) == 0x00090008u);
	}
	// Type and id
	{
		EventClass event(1, EventType::Abandon, AbstractType::Infantry, 31);
		Check("type and id", Header(event, EventType::Abandon, 1, frame) && event.Produce.RTTIType == 15
			&& event.Produce.HeapID == 31 && Word(event, 7) == 15 && Word(event, 0xB) == 31);
	}
	// The house index is stored as a byte
	{
		EventClass event(0x1FE, EventType::Exit);
		Check("house index truncated to a byte", event.HouseIndex == -2 && Byte(event, 2) == 0xFE);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
