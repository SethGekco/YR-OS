#include "ui/sliderclass.h"

#include "drawing/drawing.h"
#include "mix/mixfileclass.h"
#include "runtime/fpu.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

#include <new>

namespace {

// The button shapes (0x83FDC8, 0x83FDB8), as Retrieve's first argument
// (ECX; DL false).
char const PlusShape[] = "BTN-PLUS.SHP";
char const MinusShape[] = "BTN-MINS.SHP";

} // namespace

// gamemd 0x6B1B20 SliderClass::SliderClass(unsigned int, int, int, int, int, bool)
SliderClass::SliderClass(unsigned id, int x, int y, int width, int height, bool belongToList)
	: GaugeClass(id, x, y, width, height)
{
	BelongToList = belongToList;
	PlusGadget = nullptr;
	MinusGadget = nullptr;
	if (!belongToList) {
		// operator new (0x7C8E17), null when it fails; the shape is looked
		// up only once the memory is there.
		PlusGadget = new (std::nothrow) ShapeButtonClass(id,
			static_cast<SHPStruct *>(MixFileClass::Retrieve(PlusShape, false)), X + Width + 2, Y, 0, 0, false);
		MinusGadget = new (std::nothrow) ShapeButtonClass(id,
			static_cast<SHPStruct *>(MixFileClass::Retrieve(MinusShape, false)), X - 6, Y, 0, 0, false);
		if (PlusGadget != nullptr) {
			PlusGadget->MakePeer(this); // slot 33
			PlusGadget->Add(*this);     // slot 3
			PlusGadget->MarkRedraw();   // slot 18
		}
		if (MinusGadget != nullptr) {
			MinusGadget->MakePeer(this);
			MinusGadget->Add(*this);
			MinusGadget->MarkRedraw();
		}
	}
	// SetThumbSize(1) in line (its redraw through the vtable), then the
	// thumb's pixels a second time (RecalculateThumb in line).
	SliderClass::SetThumbSize(1);
	RecalculateThumb();
	IsColorized = false;
}

// gamemd 0x6B1D00 SliderClass::~SliderClass() (?)
// gamemd 0x558180 SliderClass::~SliderClass() (deleting)
SliderClass::~SliderClass()
{
	// Deleted through slot 0 with 1 (the deleting destructor).
	if (PlusGadget != nullptr) {
		delete PlusGadget;
		PlusGadget = nullptr;
	}
	if (MinusGadget != nullptr) {
		delete MinusGadget;
		MinusGadget = nullptr;
	}
}

// gamemd 0x6B1EE0 SliderClass::RecalculateThumb()
void SliderClass::RecalculateThumb()
{
	int const length = IsHorizontal ? Width : Height;
	// fild Thumb, fdiv MaxValue, fmul length, _ftol (0x7C5F00): at least 4.
	int size = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Divide(Thumb, MaxValue), length));
	if (size <= 4) {
		size = 4;
	}
	ThumbSize = size;
	int start = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Divide(CurrentValue, MaxValue), length));
	if (start >= length - size) {
		start = length - size;
	}
	ThumbStart = start;
}

// gamemd 0x6B1D40 SliderClass::SetMaximum(int) (?)
bool SliderClass::SetMaximum(int value)
{
	if (!GaugeClass::SetMaximum(value)) { // 0x4E2580
		return false;
	}
	RecalculateThumb(); // in line
	return true;
}

// gamemd 0x6B1E50 SliderClass::SetValue(int) (?)
bool SliderClass::SetValue(int value)
{
	if (value >= MaxValue - Thumb) {
		value = MaxValue - Thumb;
	}
	if (!GaugeClass::SetValue(value)) { // 0x4E25A0
		return false;
	}
	RecalculateThumb(); // in line
	return true;
}

// gamemd 0x558120 SliderClass::GetThumbPixel() (?)
int SliderClass::GetThumbPixel()
{
	return ThumbSize;
}

// gamemd 0x6B2070 SliderClass::DrawThumb() (?)
void SliderClass::DrawThumb()
{
	RectangleStruct rect;
	if (IsHorizontal) {
		rect = {X + ThumbStart, Y, ThumbSize, Height};
	} else {
		rect = {X, Y + ThumbStart, Width, ThumbSize};
	}
	Draw_Box(&rect, 1, true); // 0x4A5A50
}

