// The World Domination Tour's reference pointers, history, turn states,
// conflicts and state territories (wave 23u; WDTCamp.cpp and WDTState.cpp
// in the executable): the small functions around the campaign.

#include "wol/wdt.h"

#include <new>

using WorldDominationTour::Conflict;
using WorldDominationTour::History;
using WorldDominationTour::State;

// ---------------------------------------------------------------------------
// The reference pointers' own functions (wol/wdt.h lists their vtables).
// Each constructor is RefCountPtr's (0x65D430) and the vtable store; each
// destructor the vtable store and RefCountPtr's (0x65D460); a deleting
// destructor then operator delete (0x7C8B3D) when bit 0 of its argument
// is set.

// gamemd 0x765C70 rc_ptr<WorldDominationTour::Conflict>::rc_ptr() (?)
template<>
rc_ptr<Conflict>::rc_ptr() : RefCountPtr()
{
}

// gamemd 0x7670D0 rc_ptr<WorldDominationTour::GameOption>::rc_ptr() (?)
template<>
rc_ptr<WorldDominationTour::GameOption>::rc_ptr() : RefCountPtr()
{
}

// gamemd 0x766F70 rc_ptr<WorldDominationTour::GameOption>::rc_ptr(rc_ptr<WorldDominationTour::GameOption> const &) (?)
template<>
rc_ptr<WorldDominationTour::GameOption>::rc_ptr(rc_ptr const & other) : RefCountPtr()
{
	Assign(other.Pointer); // 0x65D480
}

// gamemd 0x76A7C0 rc_ptr<WorldDominationTour::Territory>::rc_ptr() (?)
template<>
rc_ptr<WorldDominationTour::Territory>::rc_ptr() : RefCountPtr()
{
}

// gamemd 0x76BC60 rc_ptr<WDTTerritory>::rc_ptr() (?)
// The items' constructor of DynamicVectorClass<rc_ptr<WDTTerritory>>::
// SetCapacity (0x76BA70).
template<>
rc_ptr<WDTTerritory>::rc_ptr() : RefCountPtr()
{
}

// gamemd 0x76B790 rc_ptr<WDTTerritory>::rc_ptr(RefCounted *) (?)
// The packet's territory reader (0x76B180, not converted) calls it.
template<>
rc_ptr<WDTTerritory>::rc_ptr(RefCounted * object) : RefCountPtr()
{
	Assign(object); // 0x65D480
}

// gamemd 0x765710 rc_ptr<WorldDominationTour::CampaignProperties>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<WorldDominationTour::CampaignProperties>::~rc_ptr()
{
}

// gamemd 0x765740 rc_ptr<WorldDominationTour::History>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<History>::~rc_ptr()
{
}

// gamemd 0x765790 rc_ptr<WorldDominationTour::Campaign>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<WorldDominationTour::Campaign>::~rc_ptr()
{
}

// gamemd 0x7657C0 rc_ptr<WorldDominationTour::State>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<State>::~rc_ptr()
{
}

// gamemd 0x766930 rc_ptr<WorldDominationTour::Conflict>::~rc_ptr() (deleting) (?)
// gamemd 0x765BB0 rc_ptr<WorldDominationTour::Conflict>::~rc_ptr() (vector deleting) (?)
// (The vector deleting destructor: with bit 1 of its argument the count
// before the array is read and each element destroyed last to first,
// then the block from the count on freed with bit 0; delete[] here.)
template<>
rc_ptr<Conflict>::~rc_ptr()
{
}

// gamemd 0x766960 rc_ptr<WorldDominationTour::ValueGameOption<unsigned char>>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<WorldDominationTour::ValueGameOption<unsigned char>>::~rc_ptr()
{
}

// gamemd 0x766900 rc_ptr<WorldDominationTour::FlagGameOption>::~rc_ptr() (?)
// gamemd 0x766990 rc_ptr<WorldDominationTour::FlagGameOption>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<WorldDominationTour::FlagGameOption>::~rc_ptr()
{
}

// gamemd 0x766910 rc_ptr<WorldDominationTour::MapSizeGameOption>::~rc_ptr() (?)
// gamemd 0x7669C0 rc_ptr<WorldDominationTour::MapSizeGameOption>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<WorldDominationTour::MapSizeGameOption>::~rc_ptr()
{
}

