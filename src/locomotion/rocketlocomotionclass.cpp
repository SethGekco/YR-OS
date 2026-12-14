#include "locomotion/rocketlocomotionclass.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "library/gamma3.h"
#include "library/gamma7.h"
#include "map/mapclass.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

namespace {

// The zero coordinate at 0xB04E38 (three constant zeros of this file).
const CoordStruct ZeroCoord{InitialValues::g_b04e38, InitialValues::g_b04e3c, InitialValues::g_b04e40};

bool IsZero(CoordStruct const & coord)
{
	return coord.X == ZeroCoord.X && coord.Y == ZeroCoord.Y && coord.Z == ZeroCoord.Z;
}

// pi / 2, the double at 0x7E2820.
constexpr double HalfPi = 0x1.921fb54442d18p+0;

// The x87 comparisons of this file that test only C3 take "unordered" (a
// NaN) as "equal".
bool EqualOrUnordered(double a, double b)
{
	return !(a < b) && !(a > b);
}

// Copies of the helpers of locomotionclass.cpp: the linked object's body
// facing as one of 32 directions, and the turn about Z for one of them
// (the double at 0x7E4408 is -pi/16; both steps chop as the original's do).
int Facing32(ObjectClass const * owner)
{
	DirStruct const facing = static_cast<TechnoClass const *>(owner)->PrimaryFacing.Current(); // +0x388; 0x4C93D0
	return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F);
}

float FacingAngle(int direction)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(direction - 8), -0.19634954084936207));
}

} // namespace

RocketStruct const & RocketLocomotionClass::Rocket() const
{
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	AircraftTypeClass const * const type = static_cast<AircraftClass const *>(LinkedTo)->Type; // +0x6C4
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 IsCustomMissile (1.08): the type's own values.
		if (RocketStruct const * const own = Library::Alpha5::Custom_Rocket(type)) {
			return *own;
		}
		// LIBRARY Gamma3 Missile.Custom (0.3).
		if (RocketStruct const * const own = Library::Gamma3::Custom_Rocket(type)) {
			return *own;
		}
	}
	if (type == rules->V3Rocket.Type) { // +0x4E0
		return rules->V3Rocket;           // +0x4B0
	}
	if (type == rules->CMisl.Type) {    // +0x548
		return rules->CMisl;              // +0x518
	}
	return rules->DMisl;                // +0x4E4
}

// gamemd 0x661EC0 RocketLocomotionClass::RocketLocomotionClass()
RocketLocomotionClass::RocketLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	MovingDestination = ZeroCoord;                    // +0x18
	MissionTimer.StartTime = Unsorted::CurrentFrame;  // +0x24 (the clock words are not written)
	MissionTimer.TimeLeft = 0;                        // +0x2C
	MissionRate = 0;                                  // +0x30
	TrailerTimer.TimeLeft = 0;                        // +0x3C
	TrailerTimer.StartTime = Unsorted::CurrentFrame;  // +0x34
	CurrentSpeed = 0.0;                               // +0x48
	MissionState = 0;                                 // +0x40
	SpawnerIsElite = false;                           // +0x51
	CurrentPitch = 0.0f;                              // +0x54
	unknown_58 = 0;                                   // +0x58
	unknown_bool_4C = true;                           // +0x50
}

// (0x661F30 is the same body without the delete: both vtables, then the
// base's part, 0x55A6F0. Nothing calls it.)
// gamemd 0x6635C0 RocketLocomotionClass::~RocketLocomotionClass()
// gamemd 0x661F30 RocketLocomotionClass::~RocketLocomotionClass() (?)
RocketLocomotionClass::~RocketLocomotionClass()
{
}

// gamemd 0x661F50 RocketLocomotionClass::Is_Moving()
bool OPENYR_SYSTEM_CALL RocketLocomotionClass::Is_Moving()
{
	return !IsZero(MovingDestination);
}

// gamemd 0x661F90 RocketLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL RocketLocomotionClass::Is_Moving_Now()
{
	return MissionState > 2 && MissionState < 6;
}

