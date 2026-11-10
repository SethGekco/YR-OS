#include "laserdraw/laserdrawclass.h"

#include "game/globals.h"

DynamicVectorClass<LaserDrawClass *> LaserDrawClass::Array;

// gamemd 0x54FE60 LaserDrawClass::LaserDrawClass(CoordStruct, CoordStruct, int, BYTE, ColorStruct, ColorStruct, ColorStruct, int, bool, bool, float, float)
LaserDrawClass::LaserDrawClass(CoordStruct source, CoordStruct target, int zAdjust, unsigned char unknown,
	ColorStruct innerColor, ColorStruct outerColor, ColorStruct outerSpread,
	int duration, bool blinks, bool fades, float startIntensity, float endIntensity)
{
	// The progress counter's own constructor (stopped, step 1) ...
	Progress.Value = 0;
	Progress.HasChanged = false;
	Progress.Timer.StartTime = Unsorted::CurrentFrame;
	Progress.Timer.TimeLeft = 0;
	Progress.Rate = 0;
	Progress.Step = 1;
	Thickness = 1;
	IsHouseColor = false;
	IsSupported = false;
	Source = source;
	Target = target;
	ZAdjust = zAdjust;
	field_40 = unknown;
	Duration = duration;
	Blinks = blinks;
	BlinkState = false;
	Fades = fades;
	StartIntensity = startIntensity;
	EndIntensity = endIntensity;
	// ... then started at one frame per step. (The timer's clock word is
	// stored from a stack word that is not a clock; it carries no data and
	// is left alone here.)
	Progress.Value = 0;
	Progress.Rate = 1;
	Progress.Timer.StartTime = Unsorted::CurrentFrame;
	Progress.Timer.TimeLeft = 1;
	InnerColor = innerColor;
	OuterColor = outerColor;
	OuterSpread = outerSpread;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x54FFB0 LaserDrawClass::~LaserDrawClass()
LaserDrawClass::~LaserDrawClass()
{
	// The removal is inlined (FindItemIndex through the vtable).
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int k = index; k < Array.Count; ++k) {
			Array.Items[k] = Array.Items[k + 1];
		}
	}
}
