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

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to LaserDrawClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x551370 VectorClass<LaserDrawClass *>::SetCapacity(int, LaserDrawClass * *)
template bool VectorClass<LaserDrawClass *>::SetCapacity(int, LaserDrawClass * *);
// gamemd 0x551420 VectorClass<LaserDrawClass *>::Clear()
template void VectorClass<LaserDrawClass *>::Clear();
// gamemd 0x5514B0 DynamicVectorClass<LaserDrawClass *>::SetCapacity(int, LaserDrawClass * *)
template bool DynamicVectorClass<LaserDrawClass *>::SetCapacity(int, LaserDrawClass * *);
// gamemd 0x5512D0 DynamicVectorClass<LaserDrawClass *>::Clear()
template void DynamicVectorClass<LaserDrawClass *>::Clear();
// gamemd 0x551560 DynamicVectorClass<LaserDrawClass *>::FindItemIndex(LaserDrawClass * const &) const
template int DynamicVectorClass<LaserDrawClass *>::FindItemIndex(LaserDrawClass * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for LaserDrawClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x551590 VectorClass<LaserDrawClass *>::~VectorClass() (deleting)
// gamemd 0x5515E0 DynamicVectorClass<LaserDrawClass *>::~DynamicVectorClass() (deleting)
template VectorClass<LaserDrawClass *>::~VectorClass();
// gamemd 0x551330 VectorClass<LaserDrawClass *>::operator==(VectorClass<LaserDrawClass *> const &) const
template bool VectorClass<LaserDrawClass *>::operator==(VectorClass<LaserDrawClass *> const &) const;
// gamemd 0x551450 VectorClass<LaserDrawClass *>::FindItemIndex(LaserDrawClass * const &) const
template int VectorClass<LaserDrawClass *>::FindItemIndex(LaserDrawClass * const &) const;
// gamemd 0x551490 VectorClass<LaserDrawClass *>::GetItemIndex(LaserDrawClass * const *) const
// gamemd 0x551300 VectorClass<LaserDrawClass *>::GetItemIndex(LaserDrawClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<LaserDrawClass *>::GetItemIndex(LaserDrawClass * const *) const;
// gamemd 0x551320 VectorClass<LaserDrawClass *>::GetItem(int) const
template LaserDrawClass * VectorClass<LaserDrawClass *>::GetItem(int) const;

// gamemd 0x550000 LaserDrawClass::DeleteAll() (?)
void LaserDrawClass::DeleteAll()
{
	while (Array.Count != 0) { // 0xABC888
		LaserDrawClass * const laser = Array.Items[0];
		if (laser != nullptr) {
			delete laser; // the destructor in line (leaves Array), then the free
		}
	}
}

// gamemd 0x550150 LaserDrawClass::UpdateAll() (?)
void LaserDrawClass::UpdateAll()
{
	for (int i = Array.Count - 1; i >= 0; --i) {
		LaserDrawClass * const laser = Array.Items[i];
		StageClass & progress = laser->Progress;
		if (progress.Timer.GetTimeLeft() == 0 && progress.Rate != 0) { // +0x08, +0x14
			progress.HasChanged = true; // +0x04
			progress.Value += progress.Step; // +0x18
			// The timer's clock word gets a stack word; left alone here.
			progress.Timer.Start(progress.Rate);
		} else {
			progress.HasChanged = false;
		}
		if (laser->Blinks) { // +0x50
			laser->BlinkState = !laser->BlinkState; // +0x51
		}
		if (laser->Duration <= progress.Value) { // +0x4C
			delete laser; // the destructor in line (leaves Array), then the free
		}
	}
}