// gamemd 0x661FB0 RocketLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL RocketLocomotionClass::Destination()
{
	return MovingDestination;
}

// gamemd 0x661FE0 RocketLocomotionClass::Position_After(CoordStruct *, int) const (?)
CoordStruct * RocketLocomotionClass::Position_After(CoordStruct * result, int distance) const
{
	CoordStruct const where = LinkedTo->Location; // +0x9C
	double const pitch = static_cast<double>(CurrentPitch); // +0x54
	double const length = static_cast<double>(distance);
	// The level part of the distance, truncated.
	int const level = FPU::Ftol(FPU::Chop_Multiply(Math::cos(pitch), length)); // 0x4CAD00
	// The heading in radians from east: the direction word less 0x3FFF,
	// times -pi / 32767 (0x7E2810).
	short const raw = static_cast<short>(static_cast<TechnoClass const *>(LinkedTo)->PrimaryFacing.Current().Raw); // +0x388
	double const heading = FPU::Chop_Multiply(static_cast<double>(raw - 0x3FFF), -0x1.9222d989f5e57p-14);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(where.Y),
		FPU::Chop_Multiply(Math::sin(heading), static_cast<double>(level)))); // 0x4CACB0
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(heading), static_cast<double>(level)),
		static_cast<double>(where.X)));
	int const z = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(pitch), length), static_cast<double>(where.Z)));
	*result = CoordStruct{x, y, z};
	return result;
}

// gamemd 0x6620F0 RocketLocomotionClass::Has_Hit(RocketStruct const &) (?)
bool RocketLocomotionClass::Has_Hit(RocketStruct const & rocket)
{
	CoordStruct const where = LinkedTo->Location; // +0x9C
	// The executable also works out the cosine of the pitch and the sine
	// and cosine of the heading (PrimaryFacing, as in Position_After) and
	// drops them; the table lookups have no other effect.
	double const pitch = static_cast<double>(CurrentPitch); // +0x54
	int const nose = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(pitch), static_cast<double>(rocket.BodyLength)),
		static_cast<double>(where.Z))); // 0x4CACB0; +0x28
	if (nose <= MovingDestination.Z) { // +0x20
		Explode(); // 0x663030
		return true;
	}
	// Over a bridge head whose cell height is the destination's: within a
	// bridge's height (0xB04E6C) of it.
	CellClass * const cell = LinkedTo->GetCell(); // slot 111
	if (cell != nullptr && (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140
		CoordStruct coords;
		if (cell->GetCoords(&coords)->Z == MovingDestination.Z // slot 18
			&& nose <= MovingDestination.Z + InitialValues::g_b04e6c) {
			Explode();
			return true;
		}
	}
	if (LinkedTo->GetHeight() <= 0) { // slot 114
		Explode();
		return true;
	}
	return false;
}

// Named by behavior.
// gamemd 0x662240 RocketLocomotionClass::Pitch_To_Destination() const (?)
double RocketLocomotionClass::Pitch_To_Destination() const
{
	CoordStruct const where = LinkedTo->Location; // +0x9C
	// Integer differences and squares; the sum wraps as the executable's
	// 32-bit one does.
	unsigned const dx = static_cast<unsigned>(MovingDestination.X) - static_cast<unsigned>(where.X);
	unsigned const dy = static_cast<unsigned>(MovingDestination.Y) - static_cast<unsigned>(where.Y);
	int const dz = static_cast<int>(static_cast<unsigned>(MovingDestination.Z) - static_cast<unsigned>(where.Z));
	int const square = static_cast<int>(dx * dx + dy * dy);
	double const level = Math::sqrt(static_cast<double>(square)); // 0x4CAC40
	// At most 0.0 (0x7E2800), or a NaN: -pi/2 (0x7F0C10).
	if (!(level > 0.0)) {
		return -HalfPi;
	}
	return Math::atan(FPU::Chop_Divide(static_cast<double>(dz), level)); // 0x4CADE0
}

