// InfantryClass::Scatter (slot 93, wave 20b, lower range), read in the
// disassembly of 0x51D0D0.
#include "infantry/infantryclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"

namespace {

// The zero position (this file's copy at 0xA8F200).
bool IsZero(CoordStruct const & coords)
{
	return coords.X == InitialValues::g_a8f200 && coords.Y == InitialValues::g_a8f204
		&& coords.Z == InitialValues::g_a8f208;
}

// The zero cell (this file's copy at 0xA8F1E0).
bool IsZeroCell(CellStruct const & cell)
{
	return cell.X == InitialValues::g_a8f1e0 && cell.Y == InitialValues::g_a8f1e2;
}

// A position's cell: each coordinate divided by 256 toward zero (cdq /
// and 0xFF / add / sar 8), cut to 16 bits.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The raw facing of an angle: (angle - pi / 2) (0x7E2820) times
// -65536 / (2 pi) (0x7E2818), each step chopped, cut by _ftol (0x7C5F00)
// and kept as a word.
unsigned RawFacing(double angle)
{
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	return static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
}

// The eighth of a raw facing: ((raw >> 12) + 1) >> 1, low three bits.
// (The original shifts the word with whatever stack bytes lie above it;
// the mask drops what they add.)
int EighthOf(unsigned raw)
{
	return static_cast<int>((((raw >> 12) + 1) >> 1) & 7);
}

} // namespace

