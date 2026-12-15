// Library Delta 3: a map's retint keeps its light sources (Phobos 0.3,
// docs/LIBRARIES.md "Delta 3"). The trigger actions Set Tint Red, Green
// and Blue work the lighting out again with the new map tint
// (ScenarioClass::RecalcLighting, untinted), which writes that bare tint
// into every light convert, the ones made for cells lit by light sources
// too (their colour is the map tint plus the lights'): those cells lose
// their lights' colour, and later cells matched to such a convert by its
// colour take the wrong one. In the series the cells' converts are made
// again after the action, from the new tint and the lights, as the game
// does when the detail level changes (DisplayClass::ResetAllLighting);
// cells a light source has queued are applied first, the queue holding
// converts the rebuild deletes. Phobos does not say how it mends this;
// the rebuild is ours. Delta 4 (Phobos 0.4 made it cheaper): one rebuild
// after the frame's logic (Pending_Retint, the main loop), however many
// retint actions ran in the frame (a trigger's red, green and blue are
// three); the frame's cells are drawn before the logic, so the next frame
// draws them as before.

#include "library/delta3.h"

#include "display/displayclass.h"
#include "library/delta4.h"
#include "lighting/lightsourceclass.h"

namespace Library {
namespace Delta3 {

namespace {

bool retintPending = false;

void Rebuild()
{
	if (LightSourceClass::PendingCells.Count != 0) {
		LightSourceClass::UpdateLightConverts(0, true); // 0x554D50, forced: the whole queue
	}
	DisplayClass::Instance.ResetAllLighting(); // 0x4AE450
}

} // namespace

// The rebuild (a seam for the tests).
void (*Relight)() = &Rebuild;

void Retint_Cells()
{
	if (!In_Series()) {
		return;
	}
	if (Delta4::In_Series()) {
		// Delta 4: [AudioVisual] UseRetintFix=no turns the fix off.
		if (Delta4::Retint_Fix()) {
			retintPending = true;
		}
		return;
	}
	Relight();
}

void Pending_Retint()
{
	if (!retintPending) {
		return;
	}
	retintPending = false;
	if (In_Series()) {
		Relight();
	}
}

void Reset_Light()
{
	retintPending = false;
}

} // namespace Delta3
} // namespace Library
