#pragma once

#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

struct IStream;

// A ping on the radar (YRpp RadarEventClass.h): 0x40 bytes, no vtable.
// Field names from YRpp; the constructor and Create are converted, the
// drawing and updating code (0x65FCA0 ..) is not.
class RadarEventClass
{
public:
	// What Create and the constructor know of each of the sixteen event
	// kinds (YRpp RadarEventType; the table at 0x7F0998, 0x10 bytes a kind): events of the
	// same kind closer than MinDistance cells suppress a new one when the
	// kind says so. The two middle words (200, and 400 or 600) are read by
	// the unconverted update code.
	struct KindData
	{
		int MinDistance;       // +0x00
		int unknown_04;        // +0x04
		int unknown_08;        // +0x08
		bool SuppressNear;     // +0x0C
	};
	static KindData const Kinds[16]; // 0x7F0998

	// Every event: the DynamicVectorClass<RadarEventClass*> at 0xB04DA8.
	// MERGE: defined here by value until tools/initializers.py generates
	// the global (it skipped it while the class did not exist).
	static DynamicVectorClass<RadarEventClass *> Array;

	// The cells of the last eight events, a ring (0xB04D48), and where
	// the newest sits (0xB04D88; the constructor stores the same number
	// at 0xB04DD8, which the unconverted "jump to last event" code moves
	// on its own). Names by behavior (?).
	static CellStruct LastEventCells[8];
	static int LastEventIndex;
	static int LastEventCursor;

	// (?) Notes `cell` in the ring of last events as the newest (the
	// cursor too), as the constructor does, without an event. A static
	// with the cell's address in ECX. Named by behavior.
	static void NoteLastEventCell(CellStruct const & cell);

	// An event of kind `type` on `cell`, unless the kind suppresses near
	// events (Kinds[type].SuppressNear) and an event of this kind lies
	// fewer than its MinDistance cells away (the game's square root of
	// dx * dx + dy * dy, truncated to a 16-bit number): false then. True
	// otherwise, also when there was no memory for the event. A
	// __fastcall static in the executable (the kind in ECX). The kind is
	// not checked against the table's sixteen entries.
	static bool Create(int type, CellStruct cell);

	// (?) The events into a saved game (a static with the stream in ECX):
	// the count (4 bytes; the loop runs to the count written), each
	// event's 0x40 bytes (Pack_Image), then SavedCell's 4 bytes. False at
	// the first failed write, else whether the last write worked. Named by
	// behavior; the saved game's object writer (Game::Save_All) calls it.
	static bool SaveVector(IStream * stream);

	// (?) Its partner (a static with the stream in ECX; Game::Load_All
	// calls it): the events there are dropped from the last to the first,
	// each found in Array (FindItemIndex) and removed (RemoveItem) and its
	// memory freed without its destructor; a null entry is removed in
	// place. Then the count (4 bytes) and for each a new event (the
	// constructor with kind -1 and cell 0,0, so the cell is noted in the
	// ring of last events and the event joins Array) whose 0x40 bytes are
	// read over it (Unpack_Image), then SavedCell's 4 bytes. False at the
	// first failed read (the event read last stays, as read), else whether
	// the SavedCell read worked. Named by behavior.
	static bool LoadVector(IStream * stream);

	// Not a game function: an event as the executable writes it (its
	// memory, 0x40 bytes): each field at its offset, the padding after
	// Visible (+0x3E, +0x3F) zero.
	static int const ImageSize = 0x40;
	void Pack_Image(unsigned char * image) const;
	// Not a game function: Pack_Image's inverse (the padding ignored).
	void Unpack_Image(unsigned char const * image);

	// (?) A cell that only the saved game touches: a zeroed global
	// (0xB04D78, x and y both 0 by the initializer 0x65FA50) the radar
	// events' save writes after them and their load reads back. Named by
	// behavior.
	static CellStruct SavedCell; // 0xB04D78

	// (?) The cell the ring of last events answers while it is empty: a
	// zeroed global (0xB04D68, x and y both 0 by the initializer
	// 0x65F940) that the ring is also filled with when it is emptied.
	// Named by behavior.
	static CellStruct NoEventCell; // 0xB04D68

	// (?) The newest event's cell into `result` (a static with `result`
	// in ECX, answered in EAX), the cursor moved to it; NoEventCell while
	// the ring is empty (LastEventIndex -1). Named by behavior.
	static CellStruct * NewestEventCell(CellStruct * result);

	// (?) The cell one slot before the cursor (the ring of eight going
	// backwards) into `result`, the cursor moved there; when that slot
	// holds NoEventCell, the newest event's cell instead, the cursor moved
	// to it; NoEventCell while the ring is empty. Named by behavior; the
	// "jump to the last event" hotkey (0x734120) steps back through it.
	static CellStruct * PreviousEventCell(CellStruct * result);

	// (?) Empties the ring (a static): the index and the cursor -1, all
	// eight slots NoEventCell. Named by behavior; a loaded game and a
	// cleared scenario call it.
	static void ClearLastEvents();

	// The constructor: rotation at pi / 4 turning by the rules'
	// RadarEventRotationSpeed, colour at 0 changing by
	// RadarEventColorSpeed, both timers started now with nothing on them,
	// rotating and visible. RadarX / RadarY are the cell's radar pixel
	// (RadarClass::GetCellRect) within the radar picture, and Speed the
	// largest of the four distances from there to the picture's edges
	// (the two coordinates, and width and height less them). The cell is
	// noted in the ring of last events and the event joins Array.
	RadarEventClass(int type, CellStruct cell);

	int Type = 0;                  // +0x00  YRpp RadarEventType
	int RadarX = 0;                // +0x04
	int RadarY = 0;                // +0x08
	float Speed = 0.0f;            // +0x0C
	float RotationValue = 0.0f;    // +0x10
	float RotationSpeed = 0.0f;    // +0x14
	float ColorValue = 0.0f;       // +0x18
	float ColorSpeed = 0.0f;       // +0x1C
	CellStruct MapCoords{};        // +0x20
	CDTimerClass DurationTimer;    // +0x24
	CDTimerClass VisibilityTimer;  // +0x30
	bool Rotating = false;         // +0x3C
	bool Visible = false;          // +0x3D
};