// gamemd 0x6B20F0 SliderClass::Draw(bool) (?)
bool SliderClass::Draw(bool forced)
{
	if (BelongToList && ControlClass::Draw(forced)) { // 0x48E620
		RectangleStruct const rect = {X, Y, Width, Height};
		Draw_Box(&rect, 0, true);
		DrawThumb(); // slot 39
		return true;
	}
	return GaugeClass::Draw(forced); // 0x4E2690
}

// gamemd 0x6B2160 SliderClass::PeerToPeer(unsigned int, unsigned int *, GadgetClass *) (?)
void SliderClass::PeerToPeer(unsigned flags, unsigned *, GadgetClass * sendTo)
{
	if ((flags & static_cast<unsigned>(GadgetFlag::LeftRelease)) == 0) {
		return;
	}
	if (sendTo == PlusGadget) {
		Step(false); // slot 44
	}
	if (sendTo == MinusGadget) {
		Step(true);
	}
}

// gamemd 0x6B1F50 SliderClass::Action(unsigned int, unsigned int *, KeyModifier) (?)
bool SliderClass::Action(unsigned flags, unsigned * key, KeyModifier)
{
	if ((flags & static_cast<unsigned>(GadgetFlag::LeftPress)) == 0) {
		return GaugeClass::Action(flags, key, KeyModifier::None); // 0x4E2830
	}
	WWMouseClass * const mouse = WWMouseClass::Instance; // 0x887640
	int at;
	int edge;
	if (IsHorizontal) {
		at = mouse->GetX(); // slot 11
		edge = X;
	} else {
		at = mouse->GetY(); // slot 12
		edge = Y;
	}
	if (at < ThumbStart + edge + 1) {
		Bump(true); // slot 43
		flags = 0;
	} else if (at > ThumbSize + ThumbStart + edge + 1) {
		Bump(false);
		flags = 0;
	}
	GaugeClass::Action(flags, key, KeyModifier::None);
	*key = 0;
	return true;
}

// gamemd 0x6B1DC0 SliderClass::SetThumbSize(int) (?)
void SliderClass::SetThumbSize(int value)
{
	Thumb = value < MaxValue ? value : MaxValue;
	if (Thumb <= 1) {
		Thumb = 1;
	}
	MarkRedraw();       // slot 18
	RecalculateThumb(); // in line
}

// gamemd 0x6B2000 SliderClass::Bump(bool)
bool SliderClass::Bump(bool minus)
{
	if (minus) {
		return SetValue(CurrentValue - Thumb); // slot 35
	}
	return SetValue(Thumb + CurrentValue);
}

// gamemd 0x6B2040 SliderClass::Step(bool)
bool SliderClass::Step(bool minus)
{
	if (minus) {
		return SetValue(CurrentValue - 1); // slot 35
	}
	return SetValue(CurrentValue + 1);
}

// gamemd 0x4B56E0 SliderClass::operator=(SliderClass &)
SliderClass & SliderClass::operator=(SliderClass & other)
{
	LinkClass::operator=(other); // 0x556600
	X = other.X;                       // +0x0C
	Y = other.Y;                       // +0x10
	Width = other.Width;               // +0x14
	Height = other.Height;             // +0x18
	NeedsRedraw = other.NeedsRedraw;   // +0x1C
	IsSticky = other.IsSticky;         // +0x1D
	Disabled = other.Disabled;         // +0x1E
	Flags = other.Flags;               // +0x20
	ID = other.ID;                     // +0x24
	SendTo = other.SendTo;             // +0x28
	IsColorized = other.IsColorized;   // +0x2C
	HasThumb = other.HasThumb;         // +0x2D
	IsHorizontal = other.IsHorizontal; // +0x2E
	MaxValue = other.MaxValue;         // +0x30
	CurrentValue = other.CurrentValue; // +0x34
	ClickDiff = other.ClickDiff;       // +0x38
	PlusGadget = other.PlusGadget;     // +0x3C
	MinusGadget = other.MinusGadget;   // +0x40
	BelongToList = other.BelongToList; // +0x44
	Thumb = other.Thumb;               // +0x48
	ThumbSize = other.ThumbSize;       // +0x4C
	ThumbStart = other.ThumbStart;     // +0x50
	return *this;
}
