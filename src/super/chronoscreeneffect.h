#pragma once

#include "audio/audiocontroller.h"

class Surface;

// The screen effect of the chronosphere (YRpp SuperClass.h, class
// ChronoScreenEffect): globals and static functions.
class ChronoScreenEffect
{
public:
	static int Status;  // 0xA9FAB0  non-zero while the effect runs

	// 0xA9FA98 (YRpp: Duration): the frames left of the effect's phase.
	static int Duration;

	// (?) 0xA9FA9C: the copy of the tactical view (DSurface::Composite)
	// the effect twists; null while there is none. Named by behavior.
	static Surface * Snapshot;

	// (?) 0xA9FAA0 and 0xA9FAA4: the twist's angle and how much it grows
	// each frame (floats; 0x53BBA0 works them out). Named by behavior.
	static float TwistAngle;
	static float TwistSpeed;

	// (?) 0xA9FAA8: the duration Start was given; each twisting phase
	// lasts that long. Named by behavior.
	static int FullDuration;

	// (?) 0xA9FAD1: whether the player's input was locked
	// (ScenarioClass::UserInputLocked) when the effect began, so that its
	// end unlocks it only when it was not. Named by behavior.
	static bool InputWasLocked;

	// (?) 0xA9F9B8: the handle of the effect's sound. Named by behavior.
	static AudioController Sound;

	// Starts the effect for `duration` frames (nothing for 0 or less): the
	// old snapshot is deleted (slot 0) and a new DSurface of the composite
	// surface's size (system memory) takes a copy of it (slot 1,
	// CopyFromWhole); the twist starts at 0, Duration and FullDuration
	// are `duration`, Status 1; the sound effects and the announcer stop,
	// the sound handle is made anew and [AudioVisual] sound +0x284 of the
	// rules plays through it at full volume, voices are switched off, the
	// input lock is remembered and the input locked, and the announcer
	// disabled. A __fastcall static with the duration in ECX.
	static void Start(int duration);

	// Status != 0. The executable has two entries with this body, four
	// bytes apart; the second (0x53BAE0) is IsActive (?), named by
	// behavior.
	static bool Active();
	static bool IsActive();

	// (?) Start's snapshot alone: the old one deleted (slot 0), a new
	// DSurface of the composite surface's size (system memory) takes a
	// copy of it (slot 1, CopyFromWhole), the twist back at 0. Duration,
	// Status and the sound are not touched. The new surface is used
	// unchecked (FIX ChronoSnapshotAllocNull skips the copy when it could
	// not be made). Named by behavior.
	static void Take_Snapshot();

	// (?) The snapshot deleted (slot 0, when there is one) and forgotten.
	// Named by behavior.
	static void Free_Snapshot();

	// (?) 0xA9FA94: set while the tactical view is drawn into the
	// snapshot, so the screen is not flipped meanwhile (0x4F45B0 reads
	// it). Named by behavior.
	static bool DrawingSnapshot;

	// (?) 0xA9FAAC: DSurface::Composite while the snapshot stands in for
	// it. Named by behavior.
	static Surface * SavedComposite;

	// (?) Twists the snapshot onto the composite surface for this frame of
	// the effect (`back` is false in phase 1, true in phase 3). The twist
	// is worked out anew from 0: for `steps` frames (Duration when going
	// back, else FullDuration - Duration) the speed grows by 0.002 and the
	// angle by the speed (x87 doubles, chopped; stored as the floats
	// TwistAngle and TwistSpeed). Both surfaces are locked at (0, 0); when
	// both locks succeed every pixel of the composite surface's top
	// Snapshot width x (Snapshot height - TopStripHeight) rectangle takes
	// the snapshot pixel the twist brings there, faded toward white by
	// alpha = steps * 255 / FullDuration (each 16-bit channel c becomes c
	// + (max - c) * alpha >> 8). The twist of the pixel (x, y) from the
	// centre (half the width and height, rounded toward zero): with t =
	// (1 - (x * x + y * y) / (hw * hw + hh * hh)) * 5 and the angle a =
	// t * t * TwistAngle, it reads the pixel at (cos a * x + sin a * y +
	// hw, cos a * y - sin a * x + hh), truncated and clamped to the
	// rectangle (Math's float-table sine and cosine). The pixel layout
	// follows Drawing::GetColorMode(): 1 reads the pixel as 5-5-6 (red 5
	// bits at 11, "green" 5 bits at 6, "blue" 6 bits; a quirk), 2 as
	// 5-6-5 (DrawTwist565), anything else as 5-5-5. Both surfaces are
	// unlocked at the end, whether or not the locks succeeded. Named by
	// behavior; a __fastcall static with the flag in CL. The snapshot is
	// read unchecked (FIX ChronoTwistNoSnapshot, see DrawTwist, draws
	// nothing without one), and the pitches divided by its bytes per pixel
	// unchecked (FIX ChronoTwistZeroBytes).
	static void DrawTwist(bool back);

