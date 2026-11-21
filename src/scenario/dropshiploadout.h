#pragma once

#include "core/basicstructures.h"

class Blitter;
class ConvertClass;
class Surface;
class TechnoTypeClass;
struct ColorStruct;

// (?) The dropship loadout screen (a free function without arguments):
// ScenarioClass::StartScenario calls it when the scenario's
// StartingDropships is above 0. The player picks up to five units for each
// of the StartingDropships drop ships (1 to 3) from the types the scenario
// allows (AllowableUnits with their maximums, or else every infantry and
// vehicle type the player's house could build at its tech level) and pays
// for them from the money the player has (only on the screen: the counter
// goes down, nothing is spent). Space ends the screen; the picks go into
// the player's DropshipData, five a ship. Named by behavior. Details at
// the definition.
void Dropship_Loadout();

// (?) The loadout screen's money counter: the background under the text
// (110 by 15 pixels, wider to cover the previous value's text when that
// was further right) restored from `back`, then "<label><value>" printed
// at `point` in Yellow on the hidden surface (style 0x46, or 0x146 and
// centred on `point` when `centered`). A __fastcall (value in ECX,
// previous in EDX). Named by behavior.
void Dropship_DrawCounter(int value, int previous, Surface * back, Point2D const * point, WideChar const * label,
	bool centered, ConvertClass * convert, Blitter * blitter);

// (?) The loadout screen's unit information box: its area restored from
// `back`, then for a type its name, cost ("N/A" unless `available`),
// first weapon and armor, in Green when `available`, else Red. A
// __fastcall (back in ECX, convert in EDX). Named by behavior.
void Dropship_DrawUnitInfo(Surface * back, ConvertClass * convert, TechnoTypeClass * type, bool available);

// (?) The empty colour constructor the loadout screen's palette runs on
// each of its entries: R, G and B zeroed; `color` answered (thiscall).
// Named by behavior.
ColorStruct * Zero_Color(ColorStruct * color);

// (?) The money counter's two texts, 0x50 bytes each: Dropship_DrawCounter
// prints "<label><value>" into the first and "<label><previous>" into the
// second (only it uses them). Named by behavior.
extern WideChar Dropship_CounterText[40];  // 0x8A0870
extern WideChar Dropship_PreviousText[40]; // 0x8A08C0
