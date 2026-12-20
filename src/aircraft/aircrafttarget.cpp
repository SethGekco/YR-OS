// Where an aircraft fires from, and its shot (wave 13a).
#include "aircraft/aircraftclass.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

namespace {

// A 16-bit direction in radians: sign-extended, less 0x3FFF, times the
// double at 0x7E2810 (-2 pi / 65536, a hair short).
double RadiansOf(unsigned short raw)
{
	int const units = static_cast<int>(static_cast<short>(raw)) - 0x3FFF;
	return FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14); // 0x7E2810
}

// The 16-bit direction of an angle in radians: less a quarter turn
// (0x7E2820), times -32768 / pi (0x7E2818), truncated (0x7C5F00), the
// low word kept.
unsigned short DirectionOf(double radians)
{
	double const quarterTurn = 0x1.921fb54442d18p+0;     // 0x7E2820
	double const unitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(radians, quarterTurn),
		unitsPerRadian)));
}

// The velocity made `speed` long: a zero vector first becomes (100, 0, 0)
// (0x41C3F0), then each part times speed over the length (0x41C3C0).
void ScaleTo(Vector3D<double> & velocity, double speed)
{
	Math::MakeNonZero(velocity);
	double const factor = FPU::Chop_Divide(speed, Math::Length(velocity));
	velocity.X = FPU::Chop_Multiply(factor, velocity.X);
	velocity.Y = FPU::Chop_Multiply(factor, velocity.Y);
	velocity.Z = FPU::Chop_Multiply(factor, velocity.Z);
}

// The velocity tilted to `pitch` radians, its length kept in Z only: the
// horizontal parts are first divided by the cosine of the current pitch
// (0x41C2E0) unless that is 0 (or not a number: C3 tested against the
// 0.0 at 0x7E2800), then multiplied by the new pitch's cosine; Z becomes
// the whole length times its sine.
void Repitch(Vector3D<double> & velocity, double pitch)
{
	DirStruct current;
	AircraftClass::Pitch_Facing(&current, velocity); // 0x41C2E0
	double const now = RadiansOf(current.Raw);
	double const length = Math::Length(velocity); // 0x41C3C0
	if (now < 0.0 || now > 0.0) {
		velocity.X = FPU::Chop_Divide(velocity.X, Math::cos(now)); // 0x4CAD00
		velocity.Y = FPU::Chop_Divide(velocity.Y, Math::cos(now));
	}
	velocity.X = FPU::Chop_Multiply(Math::cos(pitch), velocity.X);
	velocity.Y = FPU::Chop_Multiply(Math::cos(pitch), velocity.Y);
	velocity.Z = FPU::Chop_Multiply(Math::sin(pitch), length); // 0x4CACB0
}

// The velocity turned to `facing` across the ground, its horizontal
// length kept (a zero one becomes 100: 0x41C460, 0x41C430); Z alone.
void TurnTo(Vector3D<double> & velocity, unsigned short facing)
{
	// The game passes the first two parts as a Vector2D in place.
	Vector2D<double> flat{velocity.X, velocity.Y};
	Math::MakeNonZero(flat);
	double const across = Math::Length(flat);
	double const angle = RadiansOf(facing);
	velocity.X = FPU::Chop_Multiply(Math::cos(angle), across);
	velocity.Y = -FPU::Chop_Multiply(Math::sin(angle), across);
}

} // namespace

