// The interface holders' own bodies (wave 20b, lower range): the
// operator->, the release, the construction by QueryInterface for
// IPersist and the assignment. Expected values by hand from the
// disassembly of 0x45A050, 0x45A160, 0x5233D0 and 0x523370. The
// locomotors count their references (the real LocomotionClass AddRef /
// Release); one answers every query with a scripted failure.
#include "fakes.h"

#include "locomotion/locomotionclass.h"
#include "runtime/comerror.h"
#include "runtime/comholder.h"
#include "runtime/fixes.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// Answers every query with `Failure` and nothing.
struct Refuser : FakeLocomotion
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		(void)interfaceId;
		++Queries;
		*out = nullptr;
		return Failure;
	}
	long Failure = static_cast<long>(0x80004002u);
	int Queries = 0;
};

} // namespace

int main()
{
	FakeLocomotion & held = *new FakeLocomotion; // never deleted
	held.RefCount = 5;

	// VERIFIES 0x45A050
	LocomotionClass * holder = &held;
	Check("Get: what the holder holds", ComHolder::Get(&holder) == &held);
	holder = nullptr;
	// An empty holder raises E_POINTER (0x7DC720): the throw is caught here.
	long raised = 0;
	try {
		(void)ComHolder::Get(&holder);
	} catch (ComSupport::ComError const & error) {
		raised = error.Result;
	}
	Check("Get: an empty holder raises E_POINTER", raised == ComSupport::PointerError);

	// The same body again at 0x4E02C0 (FootClass::Load's copy).
	// VERIFIES 0x45A160
	// VERIFIES 0x4E02C0
	holder = &held;
	ComHolder::Release(&holder);
	Check("Release: one reference less, the pointer kept", held.RefCount == 4 && holder == &held);
	holder = nullptr;
	ComHolder::Release(&holder);
	Check("Release: an empty holder, nothing", holder == nullptr && held.RefCount == 4);

	// VERIFIES 0x5233D0
	// The source holds a locomotor: it answers IPersist with itself and a
	// reference more; the holder, emptied first (not released), takes it.
	FakeLocomotion & old = *new FakeLocomotion; // never deleted
	old.RefCount = 3;
	LocomotionClass * made = &old;
	LocomotionClass * source = &held;
	Check("Construct: answers the holder", ComHolder::Construct_Persist(&made, &source) == &made);
	Check("Construct: holds the source's object with a reference more", made == &held && held.RefCount == 5);
	Check("Construct: what the holder had is not released", old.RefCount == 3);

	// An empty source: the holder just emptied.
	made = &old;
	source = nullptr;
	ComHolder::Construct_Persist(&made, &source);
	Check("Construct: empty source, empty holder", made == nullptr && old.RefCount == 3);

	// A refusal with E_NOINTERFACE: the holder stays empty, nothing raised.
	Refuser & refuser = *new Refuser; // never deleted
	refuser.RefCount = 1;
	source = &refuser;
	made = &old;
	ComHolder::Construct_Persist(&made, &source);
	Check("Construct: refused, empty", made == nullptr && refuser.Queries == 1 && refuser.RefCount == 1);
	// Any other failure is raised (0x7DC720) once the holder is emptied:
	// the throw is caught here.
	refuser.Failure = static_cast<long>(0x80004005u);
	made = &old;
	if constexpr (Fixes::Enabled) {
		// FIX ComPersistQueryRaise: not raised, the holder empty.
		ComHolder::Construct_Persist(&made, &source);
		Check("Construct: another failure, empty (fix)", made == nullptr && refuser.Queries == 2);
	} else {
		raised = 0;
		try {
			ComHolder::Construct_Persist(&made, &source);
		} catch (ComSupport::ComError const & error) {
			raised = error.Result;
		}
		Check("Construct: another failure raised, the holder empty", raised == static_cast<long>(0x80004005u)
			&& made == nullptr && refuser.Queries == 2);
	}

	// VERIFIES 0x523370
	// Assignment: the new one referenced, the old one released; the same
	// one again changes nothing.
	FakeLocomotion & first = *new FakeLocomotion;  // never deleted
	FakeLocomotion & second = *new FakeLocomotion; // never deleted
	first.RefCount = 2;
	second.RefCount = 1;
	LocomotionClass * slot = &first;
	Check("Assign: answers the holder", ComHolder::Assign(&slot, &second) == &slot);
	Check("Assign: the new one held and referenced, the old one released", slot == &second && second.RefCount == 2
		&& first.RefCount == 1);
	ComHolder::Assign(&slot, &second);
	Check("Assign: the same one, nothing", slot == &second && second.RefCount == 2);
	ComHolder::Assign(&slot, nullptr);
	Check("Assign: null, the old one released", slot == nullptr && second.RefCount == 1);
	slot = nullptr;
	ComHolder::Assign(&slot, &first);
	Check("Assign: into an empty holder", slot == &first && first.RefCount == 2);

	if (failures == 0) {
		std::printf("w20l_comholder: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