// gamemd 0x7668F0 rc_ptr<WorldDominationTour::GameOption>::~rc_ptr() (?)
// gamemd 0x767010 rc_ptr<WorldDominationTour::GameOption>::~rc_ptr() (vector deleting) (?)
template<>
rc_ptr<WorldDominationTour::GameOption>::~rc_ptr()
{
}

// gamemd 0x767C50 rc_ptr<WDTState>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<WDTState>::~rc_ptr()
{
}

// gamemd 0x769D90 rc_ptr<WorldDominationTour::Map>::~rc_ptr() (deleting) (?)
template<>
rc_ptr<WorldDominationTour::Map>::~rc_ptr()
{
}

// gamemd 0x76F060 rc_ptr<WorldDominationTour::Territory>::~rc_ptr() (?)
// gamemd 0x76A610 rc_ptr<WorldDominationTour::Territory>::~rc_ptr() (vector deleting) (?)
// (The vector deleting forms, vtables 0x7F7024 and 0x7F71C4, as
// rc_ptr<Conflict>'s 0x765BB0: delete[] here.)
template<>
rc_ptr<WorldDominationTour::Territory>::~rc_ptr()
{
}

// ---------------------------------------------------------------------------
// The history and the turn states.

// gamemd 0x767B70 WorldDominationTour::History::History(rc_ptr<WDTState> const &) (?)
History::History(rc_ptr<WDTState> const & state)
{
	// RefCounted's part (count 0), StateRef made (0x65D430, 0x7F70EC).
	StateRef.Assign(state.Pointer); // 0x65D480
}

// gamemd 0x767BF0 WorldDominationTour::History::~History() (?)
// gamemd 0x767C10 WorldDominationTour::History::~History() (deleting) (?)
History::~History()
{
	// The vtable store (0x7F70DC); StateRef by its own destructor (0x7F70EC
	// stored, 0x65D460); then RefCounted's (0x65D660).
}

// gamemd 0x767B00 WorldDominationTour::History::Make(rc_ptr<WorldDominationTour::History> *, rc_ptr<WDTState> const &) (?)
rc_ptr<History> * History::Make(rc_ptr<History> * result, rc_ptr<WDTState> const & state)
{
	History * const history = new (std::nothrow) History(state); // 0x7C8E17, 0x10 bytes; the constructor in line
	result->Assign(history); // 0x65D430, 0x7F6F74, 0x65D480
	return result;
}

// gamemd 0x767BB0 WorldDominationTour::History::Get_State(rc_ptr<WorldDominationTour::State> *, unsigned) const (?)
rc_ptr<State> * History::Get_State(rc_ptr<State> * result, unsigned turn) const
{
	State::Make(result, StateRef, turn); // 0x76F470: `result` ECX, this + 0x08 EDX
	return result;
}

// gamemd 0x76F560 WorldDominationTour::State::State() (?)
State::State()
{
	// RefCounted's part, StateRef made empty (0x65D430, 0x7F70EC), Row 0.
}

// gamemd 0x76F5A0 WorldDominationTour::State::State(rc_ptr<WDTState> const &, unsigned) (?)
State::State(rc_ptr<WDTState> const & state, unsigned turn)
{
	StateRef.Assign(state.Pointer); // 0x65D480
	Row = nullptr;
	auto const * const tour = static_cast<WDTState const *>(StateRef.Pointer); // +0x0C
	if (tour != nullptr && turn < static_cast<unsigned>(tour->unknown_24)) { // +0x24, unsigned
		Row = tour->Grid[turn]; // +0x44
	}
}

// gamemd 0x76F650 WorldDominationTour::State::~State() (?)
// gamemd 0x76F6C0 WorldDominationTour::State::~State() (deleting) (?)
State::~State()
{
	// The vtable store (0x7F7314); StateRef by its own destructor (0x7F70EC
	// stored, 0x65D460); then RefCounted's (0x65D660). Row is the state's.
}

