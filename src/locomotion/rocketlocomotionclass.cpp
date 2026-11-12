#include "locomotion/rocketlocomotionclass.h"

#include "aircraft/aircraftclass.h"
#include "aircraft/aircrafttrackerclass.h"
#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "techno/technoclass.h"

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

// gamemd 0x6635C0 RocketLocomotionClass::~RocketLocomotionClass()
RocketLocomotionClass::~RocketLocomotionClass()
{
}

// gamemd 0x661F50 RocketLocomotionClass::Is_Moving()
bool RocketLocomotionClass::Is_Moving()
{
	return !IsZero(MovingDestination);
}

// gamemd 0x661F90 RocketLocomotionClass::Is_Moving_Now()
bool RocketLocomotionClass::Is_Moving_Now()
{
	return MissionState > 2 && MissionState < 6;
}

// gamemd 0x661FB0 RocketLocomotionClass::Destination()
CoordStruct RocketLocomotionClass::Destination()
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

// The function at 0x662240 is not in the ledger's function list; it is
// converted here (Pitch_To_Destination, named by behavior) without a marker.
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
	// The nose, BodyLength ahead along the heading and pitch: the
	// arithmetic of Position_After, which the executable has in line.
	CoordStruct where;
	Position_After(&where, rocket.BodyLength); // +0x28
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
void RocketLocomotionClass::Move_To(CoordStruct to)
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
Matrix3D RocketLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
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

// gamemd 0x6633D0 RocketLocomotionClass::GetClassID(CLSID *)
long RocketLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: B7B49766, 11D3E576, 1000D99B, E82F974B.
	*id = ClassID{0xB7B49766u, 0xE576, 0x11D3, {0x9B, 0xD9, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};
	return 0;
}

// gamemd 0x663410 RocketLocomotionClass::Load(IStream *)
long RocketLocomotionClass::Load(IStream * stream)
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
Layer RocketLocomotionClass::In_Which_Layer()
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
