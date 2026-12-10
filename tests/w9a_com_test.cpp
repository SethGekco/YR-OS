// VERIFIES 0x4B4D50 (interface holder release, first copy),
// VERIFIES 0x4B4D60 (interface holder release, second copy),
// VERIFIES 0x45AEA0 (IPersist holder assignment by query),
// VERIFIES 0x4AF800 (DriveLocomotionClass::Save),
// VERIFIES 0x4AF610 (DriveLocomotionClass::Piggyback_CLSID),
// VERIFIES 0x69EF10 (ShipLocomotionClass::Save),
// VERIFIES 0x69ED20 (ShipLocomotionClass::Piggyback_CLSID),
// VERIFIES 0x54B7E0 (JumpjetLocomotionClass::Save) and
// VERIFIES 0x54DB50 (JumpjetLocomotionClass::Piggyback_CLSID).
// Expected values worked out by hand from the pseudocode and the
// disassembly.
#include "fakes.h"

#include "platform/com.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Is(long result, unsigned expected)
{
	return static_cast<unsigned>(static_cast<int>(result)) == expected;
}

class Tape : public IStream
{
public:
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return 0; }
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long *) override
	{
		Sizes.push_back(count);
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Data.insert(Data.end(), bytes, bytes + count);
		return 7; // a success that is not 0
	}
	std::vector<unsigned char> Data;
	std::vector<unsigned long> Sizes;
};

// A locomotor that does not answer for IPersist or IPersistStream.
struct Mute : FakeLocomotion
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		if (Platform_SameId(interfaceId, IID_IPersist) || Platform_SameId(interfaceId, IID_IPersistStream)) {
			*out = nullptr;
			return static_cast<long>(static_cast<int>(0x80004002u));
		}
		return FakeLocomotion::QueryInterface(interfaceId, out);
	}
};

void TestHolders()
{
	LocomotionClass * holder = nullptr;
	LocomotionClass::ReleaseHolder(&holder);
	Check("release: an empty holder", holder == nullptr);
	FakeLocomotion held;
	held.RefCount = 3;
	holder = &held;
	LocomotionClass::ReleaseHolder(&holder);
	Check("release: one reference less, the pointer stays", held.RefCount == 2 && holder == &held);

	// Assignment by asking for IPersist.
	FakeLocomotion source;
	source.RefCount = 4;
	LocomotionClass * from = &source;
	Check("assign: the answer of the query", Is(LocomotionClass::AssignPersist(&holder, &from), 0));
	Check("assign: the old one is released, the new one referenced", held.RefCount == 1 && holder == &source
		&& source.RefCount == 5);
	from = nullptr;
	Check("assign: no source is E_NOINTERFACE", Is(LocomotionClass::AssignPersist(&holder, &from), 0x80004002u));
	Check("assign: no source empties the holder", holder == nullptr && source.RefCount == 4);
	Check("assign: no source, empty holder", Is(LocomotionClass::AssignPersist(&holder, &from), 0x80004002u) && holder == nullptr);
	Mute mute;
	mute.RefCount = 9;
	from = &mute;
	holder = &source;
	Check("assign: a refused query is the answer", Is(LocomotionClass::AssignPersist(&holder, &from), 0x80004002u));
	Check("assign: a refused query empties the holder", holder == nullptr && source.RefCount == 3 && mute.RefCount == 9);
	from = &source;
	Check("assign: into an empty holder", Is(LocomotionClass::AssignPersist(&holder, &from), 0) && holder == &source
		&& source.RefCount == 4);
}

// `Real` is the game class whose bodies are called by their qualified
// names (the fakes' own Save and Piggyback_CLSID are recorders).
template<class Top, class Real, class Under>
void TestPiggyback(char const * name)
{
	Top top;
	top.RefCount = 10;
	Under under;
	under.RefCount = 10;
	ClassID own{};
	top.GetClassID(&own);
	ClassID below{};
	under.GetClassID(&below);

	// Save without a locomotor underneath: the base's part (four bytes of
	// id, Size() bytes of image), one zero byte; the base's answer.
	Tape tape;
	long result = top.Real::Save(&tape, 1);
	bool ok = Is(result, 7) && tape.Sizes.size() == 3 && tape.Sizes[0] == 4
		&& tape.Sizes[1] == static_cast<unsigned long>(top.Size()) && tape.Sizes[2] == 1 && tape.Data.back() == 0;
	ok = ok && top.Saves == 0;
	// A stream that is missing: the base's E_POINTER, nothing more.
	ok = ok && Is(top.Real::Save(nullptr, 1), 0x80004003u);
	// With one underneath: a one, its class id (16 bytes), then its own
	// Save (the fake's recorder, which answers 0).
	top.Piggybackee = &under;
	Tape second;
	result = top.Real::Save(&second, 0);
	ok = ok && Is(result, 0) && second.Sizes.size() == 4 && second.Sizes[2] == 1 && second.Sizes[3] == 16
		&& second.Data[second.Data.size() - 17] == 1 && under.Saves == 1 && under.RefCount == 10;
	if (ok) {
		unsigned char const * const id = second.Data.data() + second.Data.size() - 16;
		unsigned const first = static_cast<unsigned>(id[0]) | static_cast<unsigned>(id[1]) << 8
			| static_cast<unsigned>(id[2]) << 16 | static_cast<unsigned>(id[3]) << 24;
		ok = first == below.Data1 && static_cast<unsigned short>(id[4] | id[5] << 8) == below.Data2
			&& static_cast<unsigned short>(id[6] | id[7] << 8) == below.Data3 && std::memcmp(id + 8, below.Data4, 8) == 0;
	}
	// One that does not answer for IPersistStream: nothing to save,
	// E_INVALIDARG from the shim.
	Mute mute;
	mute.RefCount = 10;
	top.Piggybackee = &mute;
	Tape third;
	result = top.Real::Save(&third, 0);
	ok = ok && Is(result, 0x80070057u) && third.Sizes.size() == 3 && third.Data.back() == 1 && mute.RefCount == 10;
	top.Piggybackee = nullptr;
	if (!ok) {
		std::printf("FAIL %s: Save\n", name);
		++failures;
	}

	// Piggyback_CLSID.
	ClassID answer{};
	ok = Is(top.Real::Piggyback_CLSID(nullptr), 0x80004003u);
	ok = ok && Is(top.Real::Piggyback_CLSID(&answer), 0) && Platform_SameId(answer, own) && top.RefCount == 10;
	top.Piggybackee = &under;
	answer = ClassID{};
	ok = ok && Is(top.Real::Piggyback_CLSID(&answer), 0) && Platform_SameId(answer, below) && under.RefCount == 10
		&& top.RefCount == 10;
	top.Piggybackee = &mute;
	ok = ok && Is(top.Real::Piggyback_CLSID(&answer), 0x80004005u) && mute.RefCount == 10;
	top.Piggybackee = nullptr;
	if (!ok) {
		std::printf("FAIL %s: Piggyback_CLSID\n", name);
		++failures;
	}
}

} // namespace

int main()
{
	TestHolders();
	TestPiggyback<FakeDrive, DriveLocomotionClass, FakeJumpjet>("drive");
	TestPiggyback<FakeShip, ShipLocomotionClass, FakeDrive>("ship");
	TestPiggyback<FakeJumpjet, JumpjetLocomotionClass, FakeShip>("jumpjet");
	if (failures == 0) {
		std::printf("w9a_com_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
