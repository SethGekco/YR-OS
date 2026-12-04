#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class BSurface;

// The impact of an ion cannon (YRpp IonBlastClass.h), 0x14 bytes, and the
// ripple it sends across the ground: 80 frames of a 512 x 256 picture of
// rings (Ripples) that both shove the units around the impact and bend
// the picture drawn under them. Converted from gamemd 0x53CB10 to
// 0x53D960.
class IonBlastClass
{
public:
	// A blast at `location`, appended to Array (when the vector takes it).
	explicit IonBlastClass(CoordStruct location);

	// Leaves Array.
	~IonBlastClass();

	// (?) The square rings around a pixel numbered outward: number
	// `index` (1 and up; 0 is the centre) as an offset. Ring r holds the
	// 8r numbers after the first r - 1 rings; it starts at (r, -r) and
	// goes down the right side (y rising), then along the bottom (x
	// falling), up the left side and along the top back to (r - 1, -r).
	// The executable takes `result` in ECX and `index` in EDX and answers
	// `result`. An index of 0 or less (never asked for) gives
	// (1, index - 2). Named by behavior.
	static Point2D * RingOffset(Point2D * result, int index);
	// (?) The inverse of RingOffset: the number of offset (x, y), 0 for
	// (0, 0). Named by behavior.
	static int RingIndex(int x, int y);

	// One frame of the blast. At 0x4F frames it leaves Array and is freed
	// (`delete this`; nothing may touch it afterwards). Otherwise, unless
	// DisableIonBeam is set: on the first frame the strike (a splash on
	// water or the IonBlast animation, the IonBeam animation, the damage
	// of rules' IonCannonDamage with IonCannonWarhead, also g_aa013c
	// leptons up on a bridge head, and the flash); then every infantry and
	// vehicle in the 7 x 7 cells around the impact whose screen distance
	// from it is under 248 pixels reads this frame's ripple at that
	// distance: a positive ring number stops it (SetSpeedPercentage 0) and
	// sets FootClass's unknown_bool_6B4 to twice that ring point's Y; a
	// number of 0 or more tilts a vehicle with a loaded voxel
	// (AngleRotatedSideways and AngleRotatedForwards, from the wave's
	// slope at its distance and its facing). Then one frame older.
	void Update();

	// (?) Bends the picture on DSurface::Temp under the ripple of this
	// frame (detail level 2 only, and when the impact is on screen): each
	// pixel whose ripple number is positive and whose depth word lies
	// beyond the ripple's takes the colour of the pixel at that ring
	// point (PixelOffsets). Named by behavior.
	void Draw();

	// Update for every blast, from the last to the first.
	static void UpdateAll();

	// PixelOffsets brought up to the pitch of DSurface::Temp when it
	// changed, then Draw for every blast from the last to the first.
	static void DrawAll();

	// (?) Makes the 80 ripple frames once (RipplesMade): 512 x 256 pictures
	// of one byte a pixel, 0xFF everywhere but on a ring band growing
	// outward, whose pixels hold the ring number of the wave's height
	// there. Named by behavior.
	static void Init_Ripples();

	// (?) Deletes the ripple frames and forgets them; RipplesMade stays
	// set. Named by behavior.
	static void Free_Ripples();

	// (?) DrawAll's table work alone, for `pitch` (a __fastcall with the
	// pitch in ECX): PixelOffsets[0] 0, PixelOffsetsPitch `pitch`, each ring
	// number 1 to 288 its ring point's Y * pitch + X. Named by behavior.
	static void Init_Pixel_Offsets(int pitch);

	static DynamicVectorClass<IonBlastClass *> Array; // 0xAA0118

	// The ripple frames (Init_Ripples) and whether they were made.
	static BSurface * Ripples[80]; // 0xA9FFC8
	static bool RipplesMade;       // 0xAA014C

	// For each ring number 0 to 288 the pixel offset of its ring point
	// (RingOffset) on DSurface::Temp, Y * pitch + X, and the pitch it was
	// worked out for (DrawAll). Draw moves twice that many bytes.
	static int PixelOffsets[289];  // 0xA9FAE8
	static int PixelOffsetsPitch;  // 0xAA0150

	CoordStruct Location;    // +0x00
	int Lifetime = 0;        // +0x0C
	int DisableIonBeam = 0;  // +0x10  a BOOL: 1 shows only the impact (the psychic dominator)
};
