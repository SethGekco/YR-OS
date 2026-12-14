#include "building/buildingclass.h"

#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

// BuildingClass slots converted in wave 14b (lower range), second part.

namespace {

// The 16-bit direction of an angle in radians: less a quarter turn
// (0x7E2820), times -32768 / pi (0x7E2818), truncated (0x7C5F00), the low
// word kept.
unsigned short DirectionOf(double radians)
{
	double const quarterTurn = 0x1.921fb54442d18p+0;     // 0x7E2820
	double const unitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(radians, quarterTurn),
		unitsPerRadian)));
}

// Frames from minutes of 900 frames (0x7E27F8), truncated.
int Frames(double minutes)
{
	return FPU::Ftol(FPU::Chop_Multiply(minutes, 900.0));
}

// The mission's next delay: the mission control's Rate in frames plus 0
// to 2 from the scenario's random numbers (0xA8B230, +0x218).
int NextDelay(BuildingClass const & building)
{
	int const frames = Frames(building.GetMissionControl()->Rate); // 0x5B3A00; +0x10
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + frames; // 0x65C7E0
}

// The gate's countdown restarted: GateCloseDelay in frames. Quirk: the
// executable also stores an uninitialized stack word into the timer's
// clock word (+0x608), which nothing reads; it is left as it was.
void RestartGateTimer(BuildingClass & building)
{
	int const frames = Frames(building.Type->GateCloseDelay); // +0xE28
	building.GateTimer.StartTime = Unsorted::CurrentFrame; // +0x604; 0xA8ED84
	building.GateTimer.TimeLeft = frames;                  // +0x60C
	building.GateTimerRate = frames;                       // +0x610
}

} // namespace

// gamemd 0x447B20 BuildingClass::GetDockCoords(CoordStruct *, TechnoClass *) const (?)
CoordStruct * BuildingClass::GetDockCoords(CoordStruct * result, TechnoClass * docker) const
{
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->Weeder) { // +0x16BC
		CellStruct buffer;
		CellStruct const * const cell = GetMapCoords(&buffer); // slot 110
		// Each coordinate kept as a short before it is scaled.
		short const x = static_cast<short>(cell->X + 2);
		short const y = static_cast<short>(cell->Y + 1);
		*result = CoordStruct{x * 256 + 128, y * 256 + 128, Location.Z}; // +0xA4
		return result;
	}
	CoordStruct buffer;
	if (type->Refinery) { // +0x16BB
		CoordStruct const * const dock = ObjectClass::GetDockCoords(&buffer, docker); // 0x5F6C80
		*result = CoordStruct{dock->X + 128, dock->Y, dock->Z};
		return result;
	}
	if (type->Bunker && docker != nullptr) { // +0x16AB
		CoordStruct dockerBuffer;
		CoordStruct const * const from = docker->GetCoords(&dockerBuffer); // slot 18
		CoordStruct const * const centre = GetCoords(&buffer);
		// Integer differences, exact as doubles (fild, fisub).
		double const y = static_cast<double>(centre->Y) - static_cast<double>(from->Y);
		double const x = static_cast<double>(from->X) - static_cast<double>(centre->X);
		unsigned const raw = DirectionOf(Math::atan2(y, x)); // 0x4CAE30
		unsigned const step = (((raw >> 7) + 1) >> 1) & 0xFF;
		// The corner: one GetCoords more (slot 18).
		CoordStruct cornerBuffer;
		CoordStruct const * const at = GetCoords(&cornerBuffer);
		int dx;
		int dy;
		if (step < 0x40) {
			dx = 128;
			dy = -128;
		} else if (step < 0x80) {
			dx = 128;
			dy = 128;
		} else if (step < 0xC0) {
			dx = -128;
			dy = 128;
		} else {
			dx = -128;
			dy = -128;
		}
		*result = CoordStruct{at->X + dx, at->Y + dy, at->Z};
		return result;
	}
	if (!type->Helipad && !type->UnitRepair) { // +0x16CB, +0x16A9
		*result = *ObjectClass::GetDockCoords(&buffer, docker);
		return result;
	}
	CoordStruct const * offset = nullptr;
	if (type->NumberOfDocks == 1) { // +0x1780
		offset = &type->DockingOffsets.Items[0]; // +0x1788
	} else if (type->NumberOfDocks != 0) {
		int const link = FindLinkIndex(docker); // 0x65AD90
		if (link >= 0 && link < Type->NumberOfDocks) {
			offset = &Type->DockingOffsets.Items[link];
		}
	}
	CoordStruct const * const centre = GetCoords(&buffer); // slot 18
	if (offset == nullptr) {
		*result = *centre;
	} else {
		*result = CoordStruct{offset->X + centre->X, offset->Y + centre->Y, offset->Z + centre->Z};
	}
	return result;
}

