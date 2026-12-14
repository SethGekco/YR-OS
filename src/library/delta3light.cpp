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
// the rebuild is ours.

#include "library/delta3.h"

#include "display/displayclass.h"
#include "lighting/lightsourceclass.h"

namespace Library {
namespace Delta3 {

void Retint_Cells()
{
	if (!In_Series()) {
		return;
	}
	if (LightSourceClass::PendingCells.Count != 0) {
		LightSourceClass::UpdateLightConverts(0, true); // 0x554D50, forced: the whole queue
	}
	DisplayClass::Instance.ResetAllLighting(); // 0x4AE450
}

} // namespace Delta3
} // namespace Library