// gamemd 0x663030 RocketLocomotionClass::Explode() (?)
void RocketLocomotionClass::Explode()
{
	AircraftTrackerClass::Instance.Remove(static_cast<TechnoClass *>(LinkedTo)); // 0x887888; 0x4135D0
	RulesClass * const rules = RulesClass::Instance; // 0x8871E0
	RocketStruct const & rocket = Rocket();
	WarheadTypeClass * warhead;
	if (&rocket == &rules->V3Rocket) {
		warhead = SpawnerIsElite ? rules->V3EliteWarhead : rules->V3Warhead; // +0x51; +0xFB8, +0xFB0
	} else if (&rocket == &rules->CMisl) {
		warhead = SpawnerIsElite ? rules->CMislEliteWarhead : rules->CMislWarhead; // +0xFC4, +0xFC0
	} else {
		warhead = SpawnerIsElite ? rules->DMislEliteWarhead : rules->DMislWarhead; // +0xFBC, +0xFB4
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha5 IsCustomMissile (1.08): the type's own warheads.
		AircraftTypeClass const * const type = static_cast<AircraftClass const *>(LinkedTo)->Type; // +0x6C4
		if (WarheadTypeClass * const own = Library::Alpha5::Missile_Warhead(type, SpawnerIsElite)) {
			warhead = own;
		}
		// LIBRARY Gamma3 Missile.Warhead (0.3).
		if (WarheadTypeClass * const own = Library::Gamma3::Missile_Warhead(type, SpawnerIsElite)) {
			warhead = own;
		}
	}
	// The nose, BodyLength ahead along the heading and pitch: the
	// arithmetic of Position_After, which the executable has in line.
	CoordStruct where;
	Position_After(&where, rocket.BodyLength); // +0x28
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 Missile.Weapon=, Missile.EliteWeapon= (Ares 0.A).
		if (Library::Gamma7::Missile_Weapon_Explode(static_cast<AircraftClass *>(LinkedTo), where, SpawnerIsElite)) {
			LinkedTo->UnInit();
			return;
		}
	}
	CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	int const damage = SpawnerIsElite ? rocket.EliteDamage : rocket.Damage; // +0x24, +0x20
	// The explosion, made even without a type. The executable allocates
	// first and asks for the cell's land, the Z adjustment and the type
	// once the allocation has succeeded; none of them changes anything.
	LandType const land = MapClass::Instance.GetCellAt(cell)->Land; // 0x5657A0; +0xEC
	GameNew<AnimClass>(MapClass::SelectDamageAnimation(damage, warhead, land, where), where, 0, 1, 0x2600u,
		Game::GetExplosionZAdjust(where), false); // 0x48A4F0; 0x48ACE0; 0x421EA0
	MapClass::FlashbangWarheadAt(damage, warhead, where, false, 0u); // 0x48A620
	MapClass::DamageArea(where, damage, static_cast<TechnoClass *>(LinkedTo), warhead, true, nullptr); // 0x489280
	LinkedTo->UnInit(); // slot 62
}

// gamemd 0x6632E0 RocketLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL RocketLocomotionClass::Move_To(CoordStruct to)
{
	RocketStruct const & rocket = Rocket();
	if (!IsZero(MovingDestination)) {
		return;
	}
	int duration;
	if (rocket.PauseFrames != 0) { // +0x00
		MissionState = 1;
		duration = rocket.PauseFrames;
	} else {
		MissionState = 2;
		duration = rocket.TiltFrames; // +0x04
	}
	// The timer started now, the rate with it. The executable copies a
	// word of its own stack frame, unset, into the clock word; it is left
	// as it is here (nothing reads it).
	MissionTimer.StartTime = Unsorted::CurrentFrame;
	MissionTimer.TimeLeft = duration;
	MissionRate = duration;
	// PitchInitial times pi / 2 (0x7E2820), stored as a float.
	CurrentPitch = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(rocket.PitchInitial), 0x1.921fb54442d18p+0)); // +0x08
	MovingDestination = to;
}