// gamemd 0x76F470 WorldDominationTour::State::Make(rc_ptr<WorldDominationTour::State> *, rc_ptr<WDTState> const &, unsigned) (?)
rc_ptr<State> * State::Make(rc_ptr<State> * result, rc_ptr<WDTState> const & state, unsigned turn)
{
	State * const made = new (std::nothrow) State(state, turn); // 0x7C8E17, 0x14 bytes; 0x76F5A0 in line
	result->Assign(made); // 0x65D430, 0x7F6F2C, 0x65D480
	return result;
}

// gamemd 0x76F500 WorldDominationTour::State::Make(rc_ptr<WorldDominationTour::State> *) (?)
rc_ptr<State> * State::Make(rc_ptr<State> * result)
{
	State * const made = new (std::nothrow) State; // 0x14 bytes; 0x76F560 in line
	result->Assign(made);
	return result;
}

// gamemd 0x76F600 WorldDominationTour::State::Owner(unsigned) const (?)
int State::Owner(unsigned territory) const
{
	auto const * const tour = static_cast<WDTState const *>(StateRef.Pointer); // +0x0C
	if (tour == nullptr || Row == nullptr) { // +0x10
		return 0;
	}
	if (territory >= static_cast<unsigned>(tour->unknown_20)) { // +0x20, unsigned
		return 0;
	}
	switch (Row[territory]) {
	case 0:
		return 1;
	case 1:
		return 2;
	case 2:
		return 3;
	default:
		return 0;
	}
}

// gamemd 0x76F670 WorldDominationTour::State::Count(int) const (?)
int State::Count(int owner) const
{
	auto const * const tour = static_cast<WDTState const *>(StateRef.Pointer);
	if (tour == nullptr || Row == nullptr) {
		return 0;
	}
	int count = 0;
	unsigned char const * cell = Row;
	for (int left = tour->unknown_20; left != 0; --left) { // +0x20, counted down to 0
		unsigned char const value = *cell++;
		if ((value == 1 && owner == 2) || (value == 2 && owner == 3)) {
			++count;
		}
	}
	return count;
}

// ---------------------------------------------------------------------------
// The conflicts and the state's territories.

// gamemd 0x765FD0 WorldDominationTour::Conflict::Conflict(RefCountPtr const &) (?)
Conflict::Conflict(RefCountPtr const & target)
{
	// RefCounted's part (count 0), unknown_08 made (0x65D430, 0x7EBFA4).
	unknown_08.Assign(target.Pointer); // 0x65D480
}

// (The destructor 0x766030 and its deleting form 0x7667A0 are in
// wol/wdt.cpp.)

// gamemd 0x765F60 WorldDominationTour::Conflict::Make(rc_ptr<WorldDominationTour::Conflict> *, RefCountPtr const &) (?)
rc_ptr<Conflict> * Conflict::Make(rc_ptr<Conflict> * result, RefCountPtr const & target)
{
	Conflict * const conflict = new (std::nothrow) Conflict(target); // 0x7C8E17, 0x10 bytes; 0x765FD0 in line
	result->Assign(conflict); // 0x65D430, 0x7F6F34, 0x65D480
	return result;
}

// gamemd 0x76AAF0 WDTTerritory::WDTTerritory() (?)
WDTTerritory::WDTTerritory()
{
	// RefCounted's part (count 0), the vtable 0x7F7220 and the fields'
	// defaults (wol/wdt.h).
}

// gamemd 0x76AAB0 WDTTerritory::Make(rc_ptr<WDTTerritory> *) (?)
rc_ptr<WDTTerritory> * WDTTerritory::Make(rc_ptr<WDTTerritory> * result)
{
	WDTTerritory * const territory = new (std::nothrow) WDTTerritory; // 0x7C8E17, 0x40 bytes; 0x76AAF0
	result->Assign(territory); // 0x65D430, 0x7EBFA4, 0x65D480
	return result;
}

// gamemd 0x767BD0 WorldDominationTour::History::Has_State(unsigned) const (?)
bool History::Has_State(unsigned turn) const
{
	WDTState const * const state = static_cast<WDTState const *>(StateRef.Pointer); // +0x0C
	return state != nullptr && turn < static_cast<unsigned>(state->unknown_24); // +0x24
}
