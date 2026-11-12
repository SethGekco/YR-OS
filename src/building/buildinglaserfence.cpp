#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"

namespace {

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (the sign-corrected shift the executable inlines).
CellStruct CellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// Which way a fence section runs: its facing in quarter turns (rounded
// from sixteenths of a half turn), 0..3.
unsigned AxisOf(BuildingClass const * building)
{
	return (((static_cast<unsigned>(building->PrimaryFacing.Current().Raw) >> 12) + 1) >> 1) & 3; // +0x388
}

// Whether a post can hold a fence up: working, with its extras switched
// on, and neither being sold nor built (the mission is asked twice).
bool HoldsFence(BuildingClass const * post)
{
	return post->IsPowerOnline() // slot 212
		&& post->StuffEnabled     // +0x6EA
		&& post->GetCurrentMission() != Mission::Selling // slot 97
		&& post->GetCurrentMission() != Mission::Construction;
}

} // namespace

// gamemd 0x452BB0 BuildingClass::FindLaserFencePost(int, bool, int) (?)
// (Ghidra's FUN_00452BB0. Named by behavior; from the disassembly.)
BuildingClass * BuildingClass::FindLaserFencePost(int direction, bool throughFence, int range) const
{
	// A negative range means the post's own reach: the type's GuardRange
	// in cells, at least one; one cell for anything but a post.
	if (range < 0) {
		range = 1;
		if (Type->LaserFencePost) { // +0x16BE
			range = Type->GuardRange >> 8; // +0x5B8
			if (range <= 1) {
				range = 1;
			}
		}
	}
	CoordStruct centre;
	CellStruct cell = CellUnder(*GetCoords(&centre)); // slot 18
	BuildingClass * found = nullptr;
	CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
	for (int i = 0; i < range; ++i) {
		cell.X = static_cast<short>(cell.X + step.X);
		cell.Y = static_cast<short>(cell.Y + step.Y);
		BuildingClass * const building = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(cell)->GetBuilding());
		if (building == nullptr) {
			continue;
		}
		if (building->Type->LaserFencePost && building->GetOwningHouse() == GetOwningHouse()) { // slot 14
			found = building;
		}
		// The walk goes on only over the owner's own fence sections that
		// run along `direction`; anything else ends it.
		if (!throughFence) {
			return found;
		}
		if (!building->Type->LaserFence) { // +0x16BF
			return found;
		}
		if (building->GetOwningHouse() != GetOwningHouse()) {
			return found;
		}
		if (AxisOf(building) != (static_cast<unsigned>(direction) & 3)) {
			return found;
		}
	}
	return found;
}

