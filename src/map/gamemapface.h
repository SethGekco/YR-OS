#pragma once

// Not a game function. Modelling: the map object as binary COM sees it.
// The executable's map object (0x87F7E8) is itself an IGameMap
// ({96F02EC7-6FE8-11D1-B6FD-00A024DDAFD1}): its vtable (0x7E1964) starts
// with QueryInterface (0x4F4240), AddRef and Release (0x40D230 and its
// twin) and Is_Visible (slot 3, 0x5656D0), all __stdcall with `this` on
// the stack. The map hierarchy has no virtuals in this tree, so where the
// executable hands the map object out as a COM pointer (the
// running-object table in WinMain, ApplicationClass's and
// TiberianSunClassFactory's answers for IGameMap) this face, with those
// four slots, stands in: each forwards to the map object's member. The
// map object answers for itself everywhere the game uses it directly.

#include "core/basicstructures.h"
#include "platform/systemcall.h"

class GameMapFace
{
public:
	// Slot 0: the map object's QueryInterface (MapClass::QueryInterface)
	// and its answer; where it gives the map object, `*out` is this face
	// instead.
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out);
	// Slots 1 and 2: the map object's AddRef and Release (both answer 1).
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef();
	virtual unsigned long OPENYR_SYSTEM_CALL Release();
	// Slot 3: whether the cell at `cell` has been mapped for the player
	// (MapClass::IsCellMapped): 1 or 0, as the executable's 0x5656D0.
	virtual unsigned OPENYR_SYSTEM_CALL Is_Visible(CellStruct cell);

	static GameMapFace Instance;

protected:
	~GameMapFace() = default;
};
