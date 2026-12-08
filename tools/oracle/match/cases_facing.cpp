// FacingClass (src/facing/facingclass.cpp) against the executable. The
// class is 0x18 bytes in both: DesiredFacing +0x00, StartFacing +0x04,
// RotationTimer +0x08 (StartTime, Clock, TimeLeft), ROT +0x14. The timer
// reads the frame counter: the executable's (0xA8ED84) and ours
// (Unsorted::CurrentFrame) are set alike for each run.
#include "match.h"

#include <new>

#include "facing/facingclass.h"
#include "game/globals.h"

using Match::Thiscall;

namespace {

static_assert(sizeof(FacingClass) == 0x18);

int & Their_Frame() { return Match::Global<int>(0xA8ED84); }

void Set_Frame(Match::Context & c)
{
	int const frame = c.Random.Chance(80) ? c.Random.Range(0, 200000) : c.Random.AnyInt();
	Their_Frame() = frame;
	Unsorted::CurrentFrame = frame;
	c.Note("frame %d", frame);
}

unsigned short Any_Facing(Match::Context & c)
{
	switch (c.Random.Range(0, 3)) {
	case 0: return static_cast<unsigned short>(c.Random.Range(0, 7) << 13);
	case 1: return static_cast<unsigned short>(c.Random.Range(0, 255) << 8);
	default: return static_cast<unsigned short>(c.Random.Bits());
	}
}

// A facing as the game has one: rates as SetROT makes them (a type's ROT,
// clipped at 127, low byte times 256), a timer stopped or started at or
// before the frame, the start and desired facings anywhere.
void Any_Facing_State(Match::Context & c, unsigned char (&bytes)[0x18])
{
	FacingClass f;
	f.DesiredFacing.Raw = Any_Facing(c);
	f.DesiredFacing.Padding = static_cast<unsigned short>(c.Random.Chance(70) ? 0 : c.Random.Bits());
	f.StartFacing.Raw = c.Random.Chance(20) ? f.DesiredFacing.Raw : Any_Facing(c);
	f.StartFacing.Padding = static_cast<unsigned short>(c.Random.Chance(70) ? 0 : c.Random.Bits());
	int const frame = Unsorted::CurrentFrame;
	f.RotationTimer.StartTime = c.Random.Chance(20) ? -1 : c.Random.Chance(80) ? frame - c.Random.Range(0, 300) : c.Random.AnyInt();
	f.RotationTimer.Clock = static_cast<int>(c.Random.Bits());
	f.RotationTimer.TimeLeft = c.Random.Chance(80) ? c.Random.Range(0, 300) : c.Random.AnyInt();
	int const rate = c.Random.Chance(85) ? c.Random.Range(-3, 140) : c.Random.AnyInt();
	f.ROT.Raw = c.Random.Chance(90) ? static_cast<unsigned short>(((rate >= 0x7F ? 0x7F : rate) & 0xFF) << 8)
								   : static_cast<unsigned short>(c.Random.AnyShort());
	f.ROT.Padding = static_cast<unsigned short>(c.Random.Chance(70) ? 0 : c.Random.Bits());
	std::memcpy(bytes, &f, sizeof bytes);
	c.Note("desired %u, start %u, timer {%d, %d}, ROT %d", f.DesiredFacing.Raw, f.StartFacing.Raw, f.RotationTimer.StartTime,
		f.RotationTimer.TimeLeft, static_cast<short>(f.ROT.Raw));
}

// Both sides' objects, alike.
struct Pair
{
	alignas(4) unsigned char Theirs[0x18];
	FacingClass Ours;

	explicit Pair(Match::Context & c)
	{
		Set_Frame(c);
		Any_Facing_State(c, Theirs);
		std::memcpy(static_cast<void *>(&Ours), Theirs, sizeof Theirs);
	}

	// The object after the call, but for the timer's clock word (+0x0C),
	// which SetDesired and SetCurrent fill with a stack word of the
	// executable's.
	void Compare(Match::Context & c, bool clock = true)
	{
		unsigned char mine[0x18];
		std::memcpy(mine, &Ours, sizeof mine);
		if (!clock) {
			std::memset(Theirs + 0x0C, 0, 4);
			std::memset(mine + 0x0C, 0, 4);
		}
		c.Expect_Bytes("object", Theirs, mine, sizeof mine);
	}
};

DirStruct Blank_Dir()
{
	DirStruct d;
	d.Raw = 0xA5A5;
	d.Padding = 0xA5A5;
	return d;
}

} // namespace

// The constructors write the facing and ROT words (not their padding words)
// and leave the timer's clock word alone; ours zero those as the
// language's default member initializers do. What the executable leaves
// there is what the memory held before: only the words it writes are
// compared.
namespace {

void Compare_Constructed(Match::Context & c, Pair & p)
{
	unsigned char mine[0x18];
	std::memcpy(mine, &p.Ours, sizeof mine);
	for (int at : {0x02, 0x03, 0x06, 0x07, 0x0C, 0x0D, 0x0E, 0x0F, 0x16, 0x17})
		p.Theirs[at] = mine[at] = 0;
	c.Expect_Bytes("object", p.Theirs, mine, sizeof mine);
}

} // namespace