// gamemd 0x4533A0 BuildingClass::CreateEndPost(bool)
void BuildingClass::CreateEndPost(bool force)
{
	if (!Type->LaserFencePost || !IsAlive || InLimbo) { // +0x16BE; +0x90; +0x81
		return;
	}
	int range = Type->GuardRange >> 8; // +0x5B8
	if (range < 2) {
		range = 1;
	}
	bool const online = HoldsFence(this);
	// North, east, south and west in turn.
	for (int direction = 0; direction < 8; direction += 2) {
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		CoordStruct centre;
		CellStruct cell = CellUnder(*GetCoords(&centre)); // slot 18
		cell.X = static_cast<short>(cell.X + step.X);
		cell.Y = static_cast<short>(cell.Y + step.Y);
		BuildingClass * section = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(cell)->GetBuilding());
		unsigned const axis = static_cast<unsigned>(direction) & 3;
		if (section == nullptr || !section->Type->LaserFence // +0x16BF
			|| section->GetOwningHouse() != GetOwningHouse() || AxisOf(section) != axis) {
			continue;
		}
		BuildingClass * const first = section;
		BuildingClass * last = section;
		// Unless forced, only a fence in the other state is touched:
		// frames 8 and up are the dark sections, 0 to 7 the lit ones.
		if (!force) {
			if (online) {
				if (static_cast<int>(section->LaserFenceFrame) <= 7) { // +0x618, signed
					continue;
				}
			} else if (static_cast<int>(section->LaserFenceFrame) >= 8) {
				continue;
			}
		}
		BuildingClass * other = nullptr;
		if (online) {
			other = FindLaserFencePost(direction, true, -1);
		}
		// Dark sections: frame 12 along one axis, 8 along the other.
		int frameFirst = 12;
		int frameMiddle = 12;
		int frameLast = 12;
		if (axis == 2) {
			frameFirst = 8;
			frameMiddle = 8;
			frameLast = 8;
		}
		bool lit = false;
		if (online && other != nullptr && HoldsFence(other)) {
			lit = true;
			switch (direction) {
			case 0:
				frameFirst = 5;
				frameMiddle = 4;
				frameLast = 6;
				break;
			case 2:
				frameFirst = 1;
				frameMiddle = 0;
				frameLast = 2;
				break;
			case 4:
				frameFirst = 6;
				frameMiddle = 4;
				frameLast = 5;
				break;
			case 6:
				frameFirst = 2;
				frameMiddle = 0;
				frameLast = 1;
				break;
			}
		}
		for (int count = 0; count < range && section->Type->LaserFence; ) {
			if (section->GetOwningHouse() != GetOwningHouse() || AxisOf(section) != axis) {
				break;
			}
			section->LaserFenceFrame = static_cast<unsigned>(section == first ? frameFirst : frameMiddle);
			section->NeedsRedraw = true; // +0x80
			last = section;
			if (lit) {
				// A fence that lights up kills what stands in it: every
				// unit, aircraft and infantry on the cell takes its own
				// health as damage from the section (the next object is
				// read before the blow).
				ObjectClass * object = MapClass::Instance.GetCellAt(cell)->FirstObject; // +0xE4
				while (object != nullptr) {
					AbstractType const kind = object->WhatAmI(); // slot 11
					ObjectClass * const next = object->NextObject; // +0x30
					if ((kind == AbstractType::Unit || kind == AbstractType::Aircraft || kind == AbstractType::Infantry)
						&& object->Health > 0) { // +0x6C
						object->ReceiveDamage(&object->Health, 0, RulesClass::Instance->C4Warhead, section, true, true, nullptr); // slot 91; +0xFA8
					}
					object = next;
				}
			}
			++count;
			cell.X = static_cast<short>(cell.X + step.X);
			cell.Y = static_cast<short>(cell.Y + step.Y);
			section = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(cell)->GetBuilding());
			if (section == nullptr) {
				break;
			}
		}
		if (lit && last != nullptr) {
			// The last section of a lit fence takes its end frame; a fence
			// of one section the frame that is both ends.
			if (first == last) {
				last->LaserFenceFrame = axis == 2 ? 3u : 7u;
			} else {
				last->LaserFenceFrame = static_cast<unsigned>(frameLast);
			}
			last->NeedsRedraw = true;
		}
	}
}

// gamemd 0x453060 BuildingClass::RemoveLaserFence(int, bool) (?)
// (Ghidra's FUN_00453060. Named by behavior; from the disassembly.)
void BuildingClass::RemoveLaserFence(int direction, bool explode)
{
	if (!Type->LaserFencePost) { // +0x16BE
		return;
	}
	int range = Type->GuardRange >> 8; // +0x5B8
	if (range < 2) {
		range = 1;
	}
	unsigned const axis = static_cast<unsigned>(direction) & 3;
	CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
	CoordStruct centre;
	CellStruct cell = CellUnder(*GetCoords(&centre)); // slot 18
	for (int i = 0; i < range; ++i) {
		cell.X = static_cast<short>(cell.X + step.X);
		cell.Y = static_cast<short>(cell.Y + step.Y);
		BuildingClass * const section = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(cell)->GetBuilding());
		if (section == nullptr) {
			continue;
		}
		// The owner's own sections along `direction` only; anything else
		// ends the walk.
		if (!section->Type->LaserFence // +0x16BF
			|| section->GetOwningHouse() != GetOwningHouse() // slot 14
			|| AxisOf(section) != axis) {
			return;
		}
		if (explode) {
			// The section goes up: the flash of [CombatDamage] C4Warhead
			// for its own health at its position, then that much damage.
			WarheadTypeClass * const warhead = RulesClass::Instance->C4Warhead; // +0xFA8
			int const health = section->Health; // +0x6C
			CoordStruct where;
			section->GetCoords(&where); // slot 18
			MapClass::FlashbangWarheadAt(health, warhead, where, false, 0);
			section->ReceiveDamage(&section->Health, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91
		} else {
			section->UnInit(); // slot 62
		}
	}
}

