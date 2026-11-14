#pragma once

#include "platform/com.h"
#include "platform/storage.h"
#include "runtime/vectorclass.h"

class AbstractClass;

struct ILinkStream;

// The object writer of a saved game and its helpers: free functions in the
// executable (__fastcall, the stream in ECX), kept in the Game namespace
// YRpp gives one of them (Game::Save_Sides, 0x6805F0). ScenarioClass::SaveGame
// hands them the save stream (CStreamClass) it linked to the file's
// CONTENTS stream.
namespace Game {

// (?) Every object and global state of the game into `stream`, in the
// order the loader reads them back: the scenario (ScenarioClass::Save),
// the campaign carry-over (EvadeClass::Save), the rules (RulesClass::Save,
// a seam), the animation types, the map (a seam), the tubes, the misc
// globals (Save_Globals), the logic layer (LogicClass::Save), the tactical
// view (OleSaveToStream), then the objects of every class vector, the
// sidebar's superweapon timers and the secret labs as bare pointer lists,
// the veinhole monsters, the radar events, the aircraft tracker, the
// kamikaze and bomb lists, in skirmish (GameMode 5) the game options
// (a seam), and the sound, speech and theme state. The writes of the
// scenario, the carry-over, the rules, the map and the logic layer are
// not checked (their answers are dropped); every other failure answers
// false at once. True when the theme state was written. The second
// register argument (EDX, 0 from SaveGame) is not read. Named by behavior.
bool Save_All(IStream * stream);

// (?) The game's loose globals into `stream`, each write checked: the
// scenario's particle system, the current player, the frame number, the
// current selection (count and pointers), the ground types (12 records of
// 0x24 bytes), the storm, nuke flash and psychic dominator state
// (LightningStorm::Save, its answer dropped), the logic and map tag lists,
// the power-up tables (weights, animations, arguments, naval flags), the
// mission controls (32 records of 0x20 bytes) and the input unlock frame.
// 0 (S_OK) when all went, else the first failure's HRESULT. Named by
// behavior.
long Save_Globals(IStream * stream);

// Not a game function: one object into `stream` as the vector writers
// below and Save_All's inline loops do it: its IPersistStream
// (QueryInterface), OleSaveToStream on that, and its Release, whose answer
// is tested as an HRESULT (quirk kept: it is the object's reference count,
// which the game's objects answer as 1). The first failure is answered,
// else the Release's answer.
long Save_Object(IStream * stream, AbstractClass * object);

// Not a game function: the objects `items[0 .. count)` into `stream`, the
// body of every vector writer below and of the loops Save_All keeps
// inline: the count (4 bytes; the loop runs to the count written), then
// each object (Save_Object). The first failure is answered, else 0.
template<class T>
long Save_Objects(IStream * stream, T * const * items, int count)
{
	int const written = count;
	long result = stream->Write(&written, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < written; ++i) {
		result = Save_Object(stream, items[i]);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return 0;
}

// (?) The objects of `vector` into `stream` (Save_Objects with its Items
// +0x04 and Count +0x10). The executable keeps 35 copies, one per class,
// each 127 bytes with the vector's address in EDX; YRpp names the
// SideClass one Game::Save_Sides. Named by behavior.
template<class T>
long Save_Vector(IStream * stream, DynamicVectorClass<T *> const & vector)
{
	return Save_Objects(stream, vector.Items, vector.Count);
}

// Not a game function: one pointer into `stream` as its 32-bit id (the
// executable writes the address itself); the write's answer.
long Save_Pointer(IStream * stream, void const * pointer);

// Not a game function: a plain list of pointers into `stream`, as Save_All
// and Save_Globals write it inline for the lists whose entries the loader
// hands to the swizzle manager: the count (4 bytes; the loop runs to the
// count written), then each entry (Save_Pointer), every write checked. The
// first failure, else the last write's answer.
template<class T>
long Save_Pointers(IStream * stream, DynamicVectorClass<T *> const & vector)
{
	int const written = vector.Count; // +0x10
	long result = stream->Write(&written, 4, nullptr);
	for (int i = 0; i < written && static_cast<int>(result) >= 0; ++i) {
		result = Save_Pointer(stream, vector.Items[i]); // +0x04
	}
	return result;
}

// (?) Save_All's partner, the object reader ScenarioClass::LoadGame
// hands the CONTENTS stream (a __fastcall free function, the stream in
// ECX; EDX is not read): the old scenario cleared (ScenarioClass::
// Clear_Scenario), the scenario read back (its answer dropped) and its
// UserInputLocked copied to Unsorted::UserInputLocked; the player's side's
// mixfiles prepared (false fails the load); the surfaces made again for
// the window (Game::Allocate_Surfaces, as Game::ChangeVideoMode does) and
// the battlefield set to TacticalClass::ViewBounds (Set_View_Dimensions);
// the carry-over record read (answer dropped), the theater set up, the
// rules read (RulesClass::Load); the animation types, the map (answer
// dropped), the tubes and the globals (Load_Globals) read; the map's
// subzones rebuilt; the logic layer read (answer dropped); the old
// tactical view deleted and a new one read; then every class's objects in
// Save_All's order, the superweapon timers and secret labs (pointer lists
// emptied and read back), the veinhole monsters and radar events, the
// aircraft tracker, kamikaze and bomb lists (each cleared and read), in
// skirmish the game options, and the sound, speech and theme state. The
// first failure answers false. Then the sidebar is redrawn
// (RedrawSidebar(2)) and in a campaign ScenarioClass::WasGameSaved set;
// true. Named by behavior.
bool Load_All(IStream * stream);

// (?) Save_Globals's partner: the same values read back in the same order,
// each read checked and the first failure's HRESULT answered at once (the
// values read so far kept). The two pointers and the entries of the three
// pointer lists (each list appended to, not emptied first, then every
// entry it holds swizzled) go to the swizzle manager; the storm state
// through LightningStorm::Load (its answer dropped). 0 (S_OK) when all
// went. Named by behavior.
long Load_Globals(IStream * stream);

// (?) The partner of the vector writers, and of the loops Load_All keeps
// inline: the count (4 bytes), then that many objects made from the stream
// (OleLoadFromStream asked for IUnknown; each new object joins its class's
// list itself and is never released). The first failure, else 0. One
// function in the executable for every class, the vector not passed.
// Named by behavior.
long Load_Objects(IStream * stream);

// (?) What _com_ptr_t<IStorage> and _com_ptr_t<ILinkStream> do when the
// address of the pointer is taken (operator&, _Release): the interface
// held is released when there is one; the pointer is not cleared.
// SaveGame calls them on its pointers before they are filled.
void Release_Storage(Platform::Storage * const & held);
void Release_Link(ILinkStream * const & held);

// (?) _com_ptr_t<IStream>::_QueryInterface(ILinkStream *): `held` takes the
// IStream of `from`. Without `from`, what `held` held is released (it is
// cleared first) and the answer is 0x80004002 (E_NOINTERFACE). A failed
// QueryInterface releases what `held` held, clears it and answers its
// HRESULT; success releases the old interface and keeps the new one.
long Query_Stream(Platform::StorageStream *& held, ILinkStream * const & from);

} // namespace Game