// gamemd 0x663470 RocketLocomotionClass::Draw_Matrix(VoxelIndexKey*)
Matrix3D OPENYR_SYSTEM_CALL RocketLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix); // 0x5AE860
	Matrix3D_RotateZ(&matrix, FacingAngle(Facing32(LinkedTo))); // 0x5AF1A0
	// A pitch of 0.0 (0x7E1748), or a NaN, is level.
	if (!EqualOrUnordered(static_cast<double>(CurrentPitch), 0.0)) { // +0x54
		Matrix3D_RotateY(&matrix, -CurrentPitch); // 0x5AF080
		RocketStruct const & rocket = Rocket();
		float const finalPitch = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(rocket.PitchFinal), HalfPi)); // +0x0C
		if (key != nullptr) {
			// The initial pitch is compared as the x87 holds it, the final
			// one as the float it was stored in.
			double const initial = FPU::Chop_Multiply(static_cast<double>(rocket.PitchInitial), HalfPi); // +0x08
			if (EqualOrUnordered(initial, static_cast<double>(CurrentPitch))) {
				key->Value |= 0x20;
			} else if (EqualOrUnordered(static_cast<double>(CurrentPitch), static_cast<double>(finalPitch))) {
				key->Value |= 0x40;
			} else {
				key->Value = -1;
			}
		}
	}
	// The facing is asked for a second time for the key, and ORed in even
	// when the key is spoiled (unlike LocomotionClass's).
	if (key != nullptr) {
		key->Value |= Facing32(LinkedTo);
	}
	return matrix;
}

namespace {

// The trail animations' names: the pointers at 0x8399AC and 0x8399B0
// (initialized data, to the strings at 0x8399BC and 0x8399B4).
char const * const TakeoffTrail = "V3TAKOFF";
char const * const FlightTrail = "V3TRAIL";

// An animation of the type named `name` at `coords` (one loop, flags
// 0x600). The executable indexes the type array with the name's index
// unchecked; an unknown name gives no type here, and an animation without
// a type takes itself off at once (AnimClass's constructor).
void Trail(char const * name, CoordStruct const & coords, int loopDelay, int zAdjust)
{
	int const index = AnimTypeClass::FindIndex(name); // 0x427CB0
	AnimTypeClass * const type = index >= 0 ? AnimTypeClass::ArrayItems[index] : nullptr; // 0x8B4154
	GameNew<AnimClass>(type, coords, loopDelay, 1, 0x600u, zAdjust, false); // 0x421EA0
}

// The share of a timer's run that is over: (rate - time left) / rate, the
// x87 division; 1.0 without a rate.
double RunShare(CDTimerClass const & timer, int rate)
{
	if (rate == 0) {
		return 1.0;
	}
	int const done = static_cast<int>(static_cast<unsigned>(rate) - static_cast<unsigned>(timer.GetTimeLeft()));
	return FPU::Chop_Divide(static_cast<double>(done), static_cast<double>(rate));
}

// Whether that share is 1.0 (0x7E1718; the x87 test of C3 alone).
bool RunOver(CDTimerClass const & timer, int rate)
{
	return EqualOrUnordered(RunShare(timer, rate), 1.0);
}

// The facing from `from` to `to`: atan2(from.Y - to.Y, to.X - from.X) less
// pi / 2, times -65536 / (2 pi) (0x7E2818), truncated. The integer
// differences are exact in double.
DirStruct RocketFacing(CoordStruct const & from, CoordStruct const & to)
{
	double const angle = Math::atan2(static_cast<double>(from.Y) - static_cast<double>(to.Y),
		static_cast<double>(to.X) - static_cast<double>(from.X)); // 0x4CAE30
	int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, HalfPi), -0x1.45f07af68ecefp+13));
	return DirStruct{static_cast<unsigned short>(raw), 0};
}

// The level distance between two coordinates, truncated (the squares and
// their sum exact in double).
int LevelDistance(CoordStruct const & a, CoordStruct const & b)
{
	double const dx = static_cast<double>(a.X - b.X);
	double const dy = static_cast<double>(a.Y - b.Y);
	return FPU::Ftol(Math::sqrt(dy * dy + dx * dx)); // 0x4CAC40
}