// gamemd 0x452A40 BuildingClass::RemoveLaserFences(int) (?)
// (Ghidra's FUN_00452a40. Named by behavior; from the disassembly.)
void BuildingClass::RemoveLaserFences(int mode)
{
	if (Unsorted::ScenarioInit != 0 || !Type->LaserFencePost) { // 0xA8E7AC; +0x16BE
		return;
	}
	bool const explode = mode == 1;
	static unsigned const Bits[4] = {1, 2, 4, 8}; // 0x818CA0, one per direction
	CoordStruct centre;
	CellStruct const cell = CellUnder(*GetCoords(&centre)); // slot 18
	int direction = 0;
	for (unsigned const bit : Bits) {
		// Only the neighbouring cell is looked at, for a section of the
		// owner's (compared by house index, slot 14) lying this way.
		CellStruct const & step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		CellStruct const next{static_cast<short>(cell.X + step.X), static_cast<short>(cell.Y + step.Y)};
		BuildingClass * const section = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(next)->GetBuilding());
		if (section != nullptr && section->Type->LaserFence // +0x16BF
			&& section->GetOwningHouseIndex() == GetOwningHouseIndex()
			&& AxisOf(section) == (static_cast<unsigned>(direction) & 3)) {
			LaserFenceFrame |= bit; // +0x618
			RemoveLaserFence(direction, explode);
		}
		direction = (direction + 2) & 7;
	}
}

// gamemd 0x453240 BuildingClass::RemoveLaserFenceAt(CellStruct const *) (?)
// (Ghidra's FUN_00453240: the cell in ECX, no object. Named by behavior;
// from the disassembly.)
void BuildingClass::RemoveLaserFenceAt(CellStruct const * cell)
{
	BuildingClass * const section = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(*cell)->GetBuilding());
	if (section == nullptr || !section->Type->LaserFence) { // +0x16BF
		return;
	}
	// Along the section's own facing (north or east) to the post at that
	// end; the post then takes down the fence back toward this cell. A
	// fence that ends in nothing, or in something that is neither post
	// nor fence, loses only this section.
	unsigned const axis = AxisOf(section);
	CellStruct const & step = Unsorted::AdjacentCell[axis & 7]; // 0x89F688
	CellStruct previous = *cell;
	CellStruct next{static_cast<short>(previous.X + step.X), static_cast<short>(previous.Y + step.Y)};
	BuildingClass * found = nullptr;
	// (The loop's own end test, the next cell being the cell before it,
	// only holds for a step of nothing.)
	while (next.X != previous.X || next.Y != previous.Y) {
		found = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(next)->GetBuilding());
		if (found == nullptr) {
			break;
		}
		if (found->Type->LaserFencePost) { // +0x16BE
			found->RemoveLaserFence(static_cast<int>(axis | 4), false);
			return;
		}
		if (!found->Type->LaserFence) {
			found = nullptr;
			break;
		}
		previous = next;
		next.X = static_cast<short>(next.X + step.X);
		next.Y = static_cast<short>(next.Y + step.Y);
	}
	if (found != nullptr) {
		return;
	}
	section->UnInit(); // slot 62
}
