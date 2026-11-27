// Wave 23u: the World Domination Tour's reference pointers (each rc_ptr<T>
// constructor and destructor that is a function of its own), the history,
// the turn states, the conflicts, the tour state's territories and the tour
// state's deleting destructor. The pointers are checked by the reference
// counts of what they hold (one reference taken by each constructor that
// assigns, one released by each destructor, exactly one release per
// destructor), the deleting forms also by the blocks alive: the program's
// operator new and delete are replaced to count them (as
// w22u_wdtstate_test does). Expected values by hand from wol/wdtrefs.cpp,
// wol/wdt.cpp, the pseudocode and the disassembly (the territory's
// defaults byte by byte from 0x76AAF0).

#include "wol/wdt.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace
{

int failures = 0;
int blocksAlive = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	++blocksAlive;
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block != nullptr) {
		++blocksAlive;
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr) {
		--blocksAlive;
		std::free(block);
	}
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace
{

using WorldDominationTour::Campaign;
using WorldDominationTour::CampaignProperties;
using WorldDominationTour::Conflict;
using WorldDominationTour::FlagGameOption;
using WorldDominationTour::GameOption;
using WorldDominationTour::History;
using WorldDominationTour::MapSizeGameOption;
using WorldDominationTour::State;
using WorldDominationTour::Territory;
using WorldDominationTour::ValueGameOption;

int released = 0;

// Anything reference-counted that counts its destruction: an rc_ptr's own
// functions only take and drop references, whatever the pointee's type.
struct Counted : RefCounted
{
	~Counted() override { ++released; }
};

int territoriesGone = 0;

// A tour state territory that counts its destruction.
struct TerritoryProbe : WDTTerritory
{
	~TerritoryProbe() override { ++territoriesGone; }
};

// A pointer's destructor through its deleting form: `delete` on the
// RefCountPtr base. The pointee is held by a second holder too, so exactly
// one reference goes; then the holder lets go and the pointee dies.
template<class P>
void Deleting(char const * what)
{
	char text[160];
	int const blocks = blocksAlive;
	int const gone = released;
	auto * const object = new Counted;
	RefCountPtr holder;
	holder.Assign(object);
	P * const pointer = new P;
	Check((std::snprintf(text, sizeof text, "%s: made empty", what), text), pointer->Pointer == nullptr);
	pointer->Assign(object);
	Check((std::snprintf(text, sizeof text, "%s: two references", what), text), object->RefCount == 2);
	RefCountPtr * const base = pointer;
	delete base;
	Check((std::snprintf(text, sizeof text, "%s: deleted, one reference released", what), text),
		object->RefCount == 1 && released == gone && blocksAlive == blocks + 1);
	holder.Assign(nullptr);
	Check((std::snprintf(text, sizeof text, "%s: the last reference", what), text),
		released == gone + 1 && blocksAlive == blocks);
}

// The same through the plain destructor (a pointer leaving its scope).
template<class P>
void Plain(char const * what)
{
	char text[160];
	int const gone = released;
	auto * const object = new Counted;
	RefCountPtr holder;
	holder.Assign(object);
	{
		P pointer;
		Check((std::snprintf(text, sizeof text, "%s: made empty", what), text), pointer.Pointer == nullptr);
		pointer.Assign(object);
		Check((std::snprintf(text, sizeof text, "%s: two references", what), text), object->RefCount == 2);
	}
	Check((std::snprintf(text, sizeof text, "%s: gone, one reference released", what), text),
		object->RefCount == 1 && released == gone);
	holder.Assign(nullptr);
	Check((std::snprintf(text, sizeof text, "%s: the last reference", what), text), released == gone + 1);
}

void TestPointers()
{
	// VERIFIES 0x765C70
	{
		rc_ptr<Conflict> conflict;
		Check("rc_ptr<Conflict>(): empty", conflict.Pointer == nullptr);
	}
	// VERIFIES 0x7670D0
	{
		rc_ptr<GameOption> option;
		Check("rc_ptr<GameOption>(): empty", option.Pointer == nullptr);
	}
	// VERIFIES 0x76A7C0
	{
		rc_ptr<Territory> territory;
		Check("rc_ptr<Territory>(): empty", territory.Pointer == nullptr);
	}
	// VERIFIES 0x76BC60
	{
		rc_ptr<WDTTerritory> territory;
		Check("rc_ptr<WDTTerritory>(): empty", territory.Pointer == nullptr);
	}

	// The copy of an option pointer: the same pointee, one more reference;
	// an empty one copies empty.
	// VERIFIES 0x766F70
	{
		int const gone = released;
		auto * const object = new Counted;
		rc_ptr<GameOption> first;
		first.Assign(object);
		{
			rc_ptr<GameOption> const copy(first);
			Check("rc_ptr<GameOption> copy: the same pointee", copy.Pointer == object && object->RefCount == 2);
			rc_ptr<GameOption> empty;
			rc_ptr<GameOption> const emptyCopy(empty);
			Check("rc_ptr<GameOption> copy of empty: empty", emptyCopy.Pointer == nullptr);
		}
		// VERIFIES 0x7668F0
		Check("rc_ptr<GameOption> copy gone: released once", object->RefCount == 1 && released == gone);
		first.Assign(nullptr);
		Check("rc_ptr<GameOption>: the last reference", released == gone + 1);
	}
	Plain<rc_ptr<GameOption>>("rc_ptr<GameOption> destructor");

	// The territory pointer from a reference-counted object.
	// VERIFIES 0x76B790
	{
		int const gone = released;
		auto * const object = new Counted;
		{
			rc_ptr<WDTTerritory> const held(object);
			Check("rc_ptr<WDTTerritory>(object): held", held.Pointer == object && object->RefCount == 1);
			rc_ptr<WDTTerritory> const none(static_cast<RefCounted *>(nullptr));
			Check("rc_ptr<WDTTerritory>(null): empty", none.Pointer == nullptr);
		}
		Check("rc_ptr<WDTTerritory>(object) gone: the object with it", released == gone + 1);
	}

	// VERIFIES 0x765710
	Deleting<rc_ptr<CampaignProperties>>("rc_ptr<CampaignProperties> deleting");
	// VERIFIES 0x765740
	Deleting<rc_ptr<History>>("rc_ptr<History> deleting");
	// VERIFIES 0x765790
	Deleting<rc_ptr<Campaign>>("rc_ptr<Campaign> deleting");
	// VERIFIES 0x7657C0
	Deleting<rc_ptr<State>>("rc_ptr<State> deleting");
	// VERIFIES 0x766930
	Deleting<rc_ptr<Conflict>>("rc_ptr<Conflict> deleting");
	// VERIFIES 0x766960
	Deleting<rc_ptr<ValueGameOption<unsigned char>>>("rc_ptr<ValueGameOption> deleting");
	// VERIFIES 0x766900
	Plain<rc_ptr<FlagGameOption>>("rc_ptr<FlagGameOption>");
	// VERIFIES 0x766990
	Deleting<rc_ptr<FlagGameOption>>("rc_ptr<FlagGameOption> deleting");
	// VERIFIES 0x766910
	Plain<rc_ptr<MapSizeGameOption>>("rc_ptr<MapSizeGameOption>");
	// VERIFIES 0x7669C0
	Deleting<rc_ptr<MapSizeGameOption>>("rc_ptr<MapSizeGameOption> deleting");
	// VERIFIES 0x767C50
	Deleting<rc_ptr<WDTState>>("rc_ptr<WDTState> deleting");
	// VERIFIES 0x769D90
	Deleting<rc_ptr<WorldDominationTour::Map>>("rc_ptr<Map> deleting");
	// VERIFIES 0x76F060
	Plain<rc_ptr<Territory>>("rc_ptr<Territory>");
}

// A tour state of four territories a turn and three turns:
//   turn 0: 0 1 2 3   (owners 1 2 3 0)
//   turn 1: 1 2 1 1
//   turn 2: 2 2 0 1
WDTState * Make_State()
{
	static unsigned char const rows[3][4] = {{0, 1, 2, 3}, {1, 2, 1, 1}, {2, 2, 0, 1}};
	auto * const state = new WDTState;
	state->unknown_20 = 4;
	state->unknown_24 = 3;
	state->Grid = static_cast<unsigned char **>(::operator new(3 * sizeof(unsigned char *)));
	for (int row = 0; row < 3; ++row) {
		state->Grid[row] = static_cast<unsigned char *>(::operator new(4));
		std::memcpy(state->Grid[row], rows[row], 4);
	}
	return state;
}

void TestHistory()
{
	int const blocks = blocksAlive;
	WDTState * const state = Make_State();
	rc_ptr<WDTState> holder;
	holder.Assign(state);

	// VERIFIES 0x767B70
	// VERIFIES 0x767BF0
	{
		History const history(holder);
		Check("history: the state held", history.StateRef.Pointer == state && state->RefCount == 2
			&& history.RefCount == 0);
	}
	Check("history gone: the state released", state->RefCount == 1);
	{
		rc_ptr<WDTState> nothing;
		History const empty(nothing);
		Check("history of nothing: empty", empty.StateRef.Pointer == nullptr);
	}

	// VERIFIES 0x767B00
	rc_ptr<History> made;
	int const beforeMake = blocksAlive;
	Check("history make: answers the result", History::Make(&made, holder) == &made);
	auto * const history = static_cast<History *>(made.Pointer);
	Check("history make: one block, one reference", history != nullptr && history->RefCount == 1
		&& history->StateRef.Pointer == state && state->RefCount == 2 && blocksAlive == beforeMake + 1);

	// VERIFIES 0x767BB0
	rc_ptr<State> turn;
	Check("history state: answers the result", history->Get_State(&turn, 1) == &turn);
	auto * const one = static_cast<State *>(turn.Pointer);
	Check("history state: turn 1's row", one != nullptr && one->RefCount == 1 && one->StateRef.Pointer == state
		&& one->Row == state->Grid[1] && state->RefCount == 3);
	Check("history state: turn 1's owners", one->Owner(0) == 2 && one->Owner(1) == 3 && one->Owner(2) == 2);
	rc_ptr<State> past;
	history->Get_State(&past, 3);
	Check("history state: past the turns, no row", past.Pointer != nullptr
		&& static_cast<State *>(past.Pointer)->Row == nullptr && state->RefCount == 4);
	past.Assign(nullptr);
	turn.Assign(nullptr);
	Check("history states gone", state->RefCount == 2);

	// VERIFIES 0x767C10
	made.Assign(nullptr);
	Check("history released: deleted, the state released", state->RefCount == 1 && blocksAlive == beforeMake);

	holder.Assign(nullptr);
	Check("history: the tour state freed", blocksAlive == blocks);
}

void TestState()
{
	int const blocks = blocksAlive;
	WDTState * const state = Make_State();
	rc_ptr<WDTState> holder;
	holder.Assign(state);

	// VERIFIES 0x76F560
	// VERIFIES 0x76F650
	{
		State const empty;
		Check("state(): empty", empty.StateRef.Pointer == nullptr && empty.Row == nullptr && empty.RefCount == 0);
		Check("state(): owns nothing", empty.Owner(0) == 0 && empty.Count(2) == 0 && empty.Count(3) == 0);
	}

	// VERIFIES 0x76F5A0
	{
		State const two(holder, 2);
		Check("state(2): row 2, the state held", two.Row == state->Grid[2] && two.StateRef.Pointer == state
			&& state->RefCount == 2);
		State const three(holder, 3);
		Check("state(3): turn = row count, no row", three.Row == nullptr && three.StateRef.Pointer == state
			&& state->RefCount == 3);
		State const huge(holder, 0xFFFFFFFFu);
		Check("state(-1): unsigned, no row", huge.Row == nullptr);
		rc_ptr<WDTState> nothing;
		State const none(nothing, 0);
		Check("state of nothing: no row", none.Row == nullptr && none.StateRef.Pointer == nullptr);
	}
	Check("states gone: the state released", state->RefCount == 1);

	// VERIFIES 0x76F600
	{
		State zero(holder, 0);
		Check("owner: 0 1 2 as 1 2 3", zero.Owner(0) == 1 && zero.Owner(1) == 2 && zero.Owner(2) == 3);
		Check("owner: another value 0", zero.Owner(3) == 0);
		Check("owner: past the territories 0", zero.Owner(4) == 0 && zero.Owner(0xFFFFFFFFu) == 0);
		state->unknown_20 = 2;
		Check("owner: the count read each call", zero.Owner(2) == 0 && zero.Owner(1) == 2);
		state->unknown_20 = 4;
		State two(holder, 2);
		Check("owner: turn 2", two.Owner(0) == 3 && two.Owner(1) == 3 && two.Owner(2) == 1 && two.Owner(3) == 2);
		// A row without the state: nothing.
		unsigned char * const row = zero.Row;
		zero.StateRef.Assign(nullptr);
		Check("owner: no state 0", zero.Owner(0) == 0 && zero.Count(2) == 0);
		zero.StateRef.Assign(state);
		zero.Row = nullptr;
		Check("owner: no row 0", zero.Owner(0) == 0 && zero.Count(2) == 0);
		zero.Row = row;
	}

	// VERIFIES 0x76F670
	{
		State const one(holder, 1); // 1 2 1 1
		Check("count: value 1 for owner 2", one.Count(2) == 3);
		Check("count: value 2 for owner 3", one.Count(3) == 1);
		Check("count: other owners 0", one.Count(1) == 0 && one.Count(0) == 0 && one.Count(4) == 0);
		State const two(holder, 2); // 2 2 0 1
		Check("count: turn 2", two.Count(2) == 1 && two.Count(3) == 2);
		state->unknown_20 = 3;
		Check("count: over the territory count only", one.Count(2) == 2 && two.Count(2) == 0);
		state->unknown_20 = 0;
		Check("count: no territories 0", one.Count(2) == 0 && one.Count(3) == 0);
		state->unknown_20 = 4;
	}

	// VERIFIES 0x76F470
	// VERIFIES 0x76F6C0
	{
		int const before = blocksAlive;
		rc_ptr<State> made;
		Check("state make: answers the result", State::Make(&made, holder, 0) == &made);
		auto * const turn = static_cast<State *>(made.Pointer);
		Check("state make: made and held", turn != nullptr && turn->RefCount == 1 && turn->Row == state->Grid[0]
			&& turn->StateRef.Pointer == state && state->RefCount == 2 && blocksAlive == before + 1);
		made.Assign(nullptr);
		Check("state released: deleted, the state released", state->RefCount == 1 && blocksAlive == before);
	}

	// VERIFIES 0x76F500
	{
		int const before = blocksAlive;
		rc_ptr<State> made;
		Check("state make(): answers the result", State::Make(&made) == &made);
		auto * const turn = static_cast<State *>(made.Pointer);
		Check("state make(): empty", turn != nullptr && turn->RefCount == 1 && turn->Row == nullptr
			&& turn->StateRef.Pointer == nullptr && blocksAlive == before + 1);
		made.Assign(nullptr);
		Check("state make(): freed", blocksAlive == before);
	}

	holder.Assign(nullptr);
	Check("states: the tour state freed", blocksAlive == blocks);
}

void TestConflict()
{
	int const blocks = blocksAlive;
	int const gone = territoriesGone;
	auto * const territory = new TerritoryProbe;
	rc_ptr<WDTTerritory> target;
	target.Assign(territory);

	// VERIFIES 0x765FD0
	// VERIFIES 0x766030
	{
		Conflict const conflict(target);
		Check("conflict: the target held", conflict.unknown_08.Pointer == territory && territory->RefCount == 2
			&& conflict.RefCount == 0);
		RefCountPtr empty;
		Conflict const none(empty);
		Check("conflict of nothing: empty", none.unknown_08.Pointer == nullptr);
	}
	Check("conflict gone: the target released once", territory->RefCount == 1 && territoriesGone == gone);

	// VERIFIES 0x765F60
	{
		int const before = blocksAlive;
		rc_ptr<Conflict> made;
		Check("conflict make: answers the result", Conflict::Make(&made, target) == &made);
		auto * const conflict = static_cast<Conflict *>(made.Pointer);
		Check("conflict make: made and held", conflict != nullptr && conflict->RefCount == 1
			&& conflict->unknown_08.Pointer == territory && territory->RefCount == 2 && blocksAlive == before + 1);
		made.Assign(nullptr);
		Check("conflict released: deleted, the target released", territory->RefCount == 1
			&& blocksAlive == before);
	}

	target.Assign(nullptr);
	Check("conflict: the territory freed", territoriesGone == gone + 1 && blocksAlive == blocks);
}

bool Defaults(WDTTerritory const & territory)
{
	unsigned char const triples[0x18] = {0, 100, 50, 0, 100, 50, 0, 100, 50, 0, 100, 50, 1, 100, 50, 0, 100, 50,
		0, 100, 50, 0, 100, 50};
	unsigned char const zeros[7] = {};
	return territory.Key == 0 && territory.unknown_0C == 0 && territory.UnitCount == 10 && territory.TechLevel == 10
		&& territory.unknown_10 == 10000 && territory.unknown_12 == 1 && territory.unknown_13 == 1
		&& territory.unknown_14 == 2 && std::memcmp(territory.unknown_15, zeros, 7) == 0
		&& territory.unknown_1C == 1 && territory.unknown_1D == 0 && territory.unknown_1E == 0
		&& std::memcmp(territory.unknown_1F, triples, sizeof triples) == 0 && territory.unknown_38 == -1
		&& territory.unknown_3C == -1;
}

void TestTerritory()
{
	// VERIFIES 0x76AAF0
	{
		WDTTerritory const territory;
		Check("wdt territory: no references", territory.RefCount == 0);
		Check("wdt territory: the defaults", Defaults(territory));
	}

	// VERIFIES 0x76AAB0
	{
		int const before = blocksAlive;
		rc_ptr<WDTTerritory> made;
		Check("wdt territory make: answers the result", WDTTerritory::Make(&made) == &made);
		auto * const territory = static_cast<WDTTerritory *>(made.Pointer);
		Check("wdt territory make: made and held", territory != nullptr && territory->RefCount == 1
			&& blocksAlive == before + 1 && Defaults(*territory));
		// Make into a pointer that holds one: the old one released.
		rc_ptr<WDTTerritory> again;
		again.Assign(territory);
		WDTTerritory::Make(&made);
		Check("wdt territory make again: the old one released", made.Pointer != territory
			&& territory->RefCount == 1 && blocksAlive == before + 2);
		again.Assign(nullptr);
		made.Assign(nullptr);
		Check("wdt territory make: freed", blocksAlive == before);
	}
}

void TestStateDestructor()
{
	// The deleting destructor through the last reference: the territories
	// released (the vector cleared), the blocks and the grid freed, the
	// state itself.
	// VERIFIES 0x76B6F0
	int const blocks = blocksAlive;
	int const gone = territoriesGone;
	auto * const kept = new TerritoryProbe;
	auto * const dropped = new TerritoryProbe;
	rc_ptr<WDTTerritory> outside;
	outside.Assign(kept);
	WDTState * const state = Make_State();
	state->unknown_08 = static_cast<unsigned char *>(::operator new(4));
	state->unknown_10 = static_cast<unsigned char *>(::operator new(4));
	state->Territories.SetCapacity(3, nullptr);
	state->Territories.Items[0].Assign(kept);
	state->Territories.Items[1].Assign(dropped);
	state->Territories.Count = 2;
	Check("state destructor: references", kept->RefCount == 2 && dropped->RefCount == 1);
	rc_ptr<WDTState> holder;
	holder.Assign(state);
	holder.Assign(nullptr);
	Check("state destructor: the territories released", kept->RefCount == 1 && territoriesGone == gone + 1);
	Check("state destructor: every block freed but the kept territory", blocksAlive == blocks + 1);
	outside.Assign(nullptr);
	Check("state destructor: all freed", blocksAlive == blocks && territoriesGone == gone + 2);
}

} // namespace

int main()
{
	TestPointers();
	TestHistory();
	TestState();
	TestConflict();
	TestTerritory();
	TestStateDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_wdtrefs: ok\n");
	return 0;
}
