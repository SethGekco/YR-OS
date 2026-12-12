#pragma once

// Not a test: the radar's drawing (RadarClass::Draw, 0x653100) watched in
// order now that it is converted (wave 18b) and runs under the tab, power
// and sidebar layers' drawing.
//
// For the object's life the radar is held in a quiet state: on
// (unknown_14AC 1) in mode 4 (Draw's switch draws nothing of its own and
// the picture is not put on the sidebar), its redraw request
// (unknown_bool_14D9) set and its full redraw (unknown_bool_14DA) clear.
// Nothing in that state clears the request, so every Draw draws the
// diplomacy button (InitialValues::g_b04978, ShapeButtonClass::Draw); a
// gadget hung on that button's SendTo (ControlClass::Draw draws it first)
// reports the call to `onDraw` with the radar's full redraw flag as Draw
// has made it then: Draw's own `full` (unknown_bool_14DA is cleared again
// at Draw's end, the repair and sell buttons drawn). Outside Armageddon
// mode only (there Draw draws nothing).
//
// The radar's picture (DrawPicture, which Draw always calls) finds the cell
// at the middle of the tactical view: a tactical view and an empty cell
// array (all 0x40000 entries null: InvalidCell for every position) are
// lent while the test has none, and taken back only if still in place.
// The tactical view is built only when lent (its constructor makes itself
// TacticalClass::Instance). The picture asks the radar's surface
// (unknown_121C) unchecked (a fault without one, FIX
// RadarPictureNoSurface): an empty one (0 by 0, so the picture draws
// nothing) is lent while the radar has none, and taken back only if still
// in place.
//
// Armageddon mode clears the request (Draw returns at once, drawing
// nothing): Rearm() sets it again for the draws after.

#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/gadgetclass.h"
#include "ui/shapebuttonclass.h"

#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace W18uRadar {

struct Spy
{
	explicit Spy(std::function<void(bool)> onDraw = nullptr) : Gadget(*this), OnDraw(std::move(onDraw))
	{
		RadarClass & radar = RadarClass::Instance;
		Saved14AC = radar.unknown_14AC;
		Saved14B0 = radar.unknown_14B0;
		Saved14D9 = radar.unknown_bool_14D9;
		Saved14DA = radar.unknown_bool_14DA;
		radar.unknown_14AC = 1;
		radar.unknown_14B0 = 4;
		radar.unknown_bool_14D9 = true;
		radar.unknown_bool_14DA = false;
		ShapeButtonClass & diplomacy = InitialValues::g_b04978;
		SavedSendTo = diplomacy.SendTo;
		diplomacy.SendTo = &Gadget;
		if (TacticalClass::Instance == nullptr) {
			LentTactical.emplace(); // sets TacticalClass::Instance
			TacticalClass::Instance = &*LentTactical;
		}
		if (MapClass::Instance.Cells.Items == nullptr) {
			LentCells.assign(0x40000, nullptr);
			MapClass::Instance.Cells.Items = LentCells.data();
		}
		if (radar.unknown_121C == nullptr) {
			LentSurface.emplace(0, 0);
			radar.unknown_121C = &*LentSurface;
		}
	}

	~Spy()
	{
		RadarClass & radar = RadarClass::Instance;
		radar.unknown_14AC = Saved14AC;
		radar.unknown_14B0 = Saved14B0;
		radar.unknown_bool_14D9 = Saved14D9;
		radar.unknown_bool_14DA = Saved14DA;
		InitialValues::g_b04978.SendTo = SavedSendTo;
		if (LentTactical && TacticalClass::Instance == &*LentTactical) {
			TacticalClass::Instance = nullptr;
		}
		if (!LentCells.empty() && MapClass::Instance.Cells.Items == LentCells.data()) {
			MapClass::Instance.Cells.Items = nullptr;
		}
		if (LentSurface && radar.unknown_121C == &*LentSurface) {
			radar.unknown_121C = nullptr;
		}
	}

	Spy(Spy const &) = delete;
	Spy & operator=(Spy const &) = delete;

	// The request set again (after a draw in Armageddon mode).
	void Rearm()
	{
		RadarClass::Instance.unknown_bool_14D9 = true;
	}

	// The gadget on the diplomacy button's SendTo.
	struct Watcher : GadgetClass
	{
		explicit Watcher(Spy & owner) : Owner(owner) {}
		bool Draw(bool) override
		{
			++Owner.Draws;
			if (Owner.OnDraw) {
				Owner.OnDraw(RadarClass::Instance.unknown_bool_14DA);
			}
			return false;
		}
		Spy & Owner;
	};

	Watcher Gadget;
	std::function<void(bool)> OnDraw;
	int Draws = 0;
	std::optional<TacticalClass> LentTactical;
	std::vector<CellClass *> LentCells;
	std::optional<BSurface> LentSurface;
	GadgetClass * SavedSendTo = nullptr;
	int Saved14AC = 0;
	int Saved14B0 = 0;
	bool Saved14D9 = false;
	bool Saved14DA = false;
};

} // namespace W18uRadar