	// (?) In phase 3 (Status 3) `surface` is brightened toward white in
	// place by Duration * 255 / FullDuration (signed): each pixel of its
	// width (slot 31) over its height (slot 32) less TopStripHeight, from
	// the top of the locked surface (slot 23 at 0, 0; used unchecked),
	// each channel c of the colour mode's layout (Drawing::GetColorMode: 1
	// red 5 bits at 11, green 5 at 6, blue 6 at 0; 2 the 565 layout; any
	// other 555) becomes c + ((full - c) * (ratio & 0xFFFF) >> 8), the
	// sums put back in a word (a ratio above 255 spills into the next
	// channel); rows are (pitch - 2 * width) / 2 words apart. The surface
	// is unlocked (slot 24). Nothing in other phases. A __fastcall
	// (`surface` in ECX). No caller in the executable reaches it. Named by
	// behavior.
	static void Whiten(Surface * surface);

	// (?) DrawTwist's 5-6-5 pixel walk: `height` rows of `width` pixels
	// are written from `target` on (the row end skipping `targetSkip`
	// pixels), each read from `source` (`sourcePitch` pixels to a row)
	// where the twist brings it and faded by `alpha` (its low 16 bits) as
	// DrawTwist describes, the angle multiplied in first: a = (TwistAngle
	// * t) * t. A __fastcall (target in ECX, source in EDX). Named by
	// behavior.
	static void DrawTwist565(unsigned short * target, unsigned short const * source, unsigned alpha, int width,
		int height, int targetSkip, int sourcePitch);

	// (?) 0x7F5BFC, 32: the height of the strip of the screen the twist
	// leaves out at the bottom of the snapshot (the tab bar's height:
	// TabClass code at 0x6A5130 and 0x6D0680 reads it as well). MERGE: an
	// initialized global of no declared class yet, kept here. Named by
	// behavior.
	static int TopStripHeight;

	// One logic frame of the effect, by Status:
	// 1: the twist (DrawTwist(false)); when Duration runs out, phase 2
	//    for 45 frames.
	// 2: the view (DSurface::ViewBounds) is filled white on the composite
	//    surface (slot 4, white packed with the Drawing shifts); with one
	//    frame left the game pauses (ScenarioClass::PauseFor(0)); at the
	//    end the sidebar is redrawn (mode 2), the snapshot is filled black
	//    (slot 6) and the tactical view drawn into it (it stands in for
	//    DSurface::Composite, Status 0 and DrawingSnapshot set during
	//    GScreenClass::Render); then phase 3 for FullDuration frames,
	//    the sound handle ends its loop and [AudioVisual] sound +0x288 of
	//    the rules plays through it at full volume, voices on just for
	//    that.
	// 3: the twist back (DrawTwist(true)); at the end the pause ends, the
	//    sound handle ends its loop, takes no event and is destroyed
	//    (0x405C00), voices come back on, the announcer is enabled, the
	//    input unlocked unless it was locked when the effect began, Status
	//    0, the snapshot copied whole onto the composite surface (slot 1)
	//    and deleted, the sidebar redrawn.
	// The snapshot is used unchecked (a fault when its DSurface could not
	// be made; FIX ChronoUpdateNoSnapshot, see Update, neither fills nor
	// copies it then).
	static void Update();
};
