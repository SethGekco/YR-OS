// InfantryClass slot 318 (wave 21a, foundation pass): a jumpjet soldier
// lands to walk. Expected values by hand from the disassembly of 0x521EB0.
// The walking locomotor is made through the platform's class registry (a
// recording WalkLocomotionClass registered under the walker's id); the
// soldier's own locomotor is a real JumpjetLocomotionClass. Reference
// counts are followed by hand: the jumpjet keeps one (the walker's, taken
// by Begin_Piggyback, for the soldier's let go), the walker ends with one
// (the soldier's).
// VERIFIES 0x521EB0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "locomotion/walklocomotionclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"

#include <cstdio>

using namespace W10a;

namespace {

int made = 0;
int gone = 0;

// The walker as the registry makes it: counts itself and records where it
// is sent.
struct Walker : WalkLocomotionClass
{
	~Walker() override { ++gone; }
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		Last = to;
	}
	int Moves = 0;
	CoordStruct Last{0, 0, 0};
};

long MakeWalker(ClassID const & interfaceId, void ** out)
{
	Walker * const walker = new Walker;
	++made;
	long const result = walker->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete walker;
	}
	return result;
}

ClassID const WalkID{0x4A582744u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

void Register(bool walker)
{
	Platform_ClearComClasses();
	if (walker) {
		Platform_RegisterComClass(WalkID, MakeWalker);
	}
	made = 0;
	gone = 0;
}

// A soldier of `type` with a fresh jumpjet locomotor (one reference, the
// soldier's) heading for `cell`.
JumpjetLocomotionClass * Ready(FakeInfantry & soldier, InfantryTypeClass & type, CellClass * cell)
{
	JumpjetLocomotionClass * const jumpjet = new JumpjetLocomotionClass;
	jumpjet->RefCount = 1;
	soldier.Type = &type;
	soldier.Locomotor = jumpjet;
	soldier.Destination = cell;
	soldier.PathDirections[0] = -1;
	return jumpjet;
}

void TestRefused(InfantryTypeClass & jumper, InfantryTypeClass & walkerType, CellClass & cell)
{
	Register(true);
	{
		// Not a JumpJet type: nothing asked, nothing made.
		FakeInfantry soldier;
		JumpjetLocomotionClass * const jumpjet = Ready(soldier, walkerType, &cell);
		Check("not a jumpjet type: false", !soldier.InfantryClass::vt_entry_4F8() && soldier.Locomotor == jumpjet && made == 0);
	}
	{
		// A path of four steps: the flight goes on.
		FakeInfantry soldier;
		JumpjetLocomotionClass * const jumpjet = Ready(soldier, jumper, &cell);
		int const four[5] = {0, 1, 2, 3, -1};
		for (int i = 0; i < 5; ++i) {
			soldier.PathDirections[i] = four[i];
		}
		Check("four steps: false", !soldier.InfantryClass::vt_entry_4F8() && soldier.Locomotor == jumpjet && made == 0);
		// The count stops at 8 as well as at -1.
		soldier.PathDirections[2] = 8;
		Check("8 ends the count (two steps): changed over", soldier.InfantryClass::vt_entry_4F8() && made == 1);
	}
	if constexpr (Fixes::Enabled) {
		// Without a destination the path is not counted; the executable
		// then reads the null destination (a fault): FIX
		// InfantryLandNoDestination does not send the walker.
		Register(true);
		FakeInfantry soldier;
		Ready(soldier, jumper, nullptr);
		int const four[5] = {0, 1, 2, 3, -1};
		for (int i = 0; i < 5; ++i) {
			soldier.PathDirections[i] = four[i];
		}
		Check("no destination, a long path: changed over (fix)", soldier.InfantryClass::vt_entry_4F8() && made == 1);
		Walker * const walker = static_cast<Walker *>(static_cast<WalkLocomotionClass *>(soldier.Locomotor));
		Check("no destination: the walker is not sent (fix)", walker->Moves == 0);
	}
	Register(true);
	{
		// A walking soldier (its locomotor is no jumpjet): false.
		FakeInfantry soldier;
		soldier.Type = &jumper;
		LocomotionClass * walker = nullptr;
		LocomotionClass::CreateInstance(&walker, &WalkID, nullptr, 7);
		soldier.Locomotor = walker;
		soldier.Destination = &cell;
		Check("a walker already: false", !soldier.InfantryClass::vt_entry_4F8() && soldier.Locomotor == walker && made == 1);
	}
	Register(true);
	{
		// A jumpjet already carrying a locomotor: false, nothing made.
		FakeInfantry soldier;
		JumpjetLocomotionClass * const jumpjet = Ready(soldier, jumper, &cell);
		JumpjetLocomotionClass * const under = new JumpjetLocomotionClass;
		under->RefCount = 1;
		jumpjet->Piggybackee = under; // the jumpjet's reference
		Check("already piggybacking: false", !soldier.InfantryClass::vt_entry_4F8() && soldier.Locomotor == jumpjet
			&& made == 0 && jumpjet->RefCount == 1);
	}
	if constexpr (Fixes::Enabled) {
		// No locomotor: E_POINTER in the executable; FIX
		// InfantryNullLocomotor answers false.
		FakeInfantry soldier;
		soldier.Type = &jumper;
		soldier.Destination = &cell;
		Check("no locomotor: false (fix)", !soldier.InfantryClass::vt_entry_4F8() && soldier.Locomotor == nullptr
			&& made == 0);
	}
	if constexpr (Fixes::Enabled) {
		// No walker can be made: a COM error in the executable; FIX
		// InfantryLandNoWalker answers false, the jumpjet kept.
		Register(false);
		FakeInfantry soldier;
		JumpjetLocomotionClass * const jumpjet = Ready(soldier, jumper, &cell);
		Check("no walker: false, the jumpjet kept (fix)", !soldier.InfantryClass::vt_entry_4F8()
			&& soldier.Locomotor == jumpjet && jumpjet->RefCount == 1);
	}
}

void TestChangeOver(InfantryTypeClass & jumper, CellClass & cell)
{
	Register(true);
	FakeInfantry soldier;
	JumpjetLocomotionClass * const jumpjet = Ready(soldier, jumper, &cell);
	int const three[4] = {2, 2, 2, -1};
	for (int i = 0; i < 4; ++i) {
		soldier.PathDirections[i] = three[i];
	}
	Check("three steps: changed over", soldier.InfantryClass::vt_entry_4F8());
	Walker * const walker = static_cast<Walker *>(static_cast<WalkLocomotionClass *>(soldier.Locomotor));
	Check("one walker made, now the soldier's", made == 1 && soldier.Locomotor != jumpjet && walker != nullptr);
	Check("the walker is linked to the soldier", walker->LinkedTo == &soldier && walker->Owner == &soldier);
	Check("the jumpjet rides on the walker", walker->Piggybackee == jumpjet && jumpjet->RefCount == 1);
	Check("the walker has one reference (the soldier's)", walker->RefCount == 1);
	Check("the path's first step cleared", soldier.PathDirections[0] == -1 && soldier.PathDirections[1] == 2);
	CoordStruct where;
	cell.GetCoords(&where);
	Check("the walker heads for the destination", walker->Moves == 1 && walker->Last.X == where.X && walker->Last.Y == where.Y
		&& walker->Last.Z == where.Z);
	// Again: the walker is no jumpjet.
	Check("again: false", !soldier.InfantryClass::vt_entry_4F8() && made == 1);
}

} // namespace

int main()
{
	RulesToTheEnd(); // infantry types die announcing themselves to the rules (0x524D70)
	static World world;
	static InfantryTypeClass jumper;
	jumper.JumpJet = true; // +0xD94
	static InfantryTypeClass walkerType;
	CellClass & cell = world.At(6, 7);
	TestRefused(jumper, walkerType, cell);
	TestChangeOver(jumper, cell);
	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_infantryjump: all passed\n");
	return 0;
}
