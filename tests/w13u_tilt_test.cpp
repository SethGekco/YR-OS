// TechnoClass::vt_entry_41C (wave 13b, upper range): the frame's step of
// a body's tilt and rocking: sinking (tips 0.01 by the facing's eighth,
// only under pi/4), crashing (the rocking added, a BalloonHover type held
// within pi/4 except forward-up), and the ordinary step both ways (level
// without rocking, the swing back by 0.002 / 0.005, the pi/4 stop, the
// pi/10 forward stop of a foot crushing something, a direct rocker's
// FallBackCoefficient, a tipped body pushed the wrong way, the settle
// within 0.00002, the damage past pi, and the forward limit compared with
// the stored float while the sideways one is compared with the unrounded
// sum). Expected bits from a Python model of the disassembly with exact
// chopped arithmetic (/tmp/w13u/tilt_model.py, not kept); the damage
// arguments by hand.
// VERIFIES 0x70B570
#include "w12n_common.h"

#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/warheadtypeclass.h"

#include <cstdint>
#include <cstring>

using namespace W12n;

namespace {

float Bits(std::uint32_t bits)
{
	float value;
	std::memcpy(&value, &bits, sizeof(value));
	return value;
}

std::uint32_t Of(float value)
{
	std::uint32_t bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

struct Rig
{
	UnitTypeClass Type;
	WarheadTypeClass C4;
	FakeUnit Unit;
	FakeUnit Rocker;
};

struct Start
{
	std::uint32_t Side;
	std::uint32_t Forward;
	std::uint32_t RockSide;
	std::uint32_t RockForward;
};

struct Options
{
	bool Sinking = false;
	bool Crashing = false;
	bool Balloon = false;
	unsigned short Facing = 0;
	bool Linked = false;
	bool Crushing = false;
	float FallBack = 1.0f;
};

void Set(Rig & r, Start const & start, Options const & options)
{
	RulesClass::Instance->FallBackCoefficient = options.FallBack; // +0x18B8
	RulesClass::Instance->C4Warhead = &r.C4;
	r.Type.BalloonHover = options.Balloon;
	r.Type.Strength = 321;
	r.Unit.Type = &r.Type;
	r.Unit.IsSinking = options.Sinking;
	r.Unit.IsCrashing = options.Crashing;
	r.Unit.PrimaryFacing.ROT.Raw = 0; // Current() is the desired facing
	r.Unit.PrimaryFacing.DesiredFacing.Raw = options.Facing;
	r.Unit.DirectRockerLinkedUnit = options.Linked ? &r.Rocker : nullptr;
	r.Unit.IsCrushingSomething = options.Crushing;
	r.Unit.AngleRotatedSideways = Bits(start.Side);
	r.Unit.AngleRotatedForwards = Bits(start.Forward);
	r.Unit.RockingSidewaysPerFrame = Bits(start.RockSide);
	r.Unit.RockingForwardsPerFrame = Bits(start.RockForward);
	r.Unit.DamagesReceived = 0;
}

void Expect(Rig & r, char const * what, Start const & start, Options const & options, Start const & end,
	bool damaged = false)
{
	Set(r, start, options);
	r.Unit.vt_entry_41C();
	bool const ok = Of(r.Unit.AngleRotatedSideways) == end.Side && Of(r.Unit.AngleRotatedForwards) == end.Forward
		&& Of(r.Unit.RockingSidewaysPerFrame) == end.RockSide && Of(r.Unit.RockingForwardsPerFrame) == end.RockForward;
	if (!ok) {
		std::printf("  %s: side %08X fwd %08X rs %08X rf %08X\n", what, Of(r.Unit.AngleRotatedSideways),
			Of(r.Unit.AngleRotatedForwards), Of(r.Unit.RockingSidewaysPerFrame), Of(r.Unit.RockingForwardsPerFrame));
	}
	Check(what, ok);
	Check(damaged ? "damaged" : "not damaged", (r.Unit.DamagesReceived != 0) == damaged);
}

// 0.2, 0.8 / 0.3, 0.1, 0.1 (floats) for the sinking cases.
constexpr std::uint32_t F02 = 0x3E4CCCCD;
constexpr std::uint32_t F08 = 0x3F4CCCCD;
constexpr std::uint32_t F03 = 0x3E99999A;
constexpr std::uint32_t F01 = 0x3DCCCCCD;

void TestSinking(Rig & r)
{
	Options sink;
	sink.Sinking = true;
	sink.Facing = 0x4000; // eighth 2
	// At or past pi/4 either way: nothing.
	Expect(r, "sinking: 0.8 forward, still", {F02, F08, F01, F01}, sink, {F02, F08, F01, F01});
	Expect(r, "sinking: -0.8 forward, still", {F02, 0xBF4CCCCD, F01, F01}, sink, {F02, 0xBF4CCCCD, F01, F01});
	// Eighths 1-5 tip forward, 0, 6 and 7 back; nothing else moves.
	Expect(r, "sinking: eighth 2, +0.01", {F02, F03, F01, F01}, sink, {F02, 0x3E9EB852, F01, F01});
	sink.Facing = 0xA000; // eighth 5
	Expect(r, "sinking: eighth 5, +0.01", {F02, 0xBE99999A, F01, F01}, sink, {F02, 0xBE947AE1, F01, F01});
	sink.Facing = 0xF800; // eighth 0 (wrapped)
	Expect(r, "sinking: eighth 0, -0.01", {F02, F03, F01, F01}, sink, {F02, 0x3E947AE1, F01, F01});
	sink.Facing = 0xC000; // eighth 6
	Expect(r, "sinking: eighth 6, -0.01", {F02, F03, F01, F01}, sink, {F02, 0x3E947AE1, F01, F01});
}

void TestCrashing(Rig & r)
{
	Options crash;
	crash.Crashing = true;
	// 0.7 + 0.2 both ways; no clamp without BalloonHover.
	Expect(r, "crashing: rocking added", {0x3F333333, 0x3F333333, 0x3E4CCCCD, 0x3E4CCCCD}, crash,
		{0x3F666666, 0x3F666666, 0x3E4CCCCD, 0x3E4CCCCD});
	// A balloon: sideways capped at pi/4, forward not capped above.
	crash.Balloon = true;
	Expect(r, "crashing balloon: sideways capped", {0x3F333333, 0x3F333333, 0x3E4CCCCD, 0x3E4CCCCD}, crash,
		{0x3F490FDB, 0x3F666666, 0x3E4CCCCD, 0x3E4CCCCD});
	Expect(r, "crashing balloon: both held at -pi/4", {0xBF333333, 0xBF333333, 0xBE4CCCCD, 0xBE4CCCCD}, crash,
		{0xBF490FDB, 0xBF490FDB, 0xBE4CCCCD, 0xBE4CCCCD});
}

void TestStep(Rig & r)
{
	Options none;
	Expect(r, "no rocking: level", {0x3F000000, 0xBF000000, 0, 0}, none, {0, 0, 0, 0});
	// 0.1 + 0.05: sideways swings back 0.002 while still rising, forward
	// 0.005.
	Expect(r, "swing up", {F01, F01, 0x3D4CCCCD, 0x3D4CCCCD}, none, {0x3E199999, 0x3E199999, 0x3D449BA6, 0x3D3851EB});
	Expect(r, "swing back", {F01, F01, 0xBD4CCCCD, 0xBD4CCCCD}, none, {0x3D4CCCCD, 0x3D4CCCCD, 0xBD6147AE, 0xBD6147AE});
	Expect(r, "swing below", {0xBDCCCCCD, 0xBDCCCCCD, 0xBD4CCCCD, 0xBD4CCCCD}, none,
		{0xBE199999, 0xBE199999, 0xBD449BA6, 0xBD3851EB});
	Expect(r, "swing below, back", {0xBDCCCCCD, 0xBDCCCCCD, 0x3D4CCCCD, 0x3D4CCCCD}, none,
		{0xBD4CCCCD, 0xBD4CCCCD, 0x3D6147AE, 0x3D6147AE});
	// 0.00001 + 0.000001: not above 0.00002, so +0.005.
	Expect(r, "near level", {0x3727C5AC, 0x3727C5AC, 0x358637BD, 0x358637BD}, none,
		{0x37388CA3, 0x37388CA3, 0x3BA3DF6E, 0x3BA3DF6E});
	// 0.7 + 0.2 crosses pi/4: stopped there, the rocking 0 then -0.005.
	Expect(r, "stop at pi/4", {0x3F333333, 0x3F333333, 0x3E4CCCCD, 0x3E4CCCCD}, none,
		{0x3F490FDB, 0x3F490FDB, 0xBBA3D70A, 0xBBA3D70A});
	Expect(r, "stop at -pi/4", {0xBF333333, 0xBF333333, 0xBE4CCCCD, 0xBE4CCCCD}, none,
		{0xBF490FDB, 0xBF490FDB, 0x3BA3D70A, 0x3BA3D70A});
	// A foot crushing something stops forward at pi/10 (0.3 + 0.05).
	Options crushing;
	crushing.Crushing = true;
	Expect(r, "crushing: forward stop at pi/10", {F01, F03, 0x3D4CCCCD, 0x3D4CCCCD}, crushing,
		{0x3E199999, 0x3EA0D97C, 0x3D449BA6, 0xBBA3D70A});
	// Linked to a direct rocker: FallBackCoefficient 2.5 x 0.002 back, no
	// stop at pi/4.
	Options linked;
	linked.Linked = true;
	linked.FallBack = 2.5f;
	Expect(r, "linked", {F01, F01, 0x3D4CCCCD, 0x3D4CCCCD}, linked, {0x3E199999, 0x3E199999, 0x3D3851EB, 0x3D3851EB});
	Expect(r, "linked below", {0xBDCCCCCD, 0xBDCCCCCD, 0xBD4CCCCD, 0xBD4CCCCD}, linked,
		{0xBE199999, 0xBE199999, 0xBD3851EB, 0xBD3851EB});
	Expect(r, "linked: no stop", {0x3F333333, 0x3F333333, 0x3E4CCCCD, 0x3E4CCCCD}, linked,
		{0x3F666666, 0x3F666666, 0x3E47AE14, 0x3E47AE14});
	// Tipped past pi/2: pushed further by 0.002.
	Expect(r, "tipped", {0x40000000, 0x40000000, F01, F01}, none, {0x40066666, 0x40066666, 0x3DD0E560, 0x3DD0E560});
	Expect(r, "tipped below", {0xC0000000, 0xC0000000, 0xBDCCCCCD, 0xBDCCCCCD}, none,
		{0xC0066666, 0xC0066666, 0xBDD0E560, 0xBDD0E560});
	// 0.00003 - 0.00002 comes within 0.00002: levelled.
	Expect(r, "settle", {0x37FBA882, 0x37FBA882, 0xB7A7C5AC, 0xB7A7C5AC}, none, {0, 0, 0, 0});
	Expect(r, "settle below", {0xB7FBA882, 0xB7FBA882, 0x37A7C5AC, 0x37A7C5AC}, none, {0, 0, 0, 0});
	// The forward limit is compared with the stored float: 0.75 plus
	// (pi/4 - 0.75 + 2^-28) stores pi/4 exactly and is not past it, so
	// forward keeps its rocking (less 0.005); sideways the unrounded sum
	// is past it and stops.
	Expect(r, "limit: float forward, double sideways", {0x3F400000, 0x3F400000, 0x3D10FDB1, 0x3D10FDB1}, none,
		{0x3F490FDB, 0x3F490FDB, 0xBBA3D70A, 0x3CF9059F});
}

void TestDamage(Rig & r)
{
	Options none;
	// 3.1 + 0.1 sideways: past pi, destroyed by its Strength of C4.
	Expect(r, "past pi sideways", {0x40466666, 0, F01, 0}, none, {0x404CCCCC, 0, 0x3DD0E560, 0}, true);
	Check("damage: the Strength", r.Unit.LastDamage == 321);
	Check("damage: distance 0", r.Unit.LastDamageDistance == 0);
	Check("damage: the C4 warhead", r.Unit.LastDamageWarhead == &r.C4);
	Check("damage: no attacker", r.Unit.LastDamageAttacker == nullptr);
	Check("damage: defenses ignored", r.Unit.LastDamageIgnoredDefenses);
	Check("damage: passengers may escape", !r.Unit.LastDamagePreventedEscape);
	Check("damage: no house", r.Unit.LastDamageHouse == nullptr);
	Expect(r, "past -pi forward", {0, 0xC0466666, 0, 0xBDCCCCCD}, none, {0, 0xC04CCCCC, 0, 0xBDD0E560}, true);
}

// LIBRARY Delta4 (Phobos 0.4): a voxel unit flipped over (tipped past
// pi/2) is destroyed; gamemd lets a hit rocking it back stand it up.
void TestFlipped(Rig & r)
{
	Options none;
	auto damagedAfter = [&](Library::Id id, Start const & start) {
		Library::Clear();
		Library::Select(id);
		Set(r, start, none);
		r.Unit.vt_entry_41C();
		return r.Unit.DamagesReceived != 0;
	};
	// 2.0 sideways, rocked back at -0.3 a frame: 1.7 after the step.
	Start const back{0x40000000, 0, 0xBE99999A, 0};
	Check("flipped, delta3: stood back up, not damaged", !damagedAfter(Library::Id::Delta3, back));
	Check("flipped, delta4: destroyed", damagedAfter(Library::Id::Delta4, back) && r.Unit.LastDamage == 321
		&& r.Unit.LastDamageWarhead == &r.C4 && r.Unit.LastDamageIgnoredDefenses);
	// -2.0 forward, rocked back at 0.3 a frame.
	Start const forward{0, 0xC0000000, 0, 0x3E99999A};
	Check("flipped forward, delta3: not damaged", !damagedAfter(Library::Id::Delta3, forward));
	Check("flipped forward, delta4: destroyed", damagedAfter(Library::Id::Delta4, forward));
	// 0.7 rocking up by 0.2: stopped at pi/4, not flipped.
	Check("pi/4, delta4: not damaged", !damagedAfter(Library::Id::Delta4, Start{0x3F333333, 0, 0x3E4CCCCD, 0}));
	Library::Clear();
}

} // namespace

int main()
{
	static World theWorld;
	Rig & rig = *new Rig;
	TestSinking(rig);
	TestCrashing(rig);
	TestStep(rig);
	TestDamage(rig);
	TestFlipped(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
