#pragma once

#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

struct IStream;

// A ping on the radar (YRpp RadarEventClass.h): 0x40 bytes, no vtable.
// Field names from YRpp.
class RadarEventClass
{
public:
	// What the events know of each of the seventeen event kinds (YRpp
	// RadarEventType; the table at 0x7F0998, 0x10 bytes a kind, a vtable
	// right after it): events of the same kind closer than MinDistance
	// cells suppress a new one when the kind says so; once its square has
	// closed in, an event stays visible VisibilityDuration frames and lasts
	// Duration frames (Update). Names by behavior (?), after the rules'
	// RadarEventSuppressionDistances, RadarEventVisibilityDurations and
	// RadarEventDurations.
	struct KindData
	{
		int MinDistance;         // +0x00
		int VisibilityDuration;  // +0x04
		int Duration;            // +0x08
		bool SuppressNear;       // +0x0C
	};
	static KindData const Kinds[17]; // 0x7F0998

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
	// not checked against the table's seventeen entries.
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

	// (?) Frees every event, the last first: each is looked for in Array
	// (FindItemIndex, the vector's slot +0x10) and removed when found,
	// then its memory freed (the class has no destructor); a null entry is
	// left. Named by behavior; WinMain and Game::FreeGameData call it.
	static void FreeAll();

	// (?) The same body again (0x660B00, instruction for instruction);
	// the scenario's clearing (0x686B20) calls this copy. Named by
	// behavior.
	static void FreeAllAgain();

	// (?) Every event's Update, first to last (the count read again each
	// time). Named by behavior; RadarClass::Draw calls it.
	static void UpdateAll();

	// (?) A visible event's step (nothing for one no longer Visible): one
	// that has stopped turning becomes invisible once VisibilityTimer has
	// run out; its square is erased where it stood (Erase). The square
	// closes in by RadarEventSpeed a step, down to RadarEventMinRadius.
	// While it turns: once it has closed in (within 0.01 of the radius)
	// and its turn, taken from an eighth of a turn on modulo a quarter
	// turn, is short of RotationSpeed, that turn is added and it stops
	// turning (VisibilityTimer and DurationTimer start with its kind's
	// durations); otherwise it turns by RotationSpeed, which (once closed
	// in) slows by a fiftieth of RadarEventRotationSpeed down to a third
	// of it. The angle is kept to a full turn, and the colour moves by
	// ColorSpeed, turning back below 0 and above 1. Named by behavior.
	void Update();

	// (?) Draws, first to last, every event that is still turning or
	// whose VisibilityTimer has time left (Draw). Named by behavior; the
	// radar's drawing (0x656EC0) calls it.
	static void DrawAll();

	// (?) The event's square on the radar's surface (RadarClass
	// unknown_121C): a gradient line (DSurface slot 36) along each side
	// between two colours of its kind (kinds 0, 3, 4: magenta to dark
	// magenta; 1, 2, 11, 12: yellow to olive; 5: cyan to teal; the others
	// black, which draws nothing), starting at ColorValue and stepping by
	// 2 Speed * 0.7071 / the first side's longer span * ColorSpeed. The corners
	// are then clipped to the surface in turn, and while the radar is up
	// (unknown_14B0 and unknown_14AC both 1) the pixel at each corner (in
	// the radar picture, unknown_rect_149C) joins the area drawn afresh
	// (unknown_rect_120C, Drawing::Union then cut to the picture). Named
	// by behavior.
	void Draw();

	// (?) Frees, last to first, every event whose DurationTimer has run
	// out and that has stopped turning (removed from Array as FreeAll
	// does). Named by behavior; the radar's drawing calls it.
	static void RemoveFinished();

	// (?) Whether an event of kind `type` on `cell` would be suppressed:
	// the test Create makes before it makes one (Kinds[type].SuppressNear
	// and an event of the kind fewer than MinDistance cells away). A
	// __fastcall static (the kind in ECX). Called by nothing. Named by
	// behavior.
	static bool IsSuppressed(int type, CellStruct cell);

	// (?) Kinds[type].SuppressNear (0x65FB70; a __fastcall static, the
	// kind in ECX, not checked against the table). Nothing calls it.
	// Named by behavior.
	static bool SuppressesNear(int type);

	// (?) `event` taken out of Array (0x65FD00; a __fastcall static):
	// found by FindItemIndex (the vector's slot +0x10), then, when the
	// index is below the count, the count lowered and the items after it
	// moved down. The event is not freed. Nothing calls it. Named by
	// behavior.
	static void Remove(RadarEventClass * event);

	// (?) Whether there are no events. Named by behavior; the radar's
	// drawing asks it.
	static bool IsEmpty();

	// (?) The square taken off the radar where it is drawn: each side's
	// pixels handed to RadarClass::RefreshCrd (Surface slot 17, PlotLine),
	// then the corners clipped and the area drawn afresh grown as Draw
	// does. Named by behavior.
	void Erase();

	// (?) The square's corners about its centre: (Speed, 0) turned by
	// RotationValue (Matrix3D), truncated to (x, y), then (-y, x), (-x, -y)
	// and (y, -x). Named by behavior.
	void GetCorners(Point2D * corners) const;

	// (?) The kind's bright colour into `color` (answered): (255, 0, 255)
	// for kinds 0, 3 and 4, (255, 255, 0) for 1, 2, 11 and 12, (0, 255,
	// 255) for 5, black for the rest (6 to 10 and any above 12, the type
	// compared unsigned). Nothing calls it (wave 25b). Named by behavior.
	ColorStruct * GetBrightColor(ColorStruct * color) const;

	// (?) The same at half strength, 128 for 255 (0x660A10, in the gap
	// after GetBrightColor's tables; the ledger has no function there).
	// Nothing calls it. Named by behavior.
	ColorStruct * GetDimColor(ColorStruct * color) const;

	// (?) The kind's Kinds entry, one field each: VisibilityDuration
	// (0x660AD0, in the same gap), Duration and MinDistance. The type is
	// not checked against the table's entries. Nothing calls them. Named
	// by behavior.
	int GetVisibilityDuration() const;
	int GetDuration() const;
	int GetMinDistance() const;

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
