#pragma once

#include "core/basicstructures.h"
#include "runtime/structures.h"

class BeaconClass;
struct SHPStruct;
class Surface;

// The map beacons players place, three per house (YRpp
// BeaconManagerClass.h). One instance, at 0x89C3B0.
class BeaconManagerClass
{
public:
	// No beacons, no count, no radar animation period. The original leaves
	// the other size fields as the memory held them (zero for the static
	// instance); the default member initializers zero them here.
	BeaconManagerClass();

	// Frees the beacons like Reset.
	~BeaconManagerClass();

	// Frees every beacon (raw, as the original: no BeaconClass destructor
	// runs) once any was allocated.
	void Reset();

	// Whether the house has a free beacon slot. The house index is not
	// checked against the eight rows.
	bool CanPlaceBeacon(int houseIndex) const;

	// Clears flag 2 of every beacon (MapClass::UnselectAll calls it, so
	// the flag marks a selected beacon); nothing before any beacon was
	// allocated. Named by behavior.
	void DeselectAll();

	// The first beacon (house by house) less than 128 leptons from the
	// point, or null. Named by behavior.
	BeaconClass * BeaconAt(int x, int y, int z) const;

	// The first beacon with flag 2 (selected) that belongs to house
	// `houseIndex`, or with -1 to any house; null when there is none.
	// Named by behavior.
	BeaconClass * SelectedBeacon(int houseIndex) const;

	// (?) Selects the first beacon (house by house) less than 128 leptons
	// from the point, as BeaconAt finds it: everything is deselected
	// first (MapClass::UnselectAll), then the beacon gains flag 2. False
	// when there is none (or no beacon was ever allocated). Named by
	// behavior; DisplayClass::LeftMouseButtonUp calls it for action 0x3D.
	bool SelectBeaconAt(int x, int y, int z);

	// A beacon of house `houseIndex` at `coords` (YRpp's name and
	// arguments): in slot `houseBeaconId` (an old beacon there is freed)
	// or with -1 in the first free one (none free: nothing). Outside a
	// campaign and a skirmish the player's own beacon shows the two help
	// lines, says EVA_BeaconPlaced, plays PlaceBeaconSound and is sent to
	// every other node (IPXManagerClass::Send_Global_Message); another
	// house's beacon the player sees makes a radar event (kind 0xB) at its
	// cell and, when that was made, says EVA_BeaconDetected.
	void PlaceBeacon(int houseIndex, CoordStruct coords, int houseBeaconId);

	// A beacon deleted (YRpp's name and arguments; neither index checked):
	// the one in slot `houseBeaconId` of house `houseId`, or with (-1, -1)
	// the selected one (flag 2, the first house by house). Nothing before
	// any beacon was allocated or when there is none. The selected beacon
	// of another house than the player's is only deselected (flags 1 and 2
	// cleared, HasHouse with it) and stays. Otherwise a beacon the player
	// sees (BeaconClass::VisibleToPlayer, in line) is cleared off the
	// radar (DrawRadar on the radar's surface, its whole rectangle, to
	// clear), the beacon freed (raw, as Reset) and its slot in its own
	// house's row (by HouseID) emptied, the count one down. When that was
	// the player's selected beacon outside a campaign and a skirmish, the
	// deletion is sent to every other node (command 0x21; the first node's
	// name, the slot at +0x3B and the house at +0x3C).
	void DeleteBeacon(int houseId, int houseBeaconId);

	// (?) A beacon's text: the one in slot `slot` of house `houseIndex`
	// (neither checked), or with (-1, -1) the selected one (flag 2, the
	// first house by house; nothing before any beacon was allocated or
	// when none is selected). Its text becomes up to 127 characters of
	// `text` (null: none; BeaconClass::SetText in line). Outside a campaign
	// and a skirmish: the player's own selected beacon, when `send`, has
	// its text sent to every other node (command 0x22: the first node's
	// name, the slot at +0x2F, the player's house at +0x30, the text as
	// wide characters at +0x31, at most 128; nothing when the beacon is in
	// none of the player's three slots); another house's beacon the player
	// sees (BeaconClass::VisibleToPlayer in line) makes a radar event (kind
	// 0xB) at its cell. A thiscall with four arguments; the chat line
	// (Game::Message_Input) types the selected beacon's text through it.
	// Named by behavior.
	void SetBeaconText(WideChar const * text, int houseIndex, int slot, bool send);

	// Every beacon of house `houseId` deleted (DeleteBeacon by slot, an
	// empty slot skipped; nothing before any beacon was allocated). YRpp's
	// name; HouseClass::AcceptDefeat calls it.
	void DeleteAllBeacons(int houseId);

	// The beacon shapes (YRpp's names): PBEACON.SHP into BeaconArt and its
	// size and frame count into BeaconSize and BeaconFrameCount,
	// RDRBEACN.SHP into RadarBeaconArt with RadarBeaconSize,
	// RadarBeaconFrameCount and four times that as RadarBeaconAnimPeriod.
	// Each is read whole from a file of that name, else taken from the
	// mixes (MixFileClass::Retrieve); one that is in neither leaves its
	// fields alone (its "Failed to load" log line is dropped). The old
	// shapes are not freed.
	void LoadArt();

	// Every beacon the player sees (BeaconClass::VisibleToPlayer, in line),
	// house by house, drawn on the battlefield (BeaconClass::Draw on
	// `surface` within `bounds`); nothing before any beacon was allocated.
	// YRpp's name and parameters.
	void Draw(Surface * surface, RectangleStruct bounds);

	// The radar beacons (YRpp's name and parameters): on the frames a
	// beacon shows - the game frame modulo RadarBeaconAnimPeriod below
	// the static instance's RadarBeaconFrameCount + 1, once any beacon was
	// allocated - every beacon the player sees (VisibleToPlayer, in line)
	// is drawn on the radar (BeaconClass::DrawRadar, not to clear). A
	// period of 0 (the art not loaded) divides by zero in the executable;
	// FIX BeaconManagerNoRadarPeriod in the body draws nothing then.
	void DrawRadar(Surface * surface, RectangleStruct bounds);

	// (?) Whether a radar beacon shows on this frame: some beacon the player
	// sees (VisibleToPlayer, in line) and the frame test of DrawRadar.
	// False before any beacon was allocated. Named by behavior;
	// RadarClass::DrawPicture asks it. A period of 0 divides by zero as in
	// DrawRadar (FIX BeaconManagerNoRadarPeriod answers false).
	bool IsRadarBeaconShown() const;

	static SHPStruct * BeaconArt;      // 0x89C474
	static SHPStruct * RadarBeaconArt; // 0x89C478

	BeaconClass * Beacons[8][3] = {};  // +0x00
	int AllocatedCount = 0;            // +0x60
	Point2D BeaconSize{};              // +0x64
	int BeaconFrameCount = 0;          // +0x6C
	Point2D RadarBeaconSize{};         // +0x70
	int RadarBeaconFrameCount = 0;     // +0x78
	int RadarBeaconAnimPeriod = 0;     // +0x7C

	static BeaconManagerClass Instance; // 0x89C3B0
};