// The spawner's veterancy: elite when it has a spawner (+0x2D4) that is.
bool SpawnerElite(TechnoClass const * techno)
{
	TechnoClass const * const spawner = techno->SpawnOwner;
	return spawner != nullptr && spawner->Veterancy.IsElite(); // +0x150; 0x750010
}

} // namespace

// gamemd 0x6622C0 RocketLocomotionClass::Process()
// (From the disassembly: the pseudocode mixes up the float and double
// arithmetic and loses stack arguments.)
bool OPENYR_SYSTEM_CALL RocketLocomotionClass::Process()
{
	RocketStruct const & rocket = Rocket();
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	TechnoClass * const techno = static_cast<TechnoClass *>(LinkedTo); // +0x0C
	// Faster by the struct's Acceleration, up to the type's Speed (also
	// when the speed is a NaN).
	auto accelerate = [&]() {
		CurrentSpeed = FPU::Chop_Add(static_cast<double>(rocket.Acceleration), CurrentSpeed); // +0x18; +0x48
		if (!(static_cast<double>(techno->GetTechnoType()->Speed) >= CurrentSpeed)) { // slot 33; +0x678
			CurrentSpeed = static_cast<double>(techno->GetTechnoType()->Speed);
		}
	};
	// Whether its last flight cell (slot 189) is the zero cell (0xB04E18):
	// not yet in the aircraft tracker.
	auto untracked = [&]() {
		CellStruct last;
		techno->GetLastFlightMapCoords(&last); // slot 189
		return last.X == InitialValues::g_b04e18 && last.Y == InitialValues::g_b04e1a;
	};

	switch (MissionState) { // +0x40
	case 1:
		// The pause: no speed. A Dreadnought missile (the CMisl's type)
		// smokes every 24 frames and is handed to the display again once;
		// any other is flagged for it. Once the pause is over the tilt (2)
		// or, for a Dreadnought missile, the rise in place (6) starts for
		// TiltFrames.
		CurrentSpeed = 0.0;
		SpawnerIsElite = SpawnerElite(techno); // +0x51
		if (rocket.Type == rules->CMisl.Type) { // +0x30; +0x548
			if (TrailerTimer.GetTimeLeft() == 0) { // +0x34
				bool own = false;
				if constexpr (Library::Points) {
					// LIBRARY Gamma3 Missile.TakeOffAnim (0.3).
					own = Library::Gamma3::Missile_Anim(static_cast<AircraftClass const *>(LinkedTo)->Type, true,
						LinkedTo->Location, 2, -10);
				}
				if (own) {
				} else {
					Trail(TakeoffTrail, LinkedTo->Location, 2, -10);
				}
				TrailerTimer.Start(24); // (the clock word from the stack)
			}
			if (unknown_bool_4C) { // +0x50
				LinkedTo->Mark(MarkType::Up); // slot 73
				unknown_bool_4C = false;
				DisplayClass::Instance.Submit(LinkedTo); // 0x4A9720
				LinkedTo->Mark(MarkType::Down);
			}
		} else {
			unknown_bool_4C = true;
		}
		if (!RunOver(MissionTimer, MissionRate)) { // +0x24, +0x30
			break;
		}
		MissionState = rocket.Type != rules->CMisl.Type ? 2 : 6;
		MissionTimer.Start(rocket.TiltFrames); // +0x04
		MissionRate = rocket.TiltFrames;
		break;
	case 2:
		// The tilt: no speed; the pitch goes from the initial to the final
		// one as the tilt's time runs. Then at the final pitch it climbs
		// (3): into the aircraft tracker when not yet in it, the takeoff
		// smoke, the type's AuxSound1 where it is.
		CurrentSpeed = 0.0;
		SpawnerIsElite = SpawnerElite(techno);
		if (!RunOver(MissionTimer, MissionRate)) {
			double const from = FPU::Chop_Multiply(static_cast<double>(rocket.PitchInitial), HalfPi); // +0x08
			double const to = FPU::Chop_Multiply(static_cast<double>(rocket.PitchFinal), HalfPi); // +0x0C
			double const share = RunShare(MissionTimer, MissionRate);
			CurrentPitch = FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(to, from), share), from)); // +0x54
			break;
		}
		CurrentPitch = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(rocket.PitchFinal), HalfPi));
		MissionState = 3;
		if (untracked()) {
			AircraftTrackerClass::Instance.Add(techno); // 0x887888; 0x4134A0
		}
		{
			bool own = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma3 Missile.TakeOffAnim (0.3).
				own = Library::Gamma3::Missile_Anim(static_cast<AircraftClass const *>(LinkedTo)->Type, true,
					LinkedTo->Location, 2, -10);
			}
			if (own) {
			} else {
				Trail(TakeoffTrail, LinkedTo->Location, 2, -10);
			}
		}
		VocClass::PlayAt(techno->GetTechnoType()->AuxSound1, LinkedTo->Location, nullptr); // +0x52C; 0x7509E0
		break;
	case 6: {
		// The Dreadnought missile's rise in place: smoke every 24 frames;
		// RaiseRate up a frame (where the cell under it is legal) while the
		// time runs. Then at the final pitch it climbs (3): when not yet
		// tracked, the type's AuxSound1 and into the tracker; the trail
		// timer run out.
		SpawnerIsElite = SpawnerElite(techno);
		if (TrailerTimer.GetTimeLeft() == 0) {
			bool own = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma3 Missile.TakeOffAnim (0.3).
				own = Library::Gamma3::Missile_Anim(static_cast<AircraftClass const *>(LinkedTo)->Type, true,
					LinkedTo->Location, 2, -10);
			}
			if (own) {
			} else {
				Trail(TakeoffTrail, LinkedTo->Location, 2, -10);
			}
			TrailerTimer.Start(24);
		}
		CoordStruct at = LinkedTo->Location; // +0x9C
		if (!RunOver(MissionTimer, MissionRate)) {
			at.Z += rocket.RaiseRate; // +0x14
			CellStruct const cell{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
			if (MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
				LinkedTo->SetLocation(at); // slot 109
			}
			break;
		}
		CurrentPitch = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(rocket.PitchFinal), HalfPi));
		if (untracked()) {
			VocClass::PlayAt(techno->GetTechnoType()->AuxSound1, LinkedTo->Location, nullptr);
			AircraftTrackerClass::Instance.Add(techno);
		}
		TrailerTimer.Start(0);
		MissionState = 3;
		break;
	}
	case 3:
		// The climb: handed to the display again when flagged off (and
		// flagged), faster; at its Altitude it flies on (4), the level
		// distance to the destination noted (+0x58).
		if (!unknown_bool_4C) {
			LinkedTo->Mark(MarkType::Up);
			unknown_bool_4C = true;
			DisplayClass::Instance.Submit(LinkedTo);
			LinkedTo->Mark(MarkType::Down);
		}
		accelerate();
		if (LinkedTo->GetHeight() < rocket.Altitude) { // slot 114; +0x1C
			break;
		}
		MissionState = 4;
		{
			CoordStruct here;
			LinkedTo->GetCoords(&here); // slot 18
			unknown_58 = LevelDistance(here, MovingDestination);
		}
		break;
	case 4: {
		// The flight: on the ground it explodes (false). Faster. A
		// LazyCurve rocket that noted its distance: done when it hit (false);
		// else its pitch blends from the pitch toward the destination (as
		// the distance shrinks) to the final pitch (as the share left of the
		// noted distance). Otherwise its pitch falls by TurnRate a frame to
		// level, and it dives (5) once the distance to the destination (at
		// its own height) is no more than its height over it. Either way it
		// turns toward the destination.
		if (LinkedTo->GetHeight() <= 0) {
			Explode(); // 0x663030
			return false;
		}
		accelerate();
		CoordStruct here;
		if (rocket.LazyCurve && unknown_58 != 0) { // +0x2C
			if (Has_Hit(rocket)) { // 0x6620F0
				return false;
			}
			LinkedTo->GetCoords(&here);
			int const left = LevelDistance(here, MovingDestination);
			double const share = FPU::Chop_Divide(static_cast<double>(left), static_cast<double>(unknown_58));
			double const rest = FPU::Chop_Subtract(1.0, share);
			// The arithmetic of Pitch_To_Destination, in line.
			double const toward = Pitch_To_Destination();
			double const finalPart = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(rocket.PitchFinal), share), HalfPi);
			CurrentPitch = FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Multiply(toward, rest), finalPart));
		} else {
			if (CurrentPitch > 0.0f) { // 0x7E1748
				double const lowered = FPU::Chop_Subtract(static_cast<double>(CurrentPitch), static_cast<double>(rocket.TurnRate)); // +0x10
				CurrentPitch = FPU::Chop_To_Float(lowered);
				// The unstored value is compared (a NaN too sets it level).
				if (!(lowered >= 0.0)) {
					CurrentPitch = 0.0f;
				}
			}
			CoordStruct const destination = MovingDestination;
			CoordStruct const location = LinkedTo->Location;
			int const above = location.Z - destination.Z;
			LinkedTo->GetCoords(&here);
			// The destination taken at the rocket's own height (the
			// difference in Z is to its Location).
			double const dx = static_cast<double>(here.X - destination.X);
			double const dy = static_cast<double>(here.Y - destination.Y);
			double const dz = static_cast<double>(here.Z - location.Z);
			int const distance = FPU::Ftol(Math::sqrt(dz * dz + dy * dy + dx * dx));
			if (distance <= above) {
				MissionState = 5;
			}
		}
		LinkedTo->GetCoords(&here);
		techno->PrimaryFacing.SetDesired(RocketFacing(here, MovingDestination)); // +0x388; 0x4C9220
		break;
	}
	case 5: {
		// The dive: done when it hit (false); else the pitch turns toward
		// the destination by at most TurnRate.
		if (Has_Hit(rocket)) {
			return false;
		}
		double const difference = FPU::Chop_Subtract(Pitch_To_Destination(), static_cast<double>(CurrentPitch));
		double const size = difference < 0.0 ? -difference : difference;
		double const pitch = static_cast<double>(CurrentPitch);
		double const rate = static_cast<double>(rocket.TurnRate);
		if (!(size > rate)) {
			CurrentPitch = FPU::Chop_To_Float(FPU::Chop_Add(pitch, difference));
		} else if (!(difference >= 0.0)) {
			CurrentPitch = FPU::Chop_To_Float(FPU::Chop_Subtract(pitch, rate));
		} else {
			CurrentPitch = FPU::Chop_To_Float(FPU::Chop_Add(rate, pitch));
		}
		break;
	}
	default:
		break;
	}

	// Under way (slot 32): the trail every three frames.
	if (Is_Moving_Now() && TrailerTimer.GetTimeLeft() == 0) {
		bool own = false;
		int separation = 3;
		if constexpr (Library::Points) {
			// LIBRARY Gamma3 Missile.TrailerAnim, Missile.TrailerSeparation
			// (0.3).
			AircraftTypeClass const * const type = static_cast<AircraftClass const *>(LinkedTo)->Type;
			own = Library::Gamma3::Missile_Anim(type, false, LinkedTo->Location, 0, 0);
			separation = Library::Gamma3::Trailer_Separation(type, 3);
		}
		if (own) {
		} else {
			Trail(FlightTrail, LinkedTo->Location, 0, 0);
		}
		TrailerTimer.Start(separation);
	}
	if (CurrentSpeed > 0.0) { // 0x7E2800
		// Moved its whole speed (truncated) along its heading and pitch
		// (Position_After's arithmetic, in line) when the cell there is
		// legal; a live rocket's move to another cell told to the aircraft
		// tracker; one with no strength left explodes.
		CoordStruct to;
		Position_After(&to, FPU::Ftol(CurrentSpeed));
		CellStruct const cell{static_cast<short>(to.X / 256), static_cast<short>(to.Y / 256)};
		if (MapClass::Instance.CoordinatesLegal(cell)) {
			LinkedTo->SetLocation(to);
		}
		CellStruct now;
		LinkedTo->GetMapCoords(&now); // slot 110
		CellStruct const last = static_cast<FootClass *>(LinkedTo)->LastFlightMapCoords; // +0x560
		if ((now.X != last.X || now.Y != last.Y) && LinkedTo->IsAlive) { // +0x90
			AircraftTrackerClass::Instance.Update(techno, last, now); // 0x4138C0
		}
		if (LinkedTo->Health <= 0) { // +0x6C
			Explode();
		}
	}
	return Is_Moving(); // slot 4
}

