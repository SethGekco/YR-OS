#include "techno/technoclass.h"

#include "abstract/abstractclass.h"
#include "foot/footclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

namespace {

// The x87 compare as the code tests its flags: C0 ("below") is set for
// less or unordered, C0 or C3 ("at most") for less, equal or unordered,
// C3 ("level") for equal or unordered.
bool Below(double a, double b)
{
	return !(a >= b);
}

bool AtMost(double a, double b)
{
	return !(a > b);
}

bool Level(double a, double b)
{
	return !(a < b) && !(a > b);
}

// The float constants: pi/4 (0x7EF8F8), -pi/4 (0x7F4E74), pi/2
// (0x7E897C), -pi/2 (0x7E8980), pi (0x7F4E60), -pi (0x7F4E5C), pi/10
// (0x7F4E64) and 0.002 (0x7F4E70).
constexpr float QuarterPi = 0.785398185253143310546875f;
constexpr float HalfPi = 1.57079637050628662109375f;
constexpr float Pi = 3.1415927410125732421875f;
constexpr float CrushLimit = 0.3141592741012573242187500f;
constexpr float Step = 0.0020000000949949026f;
// The doubles: 0.00002 (0x7EC0B0), -0.00002 (0x7F4E78), 0.01 (0x7E3808)
// and 0.0050000002374872565 (0x7F4E68, not the float 0.005).
constexpr double Settled = 2e-05;
constexpr double Tip = 0.01;
constexpr double Fall = 0.0050000002374872565;

// FallBackCoefficient x 0.002, as the code multiplies it each time.
double FallBack()
{
	return FPU::Chop_Multiply(RulesClass::Instance->FallBackCoefficient, Step); // +0x18B8
}

} // namespace