// gamemd 0x51D0D0 InfantryClass::Scatter(CoordStruct const &, bool, bool)
void InfantryClass::Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination)
{
	// A deployed soldier undeploys when told with both flags; a human
	// player's stays deployed otherwise.
	if (IsInDeploySequence() && ignoreMission && ignoreDestination) { // +0x6C4: 27..30, inlined
		PlayAnim(Sequence::Undeploy, false, false); // slot 342
	} else if (Owner->IsControlledByHuman() && IsInDeploySequence()) { // +0x21C; 0x50B730
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullLocomotor, the executable raises E_POINTER
		// (0x7DC720) for a missing locomotor (+0x674); this soldier does
		// not scatter.
		if (Locomotor == nullptr) {
			return;
		}
	}
	// A soldier on the move does not ignore its mission.
	if (Locomotor->Is_Moving()) { // ILocomotion slot 4
		ignoreMission = false;
	}
	if (!GetMissionControl()->Scatter && !ignoreMission) { // 0x5B3A00; +0x09
		return;
	}
	if (!Type->Fraidycat && Target != nullptr && !ignoreMission) { // +0x6C0, +0xEBF; +0x2B4
		return;
	}
	// The sequence playing must be one that may be cut short (the index is
	// not checked against the 42 there are).
	if (SequenceAnim != Sequence::Nothing && SequenceAnim != Sequence::Undeploy
		&& !SequenceControls[static_cast<int>(SequenceAnim)].Interrupt) { // 0x7EAF7C
		return;
	}
	if (!ignoreMission) {
		if (!RulesClass::Instance->PlayerScatter && !HasAbility(3) && !ignoreDestination // +0x17ED; 0x70D0D0
			&& Owner->IsControlledByHuman() && Team == nullptr) { // +0x5D4
			return;
		}
		if (!Type->Fraidycat) {
			return;
		}
	}

	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	// The first way to try, give or take a random quarter turn
	// (RandomRanged(0, 4) - 2 eighths), drawn after the facing.
	int start;
	if (!IsZero(coords)) {
		// Away from `coords` (fild / fisub: exact differences).
		double const angle = Math::atan2(static_cast<double>(coords.Y) - static_cast<double>(Location.Y),
			static_cast<double>(Location.X) - static_cast<double>(coords.X)); // +0x9C; 0x4CAE30
		unsigned const raw = RawFacing(angle);
		start = random.RandomRanged(0, 4) + EighthOf(raw) - 2; // 0x65C7E0
	} else {
		// Away from the centre of its cell; the way it faces at the
		// centre. X is taken from the second of two GetCoords, Y from the
		// first.
		CoordStruct first;
		CoordStruct second;
		int const y = GetCoords(&first)->Y & 0xFF;  // slot 18
		int const x = GetCoords(&second)->X & 0xFF; // slot 18
		unsigned raw;
		if (x == 0x80 && y == 0x80) {
			raw = PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
		} else {
			// 128.0 (0x7E2808) less Y, X less 128.0: exact.
			raw = RawFacing(Math::atan2(128.0 - static_cast<double>(y), static_cast<double>(x) - 128.0));
		}
		start = EighthOf(raw) + random.RandomRanged(0, 4) - 2;

		// The nearest free cell around where it is going, for its speed
		// type, on its bridge level: that is the destination, and the
		// locomotor is processed at once.
		CoordStruct going;
		CellStruct const from = CellOf(*GetDestination(&going, nullptr)); // slot 19
		CellStruct const anyCell{0, 0};
		CellStruct place;
		MapClass::Instance.NearByLocation(place, from, Type->SpeedType, -1, static_cast<MovementZone>(0), OnBridge, 1,
			1, false, true, false, true, anyCell, false, false); // +0x67C, +0x8C; 0x56DC20
		if (!IsZeroCell(place)) {
			SetDestination(MapClass::Instance.GetCellAt(place), true); // slot 288
			Locomotor->Process(); // ILocomotion slot 16 (the null check above stands for the second E_POINTER test)
			return;
		}
		// None: the neighbours as below.
	}

	CellStruct fallback{0, 0};
	CellStruct found{0, 0};
	CoordStruct going;
	CellStruct const here = CellOf(*GetDestination(&going, nullptr)); // slot 19
	CellClass * const hereCell = MapClass::Instance.GetCellAt(here); // 0x5657A0
	// The height the covering-cell test looks from: four levels up on a
	// bridge or a raised cell. (The third slot-19 call's position is not
	// read.)
	int const raised = (static_cast<unsigned char>(IsOnBridge(nullptr)) + static_cast<int>(hereCell->Level)) != 0 ? 4 : 0; // slot 47; +0x11B
	CoordStruct buffer;
	GetDestination(&buffer, nullptr);
	int const height = InitialValues::g_a8f240 * raised; // 0xA8F240, one level's height in leptons
	for (int i = 0; i < 8; ++i) {
		int const direction = (i + start) & 7;
		CellStruct const next{static_cast<short>(here.X + Unsorted::AdjacentCell[direction].X),
			static_cast<short>(here.Y + Unsorted::AdjacentCell[direction].Y)}; // 0x89F688
		CellClass * const nextCell = MapClass::Instance.GetCellAt(next);
		if (!MapClass::Instance.IsWithinUsableArea(next, true)) { // 0x578460
			continue;
		}
		if (IsCellOccupied(nextCell, static_cast<FacingType>(direction), GetCellLevel(), nullptr, true) != 0) { // 0x5F5F00; slot 107
			continue;
		}
		if (IsZeroCell(fallback)) {
			fallback = next;
		}
		// (The original goes on to the next cell when the zero cell's
		// words are not zero; they always are.)
		CoordStruct const center{next.X * 0x100 + 0x80, next.Y * 0x100 + 0x80, height};
		CellStruct covering;
		TacticalClass::Instance->GetCoveringCell(&covering, &center); // 0x887324; 0x6D6410
		if (covering.X != next.X || covering.Y != next.Y) {
			continue;
		}
		if ((MapClass::Instance.GetCellAt(next)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140, 0x100
			continue;
		}
		found = next;
		break;
	}
	CellStruct target = found;
	if (IsZeroCell(target)) {
		target = fallback;
		if (IsZeroCell(target)) {
			return;
		}
	}
	QueueMission(Mission::Move, false); // slot 122
	SetDestination(MapClass::Instance.GetCellAt(target), true); // slot 288
}