// gamemd 0x6633D0 RocketLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL RocketLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: B7B49766, 11D3E576, 1000D99B, E82F974B.
	*id = ClassIds::RocketLocomotion;
	return 0;
}

// gamemd 0x663410 RocketLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL RocketLocomotionClass::Load(IStream * stream)
{
	long const result = Load_Image(stream); // 0x55AAC0
	if (static_cast<int>(result) >= 0) {
		// The loading constructor in line: the trailer timer made anew.
		TrailerTimer.TimeLeft = 0;                       // +0x3C
		TrailerTimer.StartTime = Unsorted::CurrentFrame; // +0x34
	}
	return result;
}

// gamemd 0x663460 RocketLocomotionClass::In_Which_Layer()
Layer OPENYR_SYSTEM_CALL RocketLocomotionClass::In_Which_Layer()
{
	return Layer::Air;
}

void RocketLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7F0BE8u, 0x7F0B1Cu);
	PutCoord(image, 0x18, MovingDestination);
	Put32(image, 0x24, static_cast<unsigned>(MissionTimer.StartTime));
	Put32(image, 0x28, static_cast<unsigned>(MissionTimer.Clock));
	Put32(image, 0x2C, static_cast<unsigned>(MissionTimer.TimeLeft));
	Put32(image, 0x30, static_cast<unsigned>(MissionRate));
	Put32(image, 0x34, static_cast<unsigned>(TrailerTimer.StartTime));
	Put32(image, 0x38, static_cast<unsigned>(TrailerTimer.Clock));
	Put32(image, 0x3C, static_cast<unsigned>(TrailerTimer.TimeLeft));
	Put32(image, 0x40, static_cast<unsigned>(MissionState));
	Put32(image, 0x44, static_cast<unsigned>(unknown_44));
	PutDouble(image, 0x48, CurrentSpeed);
	image[0x50] = unknown_bool_4C ? 1 : 0;
	image[0x51] = SpawnerIsElite ? 1 : 0;
	unsigned pitch;
	static_assert(sizeof(pitch) == sizeof(CurrentPitch));
	__builtin_memcpy(&pitch, &CurrentPitch, sizeof(pitch));
	Put32(image, 0x54, pitch);
	Put32(image, 0x58, static_cast<unsigned>(unknown_58));
	Put32(image, 0x5C, static_cast<unsigned>(unknown_5C));
}

void RocketLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	MovingDestination = GetCoord(image, 0x18);
	MissionTimer.StartTime = static_cast<int>(Get32(image, 0x24));
	MissionTimer.Clock = static_cast<int>(Get32(image, 0x28));
	MissionTimer.TimeLeft = static_cast<int>(Get32(image, 0x2C));
	MissionRate = static_cast<int>(Get32(image, 0x30));
	TrailerTimer.StartTime = static_cast<int>(Get32(image, 0x34));
	TrailerTimer.Clock = static_cast<int>(Get32(image, 0x38));
	TrailerTimer.TimeLeft = static_cast<int>(Get32(image, 0x3C));
	MissionState = static_cast<int>(Get32(image, 0x40));
	unknown_44 = static_cast<int>(Get32(image, 0x44));
	CurrentSpeed = GetDouble(image, 0x48);
	unknown_bool_4C = image[0x50] != 0;
	SpawnerIsElite = image[0x51] != 0;
	unsigned const pitch = Get32(image, 0x54);
	__builtin_memcpy(&CurrentPitch, &pitch, sizeof(pitch));
	unknown_58 = static_cast<int>(Get32(image, 0x58));
	unknown_5C = static_cast<int>(Get32(image, 0x5C));
}