// gamemd 0x70B570 TechnoClass::vt_entry_41C()
// From the disassembly (the x87 runs at 53 bits, chopping; runtime/fpu.h):
// every sum is chopped to double and stored chopped to float.
void TechnoClass::vt_entry_41C()
{
	// Read before anything else: whether the sideways tilt is more than
	// 0.00002 from level, either way.
	double const sideways = AngleRotatedSideways; // +0x328
	bool const sidewaysAbove = !AtMost(sideways, Settled);
	bool const sidewaysBelow = Below(sideways, -Settled);

	if (IsSinking) { // +0x3CD
		double forwards = AngleRotatedForwards; // +0x32C
		if (Below(forwards, 0.0)) {
			forwards = -forwards;
		}
		if (!Below(forwards, QuarterPi)) {
			return;
		}
		// The eighth of the circle the body faces (0x4C93D0). The original
		// reads the whole DirStruct dword; the padding cannot reach the
		// three bits kept.
		DirStruct const facing = PrimaryFacing.Current(); // +0x388
		unsigned const eighth = (((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1) & 7;
		if (eighth != 0 && eighth <= 5) {
			AngleRotatedForwards = FPU::Chop_To_Float(FPU::Chop_Add(AngleRotatedForwards, Tip));
		} else {
			AngleRotatedForwards = FPU::Chop_To_Float(FPU::Chop_Subtract(AngleRotatedForwards, Tip));
		}
		return;
	}

	if (IsCrashing) { // +0x425
		AngleRotatedForwards = FPU::Chop_To_Float(FPU::Chop_Add(RockingForwardsPerFrame, AngleRotatedForwards)); // +0x334
		AngleRotatedSideways = FPU::Chop_To_Float(FPU::Chop_Add(RockingSidewaysPerFrame, AngleRotatedSideways)); // +0x330
		if (!GetTechnoType()->BalloonHover) { // slot 33; +0xD6A
			return;
		}
		if (AtMost(AngleRotatedForwards, -QuarterPi)) {
			AngleRotatedForwards = -QuarterPi;
		}
		if (AtMost(AngleRotatedSideways, -QuarterPi)) {
			AngleRotatedSideways = -QuarterPi;
		}
		// The forward tilt has no upper bound here (quirk kept).
		if (!Below(AngleRotatedSideways, QuarterPi)) {
			AngleRotatedSideways = QuarterPi;
		}
		return;
	}

	// Sideways.
	bool tipped = !AtMost(sideways, HalfPi) || Below(sideways, -HalfPi);
	bool const linked = DirectRockerLinkedUnit != nullptr; // +0x2A8
	if (Level(RockingSidewaysPerFrame, 0.0)) {
		AngleRotatedSideways = 0.0f;
	} else {
		float const before = AngleRotatedSideways;
		// The limits are compared with the unrounded sum.
		double const sum = FPU::Chop_Add(RockingSidewaysPerFrame, before);
		AngleRotatedSideways = FPU::Chop_To_Float(sum);
		if (!AtMost(sum, QuarterPi) && !linked && !tipped && Below(before, QuarterPi)) {
			AngleRotatedSideways = QuarterPi;
			RockingSidewaysPerFrame = 0.0f;
		} else if (Below(sum, -QuarterPi) && !linked && !tipped && !AtMost(before, -QuarterPi)) {
			AngleRotatedSideways = -QuarterPi;
			RockingSidewaysPerFrame = 0.0f;
		}
		double const rocking = RockingSidewaysPerFrame;
		double next = 0.0;
		if (sidewaysAbove) {
			if (tipped) {
				next = FPU::Chop_Add(rocking, Step);
			} else if (linked) {
				next = FPU::Chop_Subtract(rocking, FallBack());
			} else if (!AtMost(rocking, 0.0)) {
				next = FPU::Chop_Subtract(rocking, Step);
			} else {
				next = FPU::Chop_Subtract(rocking, Fall);
			}
		} else {
			if (tipped) {
				next = FPU::Chop_Subtract(rocking, Step);
			} else if (linked) {
				next = FPU::Chop_Add(FallBack(), rocking);
			} else if (Below(rocking, 0.0)) {
				next = FPU::Chop_Add(rocking, Step);
			} else {
				next = FPU::Chop_Add(rocking, Fall);
			}
		}
		RockingSidewaysPerFrame = FPU::Chop_To_Float(next);
	}
	if ((sidewaysAbove && Below(AngleRotatedSideways, Settled))
		|| (sidewaysBelow && !AtMost(AngleRotatedSideways, -Settled))) {
		RockingSidewaysPerFrame = 0.0f;
		AngleRotatedSideways = 0.0f;
	}

	// Forward: the same, but for the limit (pi/10 for a foot crushing
	// something), the limits compared with the stored tilt, and the
	// rocking's sign never asked.
	double const forwards = AngleRotatedForwards;
	bool const forwardsAbove = !AtMost(forwards, Settled);
	bool const forwardsBelow = Below(forwards, -Settled);
	tipped = !AtMost(forwards, HalfPi) || Below(forwards, -HalfPi);
	if (Level(RockingForwardsPerFrame, 0.0)) {
		AngleRotatedForwards = 0.0f;
	} else {
		float const before = AngleRotatedForwards;
		float const sum = FPU::Chop_To_Float(FPU::Chop_Add(RockingForwardsPerFrame, before));
		AngleRotatedForwards = sum;
		float limit = QuarterPi;
		// An inlined cast to FootClass (the original first tests `this` for
		// null, which it cannot be).
		if ((AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0 // +0x14
			&& static_cast<FootClass const *>(this)->IsCrushingSomething) { // +0x6B5
			limit = CrushLimit;
		}
		if (!AtMost(sum, limit) && !linked && !tipped && Below(before, limit)) {
			AngleRotatedForwards = limit;
			RockingForwardsPerFrame = 0.0f;
		} else if (Below(sum, -limit) && !linked && !tipped && !AtMost(before, -limit)) {
			AngleRotatedForwards = -limit;
			RockingForwardsPerFrame = 0.0f;
		}
		double const rocking = RockingForwardsPerFrame;
		double next = 0.0;
		if (forwardsAbove) {
			if (tipped) {
				next = FPU::Chop_Add(rocking, Step);
			} else if (linked) {
				next = FPU::Chop_Subtract(rocking, FallBack());
			} else {
				next = FPU::Chop_Subtract(rocking, Fall);
			}
		} else {
			if (tipped) {
				next = FPU::Chop_Subtract(rocking, Step);
			} else if (linked) {
				next = FPU::Chop_Add(FallBack(), rocking);
			} else {
				next = FPU::Chop_Add(rocking, Fall);
			}
		}
		RockingForwardsPerFrame = FPU::Chop_To_Float(next);
	}
	if ((forwardsAbove && Below(AngleRotatedForwards, Settled))
		|| (forwardsBelow && !AtMost(AngleRotatedForwards, -Settled))) {
		RockingForwardsPerFrame = 0.0f;
		AngleRotatedForwards = 0.0f;
	}

	// Tipped past pi either way: destroyed. LIBRARY Delta4 (Phobos 0.4):
	// flipped over, past pi/2 either way.
	if (!AtMost(AngleRotatedSideways, Pi) || Below(AngleRotatedSideways, -Pi)
		|| !AtMost(AngleRotatedForwards, Pi) || Below(AngleRotatedForwards, -Pi)
		|| (Library::Points && Library::Delta4::Flipped_Over(this))) {
		int damage = GetTechnoType()->Strength; // slot 33; +0xA0
		ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91; +0xFA8
	}
}
