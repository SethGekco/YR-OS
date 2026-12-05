#pragma once

// Element types of vector instantiations in 0x401000-0x4FFFFF that the tree
// has no other use for yet (wave 15b, lower range); lowervectors.cpp holds
// the instantiations.

// A COM connection point's sink record (RTTI tagCONNECTDATA, 8 bytes): the
// sink's interface and the cookie it was advised under. The executable's
// vectors of it (vtables 0x7E5C84 and 0x7E5CC4) compare both words, the
// cookie first.
struct ConnectionData
{
	void * Sink = nullptr;  // +0x00 pUnk
	unsigned long Cookie = 0; // +0x04 dwCookie

	// A __fastcall (the records in ECX and EDX); the vectors' comparisons
	// have it in line. 0x49FF60 stands alone with no caller.
	// gamemd 0x49FF60 operator==(ConnectionData const &, ConnectionData const &) (?)
	friend bool operator==(ConnectionData const & left, ConnectionData const & right)
	{
		return left.Cookie == right.Cookie && left.Sink == right.Sink;
	}

	// (?) Either word differs, the cookie compared first. A __fastcall with
	// no caller. Named by behavior.
	// gamemd 0x49FF40 operator!=(ConnectionData const &, ConnectionData const &) (?)
	friend bool operator!=(ConnectionData const & left, ConnectionData const & right)
	{
		return !(left.Cookie == right.Cookie && left.Sink == right.Sink);
	}
};

// Element classes of vector instantiations outside 0x401000-0x4FFFFF (wave
// 16b, lower range: every instantiation is this range's whatever its
// address). Only pointers to them are kept; the class keys are the RTTI's
// (struct for "U", class for "V").
class CoopCampaignClass;
struct GlobalPacketType;
class MapSelection;
class MapStage;
struct MPlayerScoreType;
class MSAnimEntry;
class MSSfx;
class MSSfxEntry;
class MSTextEntry;
class MultiMission;
class PhoneEntryClass;
class ShadowControlClass;
struct tConnInfoStruct;

// (?) WaypointClass's vector deleting destructor (what MSVC writes for a
// `delete` of one waypoint or a `delete[]` of a block of them; its one
// caller is DynamicVectorClass<WaypointClass>::SetCapacity, 0x7642E0, with
// 3). With bit 2 of `flags`, `items` is a block made by an array new, its
// count in the word before it: each waypoint's destructor (0x763720,
// empty) runs from the last to the first, the block is freed from the
// count word when bit 1 is set too, and the count word's address is the
// answer. Without bit 2 it is one waypoint: its destructor, freed with
// bit 1, and `items` is the answer. Named by behavior. (The vectors of
// map/waypointpathclass.cpp build plain blocks and free them themselves:
// MERGE.)
struct WaypointClass;
void * Delete_Waypoints(WaypointClass * items, unsigned flags);

// (?) The vector deleting destructor of a class whose destructor does
// nothing (0x6AC890), shaped as Delete_Waypoints: with bit 2 of `flags`,
// `items` is an array whose count is in the word before it; the count is
// read (and its loop of empty destructors is gone), the block is freed
// from the count word with bit 1 and the count word's address is the
// answer; without bit 2 `items` is freed with bit 1 and is the answer.
// Which class is not known: nothing in the executable calls it or holds
// its address (it lies among the sidebar's helpers, after StageClass's
// constructor). Named by behavior.
void * Delete_Plain_Items(void * items, unsigned flags);

// (?) Wstring's vector deleting destructor (0x40B010), shaped as
// Delete_Waypoints: with bit 2 of `flags`, `items` is an array whose count
// is in the word before it, and each string's destructor (~Wstring,
// 0x7B46F0) runs from the last to the first (none for a count of 0 or
// less); the block is freed from the count word with bit 1 and the count
// word's address is the answer. Without bit 2 it is one string:
// destroyed, freed with bit 1, and `items` is the answer. Nothing calls it
// and nothing holds its address. Named by behavior.
class Wstring;
void * Delete_Wstrings(Wstring * items, unsigned flags);

// (?) rc_ptr<WDTTerritory>'s vector deleting destructor (slot 0 of its
// vtable 0x7EBFA4; it lies in the middle range at 0x538A20), shaped as
// Delete_Wstrings: with bit 2 of `flags`, `items` is an array whose count
// is in the word before it, and each pointer's destructor (the vtable
// stored, then RefCountPtr's, 0x65D460: its reference released) runs from
// the last to the first (none for a count of 0 or less); the block is
// freed from the count word with bit 1 and the count word's address is
// the answer. Without bit 2 it is one pointer: destroyed, freed with bit
// 1, and `items` is the answer. Nothing calls it directly. Named by
// behavior.
class WDTTerritory;
template<class T>
class rc_ptr;
void * Delete_Territory_Ptrs(rc_ptr<WDTTerritory> * items, unsigned flags);
