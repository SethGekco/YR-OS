// VERIFIES 0x645D20 (Quaternion::Assign, named by behavior)
// VERIFIES 0x6352D0 (PlanningNodeClass::SelectMembers, named by behavior)
// Two small functions. Expected values by hand from the disassembly.
#include "fakes.h"

#include "graphics/quaternion.h"
#include "planning/planningtokenclass.h"

#include <cstdio>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

void TestQuaternion()
{
	Quaternion target{9.0f, 9.0f, 9.0f, 9.0f};
	Quaternion const source{0.25f, -1.5f, 3.0f, 0.5f};
	Quaternion copy{7.0f, 7.0f, 7.0f, 7.0f};
	Quaternion * const answered = target.Assign(&copy, source);
	Check("assign: answers the result", answered == &copy);
	Check("assign: this quaternion", target.X == 0.25f && target.Y == -1.5f && target.Z == 3.0f && target.W == 0.5f);
	Check("assign: the copy", copy.X == 0.25f && copy.Y == -1.5f && copy.Z == 3.0f && copy.W == 0.5f);
	// Onto itself, with the result elsewhere.
	Quaternion again{};
	target.Assign(&again, target);
	Check("assign: from itself", again.X == 0.25f && again.W == 0.5f && target.Y == -1.5f);
}

// A techno whose selection only notes that it was asked; with `Refuses`
// it stays unselected.
struct Selectable : FakeTechno
{
	bool Select() override
	{
		++Asked;
		if (!Refuses) {
			IsSelected = true;
		}
		return !Refuses;
	}
	int Asked = 0;
	bool Refuses = false;
};

void TestSelectMembers()
{
	TechnoArrayGuard guard;
	static Selectable first;
	static Selectable second;
	static Selectable third;
	second.IsSelected = true;
	third.Refuses = true;
	PlanningMemberClass members[3];
	members[0].Owner = &first;
	members[1].Owner = &second;
	members[2].Owner = &third;
	PlanningNodeClass * const node = new PlanningNodeClass;
	for (PlanningMemberClass & member : members) {
		node->PlanningMembers.AddItem(&member);
	}

	node->SelectMembers();
	Check("select: an unselected owner is selected", first.Asked == 1 && first.IsSelected);
	Check("select: a selected one is not asked", second.Asked == 0 && second.IsSelected);
	Check("select: one that refuses is asked", third.Asked == 1 && !third.IsSelected);
	node->SelectMembers();
	Check("select: again, only the one still unselected", first.Asked == 1 && second.Asked == 0 && third.Asked == 2);

	// No members: nothing.
	PlanningNodeClass * const empty = new PlanningNodeClass;
	empty->SelectMembers();
	Check("select: an empty node", first.Asked == 1);
	// (The nodes are left alone: their destructor is the planning code's
	// own and wants members made by it.)
	node->PlanningMembers.Clear();
	first.IsSelected = false;
	second.IsSelected = false;
}

} // namespace

int main()
{
	TestQuaternion();
	TestSelectMembers();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