// gamemd 0x4197C0 AircraftClass::FindFireLocation(AbstractClass *)
AbstractClass * AircraftClass::FindFireLocation(AbstractClass * target)
{
	if (target == nullptr) {
		return nullptr;
	}
	if (Is_Strafe() != 0) { // IFlyControl slot 6, through +0x6C0
		return target;
	}
	int const range = GetWeaponRange(0); // slot 90
	CoordStruct around;
	target->GetCoords(&around); // slot 18
	CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a}; // 0x889E68
	CellStruct best = none;   // the nearest so far
	CellStruct before = none; // the nearest before it
	int bestDistance = -1;
	int beforeDistance = -1;
	CoordStruct goal{InitialValues::g_889e88, InitialValues::g_889e8c, InitialValues::g_889e90}; // the zero coordinate (0x889E88)
	if ((target->AbstractFlags & 4) != 0) { // +0x14: a foot
		AbstractClass * const destination = static_cast<FootClass *>(target)->Destination; // +0x5A4
		if (destination != nullptr) {
			destination->GetCoords(&goal);
		}
	}
	bool const goalIsZero = goal.X == InitialValues::g_889e88 && goal.Y == InitialValues::g_889e8c
		&& goal.Z == InitialValues::g_889e90;
	double const centerY = static_cast<double>(around.Y);
	double const centerX = static_cast<double>(around.X);
	for (int radius = range - 0x100; radius > 0x100; radius -= 0x100) {
		double const r = static_cast<double>(radius);
		for (int direction = 0; direction < 0xFF; direction += 0x10) {
			// The direction byte as the high byte of a word, less a quarter
			// turn, in radians (0x7E2810).
			int const units = static_cast<int>(static_cast<short>(direction << 8)) - 0x3FFF;
			double const angle = FPU::Chop_Multiply(static_cast<double>(units), -0x1.9222d989f5e57p-14);
			int const y = FPU::Ftol(FPU::Chop_Subtract(centerY, FPU::Chop_Multiply(Math::sin(angle), r)));
			int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), r), centerX));
			CellStruct const cell{static_cast<short>(x / 256), static_cast<short>(y / 256)};
			if (!MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
				continue;
			}
			if (SessionClass::Instance.GameMode == 0 && !Spawned) { // 0xA8B238; +0x3D4
				if ((MapClass::Instance.GetCellAt(cell)->AltFlags & 0x10u) == 0) { // 0x5657A0; +0x12C
					continue;
				}
			}
			if (!Is_Landing_Spot_Free(cell, true)) { // 0x419B00
				continue;
			}
			int dx;
			int dy;
			if (!goalIsZero) {
				dx = x - goal.X;
				dy = y - goal.Y;
			} else {
				CoordStruct here;
				GetCoords(&here); // slot 18
				dx = here.X - x;
				dy = here.Y - y;
			}
			// The squares summed on the x87 stack (exact for map
			// coordinates), the table root (0x4CAC40) truncated (0x7C5F00).
			double const sum = static_cast<double>(dx) * dx + static_cast<double>(dy) * dy;
			int const distance = FPU::Ftol(Math::sqrt(sum));
			if (bestDistance == -1 || distance < bestDistance) {
				beforeDistance = bestDistance;
				bestDistance = distance;
				before = best;
				best = cell;
			}
		}
		if (bestDistance != -1) {
			break;
		}
	}
	if (beforeDistance == -1) {
		before = best;
	}
	if (bestDistance == -1) {
		return nullptr;
	}
	if (ScenarioClass::Instance->Random.RandomRanged(0, 99) < 50) { // 0xA8B230 +0x218; 0x65C7E0
		return MapClass::Instance.GetCellAt(best);
	}
	return MapClass::Instance.GetCellAt(before);
}

