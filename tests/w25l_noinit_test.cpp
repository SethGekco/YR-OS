// The no-init constructors of 0x401000..0x4FFFFF (wave 25b, lower range):
// what each does to an object its C++ constructor made. Over AbstractClass
// alone they change nothing a field holds (the vtable words have no
// counterpart); the type classes run their bases' no-init work; the capture
// manager and the fogged object make their list an empty one without
// freeing what it held; the cell clears its light converter and
// passability. Expected values by hand from the disassembly. The objects
// are `*new` and never deleted (type destructors need the rules, objects
// leave their arrays).
// VERIFIES 0x41C9F0
// VERIFIES 0x41D490
// VERIFIES 0x420C50
// VERIFIES 0x427850
// VERIFIES 0x4386F0
// VERIFIES 0x46BDE0
// VERIFIES 0x471950
// VERIFIES 0x47B360
// VERIFIES 0x4A7AD0
// VERIFIES 0x4C53B0
// VERIFIES 0x4D0860
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "alphashape/alphashapeclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "bullettype/bullettypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "disklaser/disklaserclass.h"
#include "empulse/empulseclass.h"
#include "foggedobject/foggedobjectclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestTypes()
{
	AircraftTypeClass & aircraft = *new AircraftTypeClass;
	aircraft.Carryall = true;
	aircraft.ArrayIndex = 7;
	aircraft.AircraftTypeClass::ConstructNoInit();
	Check("aircraft type: its words kept", aircraft.Carryall && aircraft.ArrayIndex == 7);

	AnimTypeClass & anim = *new AnimTypeClass;
	anim.MiddleFrameIndex = 9;
	anim.AnimTypeClass::ConstructNoInit();
	Check("anim type: its words kept", anim.MiddleFrameIndex == 9);

	BulletTypeClass & bullet = *new BulletTypeClass;
	bullet.Airburst = true;
	bullet.Floater = true;
	bullet.BulletTypeClass::ConstructNoInit();
	Check("bullet type: its words kept", bullet.Airburst && bullet.Floater);
}

void TestObjects()
{
	AirstrikeClass & strike = *new AirstrikeClass;
	strike.AirstrikeTeam = 3;
	strike.EliteAirstrikeTeam = 4;
	strike.ConstructNoInit();
	Check("airstrike: nothing changes", strike.AirstrikeTeam == 3 && strike.EliteAirstrikeTeam == 4);

	AlphaShapeClass & shape = *new AlphaShapeClass;
	shape.IsObjectGone = true;
	shape.ConstructNoInit();
	Check("alpha shape: nothing changes", shape.IsObjectGone);

	BombClass & bomb = *new BombClass;
	bomb.DeathBomb = 1;
	bomb.PlantingFrame = 12;
	bomb.ConstructNoInit();
	Check("bomb: nothing changes", bomb.DeathBomb == 1 && bomb.PlantingFrame == 12);

	DiskLaserClass & disk = *new DiskLaserClass;
	disk.Progress = 5;
	disk.Facing = 6;
	disk.ConstructNoInit();
	Check("disk laser: nothing changes", disk.Progress == 5 && disk.Facing == 6);

	EMPulseClass & pulse = *new EMPulseClass;
	pulse.Spread = 2;
	pulse.CreationTime = 40;
	pulse.ConstructNoInit();
	Check("EM pulse: nothing changes", pulse.Spread == 2 && pulse.CreationTime == 40);
}

void TestLists()
{
	CaptureManagerClass & manager = *new CaptureManagerClass;
	manager.MaxControlNodes = 3;
	ControlNode * nodes[2] = {};
	manager.ControlNodes.Items = nodes;
	manager.ControlNodes.Capacity = 2;
	manager.ControlNodes.Count = 1;
	manager.ControlNodes.CapacityIncrement = 4;
	manager.ConstructNoInit();
	Check("capture manager: an empty list, nothing freed", manager.ControlNodes.Items == nullptr
		&& manager.ControlNodes.Capacity == 0 && manager.ControlNodes.Count == 0
		&& manager.ControlNodes.IsInitialized && !manager.ControlNodes.IsAllocated
		&& manager.ControlNodes.CapacityIncrement == 10 && manager.MaxControlNodes == 3);

	FoggedObjectClass & fogged = *new FoggedObjectClass;
	fogged.DrawRecords.IsAllocated = true;
	fogged.DrawRecords.Count = 2;
	fogged.DrawRecords.Capacity = 5;
	fogged.DrawRecords.CapacityIncrement = 3;
	fogged.ConstructNoInit();
	Check("fogged object: an empty list", fogged.DrawRecords.Items == nullptr && fogged.DrawRecords.Capacity == 0
		&& fogged.DrawRecords.Count == 0 && fogged.DrawRecords.IsInitialized && !fogged.DrawRecords.IsAllocated
		&& fogged.DrawRecords.CapacityIncrement == 10);

	CellClass & cell = *new CellClass;
	cell.LightConvert = reinterpret_cast<LightConvertClass *>(&cell);
	cell.Passability = 6;
	cell.OverlayTypeIndex = 4;
	cell.ConstructNoInit();
	Check("cell: light converter and passability cleared", cell.LightConvert == nullptr && cell.Passability == 0
		&& cell.OverlayTypeIndex == 4);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestTypes();
	TestObjects();
	TestLists();
	if (failures == 0) {
		std::printf("w25l_noinit: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
