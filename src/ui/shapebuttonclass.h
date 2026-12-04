#pragma once

#include "core/basicstructures.h"
#include "ui/toggleclass.h"

class ConvertClass;
struct SHPStruct;

// A sidebar button drawn from a shape file, flashing when asked to. Names
// from YRpp's ShapeButtonClass.h; only the members the converted methods
// touch are declared. Converted from gamemd 0x69DFF0 / 0x69E050 / 0x69E060 /
// 0x69DEA0 / 0x69DFC0 / 0x69E010 / 0x6CFCC0 / 0x6CFD40 / 0x69DCF0 /
// 0x69DD30 / 0x69DDC0 / 0x69DE00 / 0x69DE70 / 0x69DEB0 / 0x6D09C0.
class ShapeButtonClass : public ToggleClass
{
public:
	// (?) 0x87F6C4, YRpp FileSystem::PALETTE_PAL: the palette every new
	// button draws with. It lives here until the file system's globals have
	// a home (MERGE).
	static ConvertClass * PalettePal;

	// A button with id 0 at 0,0 with no shape.
	ShapeButtonClass();

	// A button showing `shape`: as large as one frame of it (0 x 0 without
	// a shape) unless `width` / `height` are nonzero. The shape is not owned
	// (IsShapeLoaded stays false). YRpp's declaration lacks the shape.
	ShapeButtonClass(unsigned id, SHPStruct * shape, int x, int y, int width, int height, bool isAlpha);

	// Frees an owned shape (ClearShape), then GadgetClass's.
	~ShapeButtonClass() override;

	// The copy DropListClass's assignment makes of its two arrow buttons:
	// this button moved into `other`'s list right after it
	// (LinkClass::operator=), then every field from +0x0C on copied as it
	// is: the rectangle and states, the id and peer, the toggle and flash
	// state, the drawing settings, the shape and its ownership flag (quirk
	// kept: when `other` owned its shape, both buttons own it now). The
	// executable's parameter is const; LinkClass::operator= changes
	// `other`'s links, so it is not here.
	ShapeButtonClass & operator=(ShapeButtonClass & other);

	// Slot 34 (+0x88), the class's own: ClearShape(), then shows `shape`
	// sized as the constructor does. IsShapeLoaded stays false.
	virtual void SetShape(SHPStruct * shape, int width, int height);

	// Frees the shape when it is owned (IsShapeLoaded) and there is one:
	// ShapeData, IsShapeLoaded, Width and Height zeroed. Nothing otherwise.
	void ClearShape();

	// Slot 27 (+0x6C): ControlClass's draw first; false when it says no
	// or there is no shape. Otherwise the shape's frame is drawn at the
	// button's corner moved by DrawPosition, on the sidebar surface
	// (UseSidebarSurface) or DSurface::Temp, clipped to the whole surface,
	// through Drawer, translucent (flag 0x800) when IsAlpha: frame 2 while
	// disabled; with UseFlash, 3 or 4 (IsOn) while IsToFlash shows, else
	// 0 or 1 by IsOn; without, 0 or 1 by IsPressed. IsDrawn is set; true.
	bool Draw(bool forced) override;

	// (YRpp: SetToolTip) Registers `text` (a string table label) as the
	// tool tip of `button` with the game's manager: the tip of the
	// button's id is removed first, then one with the button's rectangle
	// added. Nothing for a null button; the manager is not checked. A
	// __fastcall static (button in ECX, text in EDX).
	static void SetToolTip(ShapeButtonClass * button, char const * text);

	// The number of command buttons the game keeps, and their names in
	// the order FindIndex answers (the table at 0x8427D0).
	static int const ButtonCount = 11;
	static char const * const ButtonNames[ButtonCount];

	// (?) The 25 button objects at 0xB0C1C0 (0x60 bytes each) and, at
	// 0xB0CB78, the slot each command button index maps to: 25 words
	// (0xB0CB78 to 0xB0CBDC, the extent TabClass::Activate walks), of
	// which FindIndex's indices use the first ButtonCount. Named by
	// behavior; YRpp names only the two functions over them.
	static int const SlotCount = 25;
	static ShapeButtonClass Buttons[25];
	static int ButtonSlots[SlotCount];

	// The index of `name` in ButtonNames (exact match), -1 when absent.
	static int FindIndex(char const * name);

	// The button object of command button `index`, null when its slot is
	// outside 0..24. The index itself is not checked.
	static ShapeButtonClass * GetButton(int index);

	// (?) Command button `index` goes to `slot` (ButtonSlots; neither
	// checked). A __fastcall (index in ECX, slot in EDX); RulesClass::
	// Read_AdvancedCommandBar calls it. Named by behavior.
	static void SetSlot(int index, int slot);

	// (?) The slot command button `index` goes to (ButtonSlots; the index
	// not checked). A __fastcall (index in ECX). No caller in the
	// executable. Named by behavior.
	static int GetSlot(int index);

	// (?) Where command button `index` goes on the bar, into `out`
	// (answered): X its slot times TabClass::CommandButtonStep plus the X
	// of the button cell (TabClass::unknown_B0FC68), Y
	// TabClass::CommandButtonY, the cell's width and height. Neither the
	// index nor the slot is checked. A __fastcall returning the rectangle
	// by value (the result's address in ECX, index in EDX). No caller in
	// the executable. Named by behavior.
	static RectangleStruct * Slot_Rect(RectangleStruct * out, int index);

	// Starts a flash cycle of `delay` frames with `initialDelay` extra
	// frames before the first flip, the shape shown flashed when `start`;
	// false (nothing changed) while one is running.
	bool StartFlashing(int delay, int initialDelay, bool start);

	// Stops a running flash; false when none was.
	bool StopFlashing();

	// One frame of flashing: counts down and flips IsToFlash at zero; a
	// disabled button stops flashing instead. True when something flipped
	// or stopped.
	bool AI();

	bool IsFlashing() const;

	// (?) IsToFlash as a function (YRpp lists but does not name 0x69E060);
	// named by behavior.
	bool ToFlash() const;

	// (?) Sets IsShapeLoaded; YRpp names the function, not its effect.
	void SetLoadedStatus(bool loaded);

	bool IsToFlash;       // +0x34
	int FlashDelay;       // +0x38 frames between flips; 0 when not flashing
	int FlashCounter = 0; // +0x3C  the shape constructor leaves it unwritten
	bool UseFlash;        // +0x40
	Point2D DrawPosition; // +0x44
	bool UseSidebarSurface;  // +0x4C
	ConvertClass * Drawer;   // +0x50
	bool IsDrawn = false;    // +0x54  no constructor writes it
	bool IsAlpha;            // +0x55
	SHPStruct * ShapeData = nullptr;  // +0x58  the default constructor leaves it unwritten
	bool IsShapeLoaded;   // +0x5C  ShapeData is owned: freed by ClearShape
};