// gamemd 0x415EE0 AircraftClass::Fire(AbstractClass *, int)
BulletClass * AircraftClass::Fire(AbstractClass * target, int weaponIndex)
{
	// LIBRARY Delta4 KickOutPassengers=no (Phobos 0.4): the shot instead.
	if (Passengers.FirstPassenger != nullptr // +0x118 (the list, not the count at +0x114)
		&& !(Library::Points && !Library::Delta4::Kicks_Out(this, weaponIndex))) {
		// A paratrooper drop: no shot, and a kamikaze stays.
		Drop_Paratrooper(); // 0x415C60
		return nullptr;
	}
	BulletClass * const bullet = TechnoClass::Fire(target, weaponIndex); // 0x6FDD50
	if (bullet != nullptr) {
		Vector3D<double> & velocity = bullet->Velocity; // +0xE8
		// LIBRARY Delta6 Vertical.AircraftFix= (Phobos 0.5): a Vertical=
		// shot drops straight down, not turned below.
		bool const drop = Library::Points && Library::Delta6::Aircraft_Drop(bullet->Type);
		if (drop) {
			Library::Delta6::Drop_Straight(velocity);
		} else if (bullet->Type->ROT == 0) { // +0xAC; +0x2DC
			// A straight shot flies level along the aircraft's body at its
			// apparent speed. A missing locomotor (+0x674) raises E_POINTER
			// (0x7DC720).
			bool scale = true;
			if constexpr (Fixes::Enabled) {
				// FIX AircraftFireNoLocomotor: the executable raises
				// E_POINTER (0x7DC720, the game ends) for a missing
				// locomotor; this keeps the shot's length then.
				scale = Locomotor != nullptr;
			}
			if (scale) {
				if (Locomotor == nullptr) {
					ComSupport::Issue_Error(ComSupport::PointerError);
				}
				ScaleTo(velocity, static_cast<double>(Locomotor->Apparent_Speed())); // ILocomotion slot 33
			}
			Repitch(velocity, RadiansOf(0x4000)); // the constants of 0x4000 pushed
			TurnTo(velocity, SecondaryFacing.Current().Raw); // +0x3A0; 0x4C93D0
		}
		if (!drop && bullet->Type->ROT == 1) {
			// Aimed at the target from the aircraft's centre at weapon 0's
			// speed, whichever weapon fired.
			CoordStruct here;
			CoordStruct there;
			GetCoords(&here);           // slot 18
			target->GetCoords(&there);  // slot 18 (TechnoClass::Fire answers nothing without a target)
			Vector3D<int> const delta{there.X - here.X, there.Y - here.Y, there.Z - here.Z}; // 0x41C230
			Vector3D<double> const toward{static_cast<double>(delta.X), static_cast<double>(delta.Y),
				static_cast<double>(delta.Z)};
			unsigned short const yaw = DirectionOf(Math::atan2(-toward.Y, toward.X)); // 0x4CAE30
			TurnTo(velocity, yaw);
			double const across = Math::Length(Vector2D<double>{toward.X, toward.Y}); // 0x41C350
			unsigned short const pitch = DirectionOf(Math::atan2(toward.Z, across));
			Repitch(velocity, RadiansOf(pitch));
			// Weapon 0's Speed, its type read unchecked.
			WeaponTypeClass * const weapon = GetWeapon(0)->WeaponType; // slot 254
			bool aim = true;
			if constexpr (Fixes::Enabled) {
				// FIX AircraftFireNoWeapon: the executable reads weapon 0's
				// Speed through a null type (a fault); this keeps the shot's
				// length then.
				aim = weapon != nullptr;
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4.0.1's fix): a FeedbackWeapon=
				// may have turned the aircraft into a type without weapon 0
				// (Delta 4's conversion) as it fired; the length is kept.
				if (weapon == nullptr && Library::Delta4::In_Series()) {
					aim = false;
				}
			}
			if (aim) {
				ScaleTo(velocity, static_cast<double>(weapon->Speed)); // +0xA8
			}
		}
		if (Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
			// The aircraft's place and four corners 0x200 off, then the
			// target. Quirk kept: the corner (0x200, -0x200) is asked twice
			// and (-0x200, 0x200) never.
			static constexpr int corners[5][2] = {{0, 0}, {0x200, 0x200}, {-0x200, -0x200}, {0x200, -0x200},
				{0x200, -0x200}};
			bool shrouded = false;
			for (auto const & corner : corners) {
				CoordStruct const at{Location.X + corner[0], Location.Y + corner[1], Location.Z}; // +0x9C; 0x41C230
				if (MapClass::Instance.IsLocationShrouded(at)) { // 0x586360
					shrouded = true;
					break;
				}
			}
			if (!shrouded) {
				CoordStruct there;
				shrouded = MapClass::Instance.IsLocationShrouded(*target->GetCoords(&there)); // slot 18
			}
			if (shrouded) {
				int const sight = RulesClass::Instance->AttackingAircraftSightRange; // 0x8871E0 +0x18
				CoordStruct const first = Location;
				MapClass::Instance.RevealArea2(&first, sight, Owner, false, false, false, true, false); // 0x5678E0
				CoordStruct const second = Location;
				MapClass::Instance.RevealArea2(&second, sight, Owner, false, false, false, true, true);
			}
		}
	}
	if (IsKamikaze) { // +0x6CA
		UnInit(); // slot 62
	}
	return bullet;
}
