// The wave 24w out-of-line template copies of the online lists: the
// server list's growth (a list below its capacity is left; a full one gets
// twice the count, at least 10, the servers copied and the rest zeroed)
// and the connection vector's (int, T *) constructor (no capacity: no
// block; a buffer given: used, not owned; none: a block of its own).
// Expected values by hand from the pseudocode.
// VERIFIES 0x7AED40
// VERIFIES 0x7AECD0
#include "runtime/lowervectors.h"
#include "runtime/vectorclass.h"
#include "wol/lists.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	WOL::List<WOL::TServer> servers;
	Check("empty list grows", servers.Grow() && servers.Capacity == 10 && servers.Count == 0 && servers.Items != nullptr);
	bool zero = true;
	for (int i = 0; i < 10; ++i) {
		zero = zero && servers.Items[i].gametype == 0 && servers.Items[i].name[0] == 0;
	}
	Check("new block zeroed", zero);
	Check("room left: not grown", !servers.Grow() && servers.Capacity == 10);
	for (int i = 0; i < 10; ++i) {
		WOL::TServer server{};
		server.gametype = i + 1;
		std::snprintf(server.name, sizeof server.name, "s%d", i);
		servers.Insert(server, servers.Count);
	}
	Check("full after ten", servers.Count == 10 && servers.Capacity == 10);
	Check("full list grows to twice the count", servers.Grow() && servers.Capacity == 20 && servers.Count == 10);
	bool kept = true;
	for (int i = 0; i < 10; ++i) {
		char name[8];
		std::snprintf(name, sizeof name, "s%d", i);
		kept = kept && servers.Items[i].gametype == i + 1 && std::strcmp(servers.Items[i].name, name) == 0;
	}
	Check("servers copied", kept);
	Check("the rest zeroed", servers.Items[10].gametype == 0 && servers.Items[19].name[0] == 0);
	::operator delete(static_cast<void *>(servers.Items));
	servers.Items = nullptr;
	servers.Count = 0;
	servers.Capacity = 0;

	{
		VectorClass<tConnInfoStruct *> none(0, nullptr);
		Check("no capacity: no block", none.Items == nullptr && none.Capacity == 0 && none.IsInitialized
			&& !none.IsAllocated);
	}
	{
		tConnInfoStruct * buffer[3] = {};
		VectorClass<tConnInfoStruct *> given(3, buffer);
		Check("buffer used, not owned", given.Items == buffer && given.Capacity == 3 && !given.IsAllocated);
		given.Items = nullptr;
		given.Capacity = 0;
	}
	{
		VectorClass<tConnInfoStruct *> own(4, nullptr);
		Check("own block", own.Items != nullptr && own.Capacity == 4 && own.IsAllocated && own.IsInitialized);
	}

	if (failures == 0) {
		std::printf("w24w_wollists: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
