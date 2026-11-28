// The online profile's destructors (wave 24b, upper range, fork A):
// PlayerProfile::~PlayerProfile, the plain one and the vtable's deleting
// one (the same body). A profile derived here notes its strings while
// they are still alive and that its own destructor ran; the profile is
// deleted through its base (the vtable's slot 0, as RefCounted::Release
// does at the last reference) and destroyed in place. Expected values by
// hand from the disassembly of 0x77A050 and 0x77B030.
#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "session/playerprofile.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Destroyed = 0;
std::string Seen;

struct Watched : PlayerProfile
{
	Watched(Wstring const & server, WideWstring const & date, WideWstring const & time)
		: PlayerProfile(server, 1, true, 2, 3, 4, 5, 6, 7, 8, 9, true, date, time)
	{
	}
	~Watched() override
	{
		Seen = Server.PeekBuffer();
		++Destroyed;
	}
};

// VERIFIES 0x77A050
// VERIFIES 0x77B030
void TestDestroy()
{
	Wstring const server("USA");
	WideWstring const date(u"Jan 1 2002");
	WideWstring const time(u"12:00");

	// The last reference let go: deleted through slot 0.
	RefCounted * const counted = new Watched(server, date, time);
	counted->RefCount = 1;
	counted->Release();
	Check("release: destroyed through the vtable", Destroyed == 1 && Seen == "USA");

	// Deleted through the base pointer.
	Destroyed = 0;
	Seen.clear();
	RefCounted * const based = new Watched(server, date, time);
	delete based;
	Check("delete through the base: destroyed", Destroyed == 1 && Seen == "USA");

	// The plain destructor in place: the strings gone with it, the
	// memory left alone.
	Destroyed = 0;
	alignas(Watched) unsigned char storage[sizeof(Watched)];
	auto * const placed = new (storage) Watched(server, date, time);
	Check("in place: the copies", std::strcmp(placed->Server.PeekBuffer(), "USA") == 0
		&& placed->Country == 3 && placed->MatchByRes);
	placed->~Watched();
	Check("in place: destroyed", Destroyed == 1);

	// The caller's strings untouched by the copies' destruction.
	Check("the originals kept", std::strcmp(server.PeekBuffer(), "USA") == 0);
}

} // namespace

int main()
{
	TestDestroy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w24u_a_profile_test: all passed\n");
	return 0;
}