MATCH(0x4C91C0, "FacingClass::FacingClass()")
{
	Pair p(c);
	if (!c.Theirs([&] { Thiscall<void *>(0x4C91C0, p.Theirs); }) || !c.Ours([&] { new (&p.Ours) FacingClass(); }))
		return;
	Compare_Constructed(c, p);
}

MATCH(0x4C91E0, "FacingClass::FacingClass(int)")
{
	Pair p(c);
	int const rate = c.Random.Chance(70) ? c.Random.Range(-5, 300) : c.Random.AnyInt();
	c.Note("rate %d", rate);
	if (!c.Theirs([&] { Thiscall<void *>(0x4C91E0, p.Theirs, rate); }) || !c.Ours([&] { new (&p.Ours) FacingClass(rate); }))
		return;
	Compare_Constructed(c, p);
}

MATCH(0x4C9680, "FacingClass::SetROT")
{
	Pair p(c);
	int const rate = c.Random.Chance(70) ? c.Random.Range(-5, 300) : c.Random.AnyInt();
	c.Note("rate %d", rate);
	if (!c.Theirs([&] { Thiscall<void>(0x4C9680, p.Theirs, rate); }) || !c.Ours([&] { p.Ours.SetROT(rate); }))
		return;
	p.Compare(c);
}

MATCH(0x4C93D0, "FacingClass::Current", 5000)
{
	Pair p(c);
	DirStruct theirs = Blank_Dir(), ours = Blank_Dir();
	if (!c.Theirs([&] { Thiscall<DirStruct *>(0x4C93D0, p.Theirs, &theirs); }) || !c.Ours([&] { ours = p.Ours.Current(); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4C9470, "FacingClass::GetDesired")
{
	Pair p(c);
	DirStruct theirs = Blank_Dir(), ours = Blank_Dir();
	if (!c.Theirs([&] { Thiscall<DirStruct *>(0x4C9470, p.Theirs, &theirs); }) || !c.Ours([&] { p.Ours.GetDesired(&ours); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4C9480, "FacingClass::IsRotating", 3000)
{
	Pair p(c);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x4C9480, p.Theirs); }) || !c.Ours([&] { ours = p.Ours.IsRotating(); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4C94B0, "FacingClass::IsRotatingCW", 3000)
{
	Pair p(c);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x4C94B0, p.Theirs); }) || !c.Ours([&] { ours = p.Ours.IsRotatingCW(); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4C94F0, "FacingClass::IsRotatingCCW", 3000)
{
	Pair p(c);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x4C94F0, p.Theirs); }) || !c.Ours([&] { ours = p.Ours.IsRotatingCCW(); }))
		return;
	c.Expect("result", theirs, ours);
}

// The result's padding word: when the facing does not turn, the
// executable's is the high half of the object's address (the `push ecx`
// slot it stores whole); only Raw is compared.
MATCH(0x4C9530, "FacingClass::Remaining", 5000)
{
	Pair p(c);
	DirStruct theirs = Blank_Dir(), ours = Blank_Dir();
	if (!c.Theirs([&] { Thiscall<DirStruct *>(0x4C9530, p.Theirs, &theirs); }) || !c.Ours([&] { p.Ours.Remaining(&ours); }))
		return;
	c.Expect("Raw", theirs.Raw, ours.Raw);
}

// The padding word is the high half of the argument's address on both
// sides: one argument for both.
MATCH(0x4C95D0, "FacingClass::Difference", 5000)
{
	Pair p(c);
	DirStruct other;
	other.Raw = Any_Facing(c);
	other.Padding = static_cast<unsigned short>(c.Random.Bits());
	c.Note("other %u", other.Raw);
	DirStruct theirs = Blank_Dir(), ours = Blank_Dir();
	if (!c.Theirs([&] { Thiscall<DirStruct *>(0x4C95D0, p.Theirs, &theirs, &other); })
		|| !c.Ours([&] { p.Ours.Difference(&ours, other); }))
		return;
	c.Expect("result", theirs, ours);
}

// The timer's clock word gets a stack word of the executable's: not
// compared.
MATCH(0x4C9220, "FacingClass::SetDesired", 5000)
{
	Pair p(c);
	DirStruct facing;
	facing.Raw = c.Random.Chance(15) ? reinterpret_cast<DirStruct const *>(p.Theirs)->Raw : Any_Facing(c);
	facing.Padding = static_cast<unsigned short>(c.Random.Chance(50) ? 0 : c.Random.Bits());
	c.Note("to %u", facing.Raw);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x4C9220, p.Theirs, &facing); }) || !c.Ours([&] { ours = p.Ours.SetDesired(facing); }))
		return;
	c.Expect("result", theirs, ours);
	p.Compare(c, false);
}

MATCH(0x4C9300, "FacingClass::SetCurrent", 5000)
{
	Pair p(c);
	DirStruct facing;
	facing.Raw = c.Random.Chance(15) ? reinterpret_cast<DirStruct const *>(p.Theirs)->Raw : Any_Facing(c);
	facing.Padding = static_cast<unsigned short>(c.Random.Chance(50) ? 0 : c.Random.Bits());
	c.Note("to %u", facing.Raw);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x4C9300, p.Theirs, &facing); }) || !c.Ours([&] { ours = p.Ours.SetCurrent(facing); }))
		return;
	c.Expect("result", theirs, ours);
	p.Compare(c, false);
}