// gamemd 0x44E440 BuildingClass::Mission_Open()
int BuildingClass::Mission_Open()
{
	BuildingTypeClass const * const type = Type; // +0x520
	if (!type->Gate) { // +0x16B7
		QueueMission(Mission::Guard, false); // slot 122
		return 1;
	}
	TransitionTimer & door = UnloadTimer; // +0x350
	switch (MissionStatus) { // +0xBC
	case 0:
		if (door.AreStates01()) { // 0x4A51B0
			// Already open: count down to closing.
			MissionStatus = 2;
			RestartGateTimer(*this);
			break;
		}
		if (!door.AreStates11()) { // 0x4A5110
			if (door.AreStates10()) { // 0x4A5130
				door.Update(); // 0x4A5290: closing turns round
			} else {
				door.StartTimer11(type->DeployTime); // 0x4A51F0; +0x3C8
				CoordStruct const at = Location; // +0x9C
				if constexpr (Library::Points) {
					// LIBRARY Gamma4 GateDownSound= (Ares 0.4).
					VocClass::PlayAt(Library::Gamma4::Gate_Sound(type, true, RulesClass::Instance->GateDown), at);
				} else {
					VocClass::PlayAt(RulesClass::Instance->GateDown, at); // 0x7509E0; 0x8871E0, +0x408
				}
				RectangleStruct buffer;
				TacticalClass::Instance->RegisterDirtyArea(*GetRenderDimensions(&buffer), false); // slot 75; 0x6D2790
			}
		}
		MissionStatus = 1;
		RestartGateTimer(*this);
		return 0;
	case 1:
		if (door.AreStates01()) {
			MissionStatus = 2;
		}
		[[fallthrough]];
	case 4:
		if (door.AreStates00()) { // 0x4A51D0: shut
			EnterIdleMode(false, true); // slot 289
			MissionStatus = 5;
			NeedsRedraw = true; // +0x80
		}
		if (door.AreStates11() || door.AreStates10() || door.AreStates01()) {
			// fimul: the fraction done times GateStages.
			int const stage = FPU::Ftol(FPU::Chop_Multiply(door.PercentageDone(),
				static_cast<double>(type->GateStages))); // 0x4A52F0; +0x16F8
			if (stage != GateStage) { // +0x703, signed
				GateStage = static_cast<signed char>(stage);
				NeedsRedraw = true;
			}
		}
		return 0;
	case 2:
		if (HasOthersOnFoundation()) { // 0x44E3A0
			RestartGateTimer(*this);
			break;
		}
		if (GateTimerRate != 0) { // +0x610
			// The countdown's time left, inlined.
			int left = GateTimer.TimeLeft;
			if (GateTimer.StartTime != -1) {
				int const elapsed = Unsorted::CurrentFrame - GateTimer.StartTime;
				left = elapsed < left ? left - elapsed : 0;
			}
			// fild, fidiv: the share of the delay gone, compared with 1.0
			// (0x7E1718).
			if (FPU::Chop_Divide(static_cast<double>(GateTimerRate - left), static_cast<double>(GateTimerRate))
				!= 1.0) {
				break;
			}
		}
		MissionStatus = 3;
		break;
	case 3: {
		door.StartTimer10(type->DeployTime); // 0x4A5240
		MissionStatus = 4;
		CoordStruct const at = Location;
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 GateUpSound= (Ares 0.4).
			VocClass::PlayAt(Library::Gamma4::Gate_Sound(type, false, RulesClass::Instance->GateUp), at);
		} else {
			VocClass::PlayAt(RulesClass::Instance->GateUp, at); // +0x404
		}
		return 0;
	}
	default:
		break;
	}
	return NextDelay(*this);
}
