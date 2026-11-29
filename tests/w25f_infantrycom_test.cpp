// The soldier's locomotor in infantry/infantryupdate.cpp is asked through
// the executable's interface holder: a soldier without one raises
// _com_issue_error(E_POINTER) (0x7DC720; ComSupport::ComError carrying
// 0x80004003 here, as ComHolder raises it) in the default build, where it
// used to be read through null; FIX InfantryNullLocomotor takes it as a
// locomotor that does not move. UpdatePanic asks it for a human player's
// standing soldier in a panic (Is_Moving through the holder, the check
// before it); UpdateMovement on Move asks it first of all (0x520F55 to
// 0x520F64). Run by qualified call on the wave 10a world's fake soldier
// (the rig of w21a_infantryupdate_test.cpp, cut down). Expected values by
// hand from the disassembly.
// VERIFIES 0x5200B0
// VERIFIES 0x520F40
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"

#include <cstdio>

using namespace W12n;

namespace {

// The soldier's slots the two bodies reach are recorders (as in
// w21a_infantryupdate_test.cpp).
struct Soldier : FakeInfantry
{
	bool IsArmed() const override { return false; }
	void Scatter(CoordStruct const &, bool, bool) override { ++Scatters; }
	void StopMoving() override { ++Stops; }
	void UpdatePosition(int) override {}
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return 0; }
	void RadarTrackingUpdate(bool) override {}
	int Scatters = 0;
	int Stops = 0;
};

struct Rig
{
	HouseClass House;
	HouseTypeClass Country;
	InfantryTypeClass Type;
	SequenceStruct Art;
	Soldier S;
};

// A human player's soldier at (5, 5), standing, guarding, with no
// locomotor.
void Arm(Rig & r)
{
	Unsorted::CurrentFrame = 97;
	Game::IsActive = false;
	SessionClass::Instance.GameMode = 0;
	r.House.ArrayIndex = 0;
	r.House.IsHumanPlayer = true;
	r.House.Type = &r.Country;
	r.Art = SequenceStruct{};
	r.Type.Sequence = &r.Art;
	r.Type.Fearless = false;
	r.Type.Fraidycat = false;
	r.Type.JumpJet = false;
	r.Type.ArrayIndex = 7;
	Soldier & s = r.S;
	s.Type = &r.Type;
	s.Owner = &r.House;
	s.Locomotor = nullptr;
	Place(s, Centre(5, 5));
	s.Health = 100;
	s.Destination = nullptr;
	s.Target = nullptr;
	s.Team = nullptr;
	s.CurrentMission = Mission::Guard;
	s.QueuedMission = Mission::None;
	s.PanicDurationLeft = 0;
	s.Crawling = false;
	s.IsFallingDown = false;
	s.SequenceAnim = Sequence::Ready;
	s.AnimsPlayed = 0;
	s.LastAnimPlayed = Sequence::Nothing;
	s.EnterIdles = 0;
	s.Scatters = 0;
	s.Stops = 0;
}

// Runs `body` and answers the HRESULT it raised, or 0 when none.
template<class Body>
long Raised(Body body)
{
	try {
		body();
	} catch (ComSupport::ComError const & error) {
		return error.Result;
	}
	return 0;
}

void TestPanic(Rig & r)
{
	Soldier & s = r.S;
	Arm(r);
	s.PanicDurationLeft = 60;
	long const result = Raised([&] { s.InfantryClass::UpdatePanic(); });
	if constexpr (Fixes::Enabled) {
		Check("panic, no locomotor: standing, down (FIX InfantryNullLocomotor)", result == 0
			&& s.AnimsPlayed == 1 && s.LastAnimPlayed == Sequence::Down && s.PanicDurationLeft == 59);
	} else {
		Check("panic, no locomotor: E_POINTER raised, the panic a frame shorter first", result == ComSupport::PointerError
			&& s.AnimsPlayed == 0 && s.PanicDurationLeft == 59);
	}
	// A destination answers before the locomotor is asked: both builds.
	Arm(r);
	s.PanicDurationLeft = 60;
	s.Destination = &s;
	long const going = Raised([&] { s.InfantryClass::UpdatePanic(); });
	Check("panic, a destination: not asked, not down", going == 0 && s.AnimsPlayed == 0);
	s.Destination = nullptr;
}

void TestMovement(Rig & r)
{
	Soldier & s = r.S;
	Arm(r);
	s.CurrentMission = Mission::Move;
	long const result = Raised([&] { s.InfantryClass::UpdateMovement(); });
	if constexpr (Fixes::Enabled) {
		Check("movement on Move, no locomotor: still, idle (FIX InfantryNullLocomotor)", result == 0
			&& s.EnterIdles == 1);
	} else {
		Check("movement on Move, no locomotor: E_POINTER raised before anything", result == ComSupport::PointerError
			&& s.EnterIdles == 0);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	Rig & rig = *new Rig; // never deleted
	TestPanic(rig);
	TestMovement(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
