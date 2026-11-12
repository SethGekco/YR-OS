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

	// (?) 0xA9FA94: set while the tactical view is drawn into the
	// snapshot, so the screen is not flipped meanwhile (0x4F45B0 reads
	// it). Named by behavior.
	static bool DrawingSnapshot;

	// (?) 0xA9FAAC: DSurface::Composite while the snapshot stands in for
	// it. Named by behavior.
	static Surface * SavedComposite;

	// (?) Twists the snapshot onto the composite surface for this frame of
	// the effect (0x53BBA0; `back` is false in phase 1, true in phase 3).
	// Not converted. Named by behavior; a __fastcall static with the flag
	// in CL.
	static void DrawTwist(bool back);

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
	// The snapshot is used unchecked in the original (a fault when its
	// DSurface could not be made); without one it is neither filled nor
	// copied here.
	static void Update();
};
