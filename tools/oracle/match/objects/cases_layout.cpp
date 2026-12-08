// The layout the headers give the executable's globals: no two may share a
// byte. An overlap is a header error (a size or an address wrong), and the
// method cases' globals sync would write one over the other. (A reference
// global that is a part of an object global, an alias, Visit_Globals leaves
// out: Fields::Reference.)
#include "prototypes.h"

#include <algorithm>
#include <type_traits>
#include <cstdio>
#include <vector>

using namespace Match;

MATCH(0, "the globals' layout (no two overlap)", 1)
{
	std::vector<Fields::Placed> all;
	Fields::Collect collect{all};
	Fields::Visit_Globals(collect);
	std::stable_sort(all.begin(), all.end(), [](Fields::Placed const & a, Fields::Placed const & b) { return a.Address < b.Address; });
	int overlaps = 0;
	std::size_t reach = 0; // the range reaching furthest so far
	for (std::size_t i = 1; i < all.size(); ++i) {
		Fields::Placed const & before = all[reach];
		Fields::Placed const & here = all[i];
		if (here.Address + here.Size > before.Address + before.Size)
			reach = i;
		if (before.Name != here.Name && before.Address + before.Size > here.Address) {
			char theirs[96], ours[160];
			std::snprintf(theirs, sizeof theirs, "%s at 0x%X", here.Name, here.Address);
			std::snprintf(ours, sizeof ours, "%s at 0x%X runs to 0x%X", before.Name, before.Address,
				before.Address + before.Size);
			if (overlaps++ < 3)
				c.Differ("overlap", theirs, ours);
			std::printf("    overlap: %s; %s\n", ours, theirs);
		}
	}
	c.Note("%u ranges, %d overlaps", static_cast<unsigned>(all.size()), overlaps);
}

// Last (the highest address): the polymorphic classes the runs' objects
// held whose vtables the executable's RTTI does not name as GCC does (a
// class in a namespace here, or not one there); their images got none.
MATCH(0xFFFFFFFF, "the classes the RTTI does not name (their images got no vtable)", 1)
{
	if (c.Run != 0)
		return;
	for (std::string const & name : Fields::Vtable_Misses()) {
		std::printf("    no vtable: %s\n", name.c_str());
		c.Differ("no vtable", "(none)", name);
	}
}
