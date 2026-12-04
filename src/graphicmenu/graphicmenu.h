#pragma once

// The graphic menu (RTTI GraphicMenu, vtable 0x7EA5FC) and its items (RTTI
// GraphicMenuItem, vtable 0x7EA690, and the three kinds below): a shell
// screen read from an INI (background, theme, items), each item a picture,
// an animation or a keyboard shortcut with an ID. The executable's one
// user (0x7AFAD0) loads section "TheaterChoice%sMenu" of WDTChoiceMD.ini
// (GraphicMenu::Load), runs it (GraphicMenu::Run) and deletes it.

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "shell/msengine.h"
#include "wol/wdt.h"

#include "shell/menusound.h"

#include <cstddef>

class ConvertClass;
class INIClass;
class MSAnim;

// The sound object an item may own (shell/menusound.h, the middle range's:
// its constructor 0x5D0470, its destructor the thunk 0x5D0580 to
// Wstring::~Wstring, its play 0x5D0590 an empty function). The executable
// asks operator new for 0x10 bytes and builds it there; the host's class
// is larger (24 bytes), so the block is the class's own size here.
inline constexpr std::size_t MenuSoundSize = sizeof(MenuSound);

// The base item, 0x10 bytes. Six slots; the menu's loop asks them.
class GraphicMenuItem
{
public:
	// The ID, not selected, enabled, no sound.
	explicit GraphicMenuItem(int id);

	// Slot 0 (deleting 0x4F3B20): the sound, when there is one, destroyed
	// (0x5D0580) and freed.
	virtual ~GraphicMenuItem();

	// Slot 1 (?): whether the item answers the key `key` (a key number with
	// the 0x100 shift, 0x200 ctrl, 0x400 alt bits). The base says no.
	virtual bool Handles_Key(unsigned key);

	// Slot 2 (?): whether `point` is on the item. The base says no.
	virtual bool Contains(Point2D const & point);

	// Slot 3 (?): the item is chosen on `engine`'s screen: the sound
	// played when there is one (0x5D0590, which does nothing). The engine
	// is not read here.
	virtual void Activate(MSEngine * engine);

	// Slot 4 (?): called when Selected changes, with its new value. The base
	// does nothing.
	virtual void Selected_Changed(bool selected);

	// Slot 5 (?): called when Enabled changes, with its new value. The base
	// does nothing.
	virtual void Enabled_Changed(bool enabled);

	// (?) A new value is stored and slot 4 called; the same one does nothing.
	void Set_Selected(bool selected);

	// (?) A new value is stored and slot 5 called; the same one does nothing.
	void Set_Enabled(bool enabled);

	// (?) The item INI section `section` describes (__fastcall: the section
	// in ECX, `ini` in EDX; `engine` and `offset` on the stack): "Type" is
	// "Image", "Shortcut" or "Anim" (compared exactly), read by that kind's
	// Read_INI; null for another type or when that reader answers null.
	// An item with a non-empty "SelectSound" gets a sound (MenuSoundSize
	// bytes; 0x5D0470 with the key "SelectSound" and that name).
	static GraphicMenuItem * Read_INI(Wstring & section, INIClass & ini, MSEngine * engine, Point2D const * offset);

	GraphicMenuItem(GraphicMenuItem const &) = delete;
	GraphicMenuItem & operator=(GraphicMenuItem const &) = delete;

	int ID;                            // +0x04
	bool Selected = false;             // +0x08
	bool Enabled = true;               // +0x09
	MenuSound * SelectSound = nullptr; // +0x0C  owned
};

// An animation item (vtable 0x7EA658, 0x28 bytes): a shape animation added
// to the engine, and the rectangle that counts as the item.
class GraphicMenuAnimItem : public GraphicMenuItem
{
public:
	// The ID and `rect`; then, when both files `image` and `palette` exist
	// (CCFileClass::Exists), the palette is loaded (MSFont::Load_Palette of
	// a copy of `palette`'s text) and an MSShapeAnim of `image` at `origin`
	// with that palette, `delay` and `loop` (flags 0) is added to `engine`.
	// The animation is the engine's; the item keeps only the palette.
	GraphicMenuAnimItem(int id, MSEngine * engine, Point2D const & origin, RectangleStruct const & rect,
		Wstring const & image, Wstring const & palette, int delay, bool loop);

	// Slot 0 (deleting 0x4F30E0): the palette deleted (its slot 0) when
	// there is one; then the base's.
	~GraphicMenuAnimItem() override;

	// (?) The animation item of section `section` (__fastcall as
	// GraphicMenuItem::Read_INI's): null when "ID" is missing (-1), or
	// "Image" or "Palette" is empty. "Origin" (0,0 by default) and
	// "ActiveRect"'s corner (0,0,0,0 by default) are moved by `offset`;
	// "Loop" (true) and "Rate" (5) are the loop and the delay.
	static GraphicMenuItem * Read_INI(Wstring & section, INIClass & ini, MSEngine * engine, Point2D const * offset);

	// Slot 2: when enabled, `point` inside the rectangle (the left and top
	// edges in, the right and bottom out).
	bool Contains(Point2D const & point) override;

	RectangleStruct Rect{0, 0, 0, 0};  // +0x10
	int Unknown20 = 0;                 // +0x20  set to 0, not read
	ConvertClass * Palette = nullptr;  // +0x24  owned
};

// A picture item (vtable 0x7EA674, 0x38 bytes): three PCX pictures on the
// engine (normal, highlighted, disabled), one of them shown at a time, an
// optional sound and an optional movie played when the item is chosen.
class GraphicMenuImageItem : public GraphicMenuItem
{
public:
	// The ID, `engine` and `rect`. A sound (MenuSoundSize bytes; 0x5D0470
	// with the key "HighlightSound" and `sound`) when `sound` is not empty;
	// the movie's name kept. Then, each when its name is not empty, the
	// pictures (MSPCXAnim at `position`, kept, over the engine's
	// animations) added to the engine: `highlight` hidden first, `image`
	// shown, `disabled` hidden.
	GraphicMenuImageItem(int id, MSEngine * engine, Point2D const & position, RectangleStruct const & rect,
		Wstring const & image, Wstring const & highlight, Wstring const & disabled, Wstring const & sound,
		Wstring const & movie);

	// Slot 0 (deleting 0x4F3840): the sound destroyed (0x5D0580) and freed
	// when there is one, the movie's name, then the base's (the pictures
	// are the engine's).
	~GraphicMenuImageItem() override;

	// (?) The picture item of section `section` (__fastcall as
	// GraphicMenuItem::Read_INI's): null when "ID" is missing (-1).
	// "Origin" and "ActiveRect"'s corner moved by `offset` as the
	// animation item's; "Image", "Highlighted", "Disabled",
	// "HighlightSound" and "SelectVQ" (each empty by default, none
	// required) are the pictures, the sound and the movie.
	static GraphicMenuItem * Read_INI(Wstring & section, INIClass & ini, MSEngine * engine, Point2D const * offset);

	// Slot 2: as the animation item's, on this item's rectangle.
	bool Contains(Point2D const & point) override;

	// Slot 3: the base's (the select sound), then, when the movie's file
	// exists (CCFileClass slot 5, Exists(false)), an MSVQAnim of it on
	// DSurface::Alternate over `engine`'s animations, kept, waited for
	// (Wait_For, 300000). Quirk kept: the movie is never added to the
	// engine, so the wait returns at once, and it is never deleted.
	void Activate(MSEngine * engine) override;

	// Slot 4: the normal picture shown when enabled and not `selected`, the
	// highlighted one when enabled and `selected`, the disabled one when
	// not enabled; the engine's animations drawn onto the background and
	// all redrawn; the highlight sound played (0x5D0590) when `selected`.
	void Selected_Changed(bool selected) override;

	// Slot 5: the same choice with `enabled` for Enabled and Selected as it
	// is; drawn and redrawn the same way, no sound.
	void Enabled_Changed(bool enabled) override;

	MSEngine * Engine;                    // +0x10
	RectangleStruct Rect{0, 0, 0, 0};     // +0x14
	MSAnim * Image = nullptr;             // +0x24
	MSAnim * Highlight = nullptr;         // +0x28
	MSAnim * Disabled = nullptr;          // +0x2C
	MenuSound * HighlightSound = nullptr; // +0x30  owned
	Wstring Movie;                        // +0x34

private:
	// The pictures' visibility for `enabled` and `selected`, then the
	// drawing slots 4 and 5 share.
	void Show(bool enabled, bool selected);
};

// A keyboard shortcut item (vtable 0x7EA6AC, 0x28 bytes): the keys that
// choose it.
class GraphicMenuShortcutItem : public GraphicMenuItem
{
public:
	// The ID and the keys of `keys`: its tokens split at "," and then at
	// ",;" (GetToken), each read by Key_From_Text and appended when not 0
	// (AddItem's growth in line). A token that ends the text releases the
	// buffer (ReleaseBuffer) as the original does.
	GraphicMenuShortcutItem(int id, Wstring const & keys);

	// Slot 0 (deleting 0x4F3F60): the keys' storage freed when it is their
	// own; then the base's.
	~GraphicMenuShortcutItem() override;

	// (?) The shortcut item of section `section` (__fastcall: the section
	// in ECX, `ini` in EDX, nothing on the stack): null when "ID" is
	// missing (-1); otherwise the keys of "Keys" (empty by default).
	static GraphicMenuItem * Read_INI(Wstring & section, INIClass & ini);

	// Slot 1: when enabled, whether `key` is one of the keys (walked with a
	// cursor from the first).
	bool Handles_Key(unsigned key) override;

	DynamicVectorClass<unsigned> Keys; // +0x10  vtable 0x7E37CC; Items +0x14, Count +0x20
};

// (?) The key number of a shortcut's text (__fastcall, the text in ECX):
// lowered; a leading "ctrl-", "alt-" and "shift-" (each checked once, in
// that order) add 0x200, 0x400 and 0x100 and are cut off; then one
// character gives its code less 0x20, "backspace" 8 and "esc" 0x1B. Zero
// for anything else, and (quirk kept) for an empty rest or a key worth 0,
// whatever the modifiers.
unsigned Key_From_Text(Wstring const & text);

// The menu (0x70 bytes): its engine, the background picture's and the
// intro's names, the background animation and the items.
class GraphicMenu
{
public:
	// The engine; "Title.PCX" and "Intro"; no background, no items (a
	// growth of 10).
	GraphicMenu();

	// Slot 0 (deleting 0x4F2830): each item deleted (its slot 0) through a
	// cursor; DSurface::Alternate and DSurface::Hidden filled with 0 (slot
	// 6) and Hidden copied whole to DSurface::Primary (slot 1, 0, 1); the
	// items' storage freed when it is their own; the names; the engine.
	virtual ~GraphicMenu();

	// (?) Makes `background` the background animation: with none yet it is
	// added to the engine; otherwise Replace is called with the arguments
	// the other way round (quirk kept: Replace(old background, `background`)
	// puts the old one in again and deletes `background` when it is in the
	// list). Either way `background` is stored. No caller in the executable.
	void Set_Background(MSAnim * background);

	// (?) Every item with the ID `id` enabled or disabled (Set_Enabled).
	void Enable_Item(int id, bool enabled);

	// (?) ThemeName becomes `name`. No caller in the executable.
	void Set_Theme(Wstring const & name);
	// (?) BackgroundName becomes `name`. No caller in the executable.
	void Set_Background_Name(Wstring const & name);
	// (?) `item` appended to the items (DynamicVectorClass::AddItem in
	// line; quirk kept: an item the list has no room for is dropped, not
	// freed). No caller in the executable.
	void Add_Item(GraphicMenuItem * item);
	// (?) The first item that Contains `point` (slot 2), walked with a
	// cursor; null when none does. No caller in the executable.
	GraphicMenuItem * Item_At(Point2D const & point);
	// (?) The first item that Handles_Key `key` (slot 1), walked with a
	// cursor; null when none does. No caller in the executable.
	GraphicMenuItem * Item_For_Key(unsigned key);

	// (?) The menu of section `section` of the INI file `fileName`
	// (__fastcall: the file's name in ECX, the section in EDX): null when
	// the file does not exist (CCFileClass::Exists(false)) or loads no
	// section (INIClass::Load(FileClass &, false) answering 0 or less);
	// otherwise Read_INI's answer.
	static GraphicMenu * Load(Wstring const & fileName, Wstring & section);

	// (?) The menu INI section `section` describes (__fastcall: `ini` in
	// ECX, the section in EDX); null when there is no such section. The
	// constructor's menu (GraphicMenu(), in line). BackgroundName becomes
	// "Background" (empty by default) and ".PCX", whether there is one or
	// not. For a non-empty "Background", the first of these is the
	// background (Set_Background, in line): its ".VQA" movie when that file
	// exists (MSVQAnim on DSurface::Alternate over the engine's
	// animations, kept); its ".BIK" movie when that file exists (MSBinkAnim
	// on DSurface::Alternate in {0, 0, Drawing::RenderWidth,
	// Drawing::RenderHeight}, kept);
	// the ".PCX" picture (MSPCXAnim, centred, kept), file or not. The
	// background's rectangle's corner (its slot 6) is then the items'
	// offset, (0, 0) without one. A non-empty "Theme" becomes ThemeName.
	// Keys "0" to "ItemMax" (100 by default; none when below 0) name the
	// items' sections; each non-empty one is read (GraphicMenuItem::
	// Read_INI) and the item appended (AddItem in line; quirk kept: an item
	// the list has no room for is not freed).
	static GraphicMenu * Read_INI(INIClass & ini, Wstring & section);

	// (?) The menu's loop: theme ThemeName played (ThemeClass::FindIndex,
	// Play); DSurface::Alternate and Hidden filled with 0 and Hidden
	// copied whole to Primary; the input pumped (InputManagerClass::
	// DoSomething); the background waited for (Wait_For, 300000) when there
	// is one; every animation drawn onto the background (DSurface::
	// Alternate's slot 30 answer passed, not read) and all redrawn. Then
	// frames until an item is chosen, each: the mouse hidden (slot 3), the
	// pause while unfocused, the mouse shown (slot 4) and its position
	// read (slots 12 then 11). With no key waiting (InputManagerClass::
	// Check 0) the first item that Contains the position is the selected
	// one (the old one Set_Selected(false), the new one true, when they
	// differ). Otherwise the key is taken (Get): for 1 (the left button) and
	// 13 (Enter) the first item that Contains the position, for any other
	// key the first that Handles_Key it, is chosen (selected as above,
	// when it is not already). Engine.Run(1). The chosen item is then
	// activated (slot 3 with the engine), the mouse hold released
	// (0x622610) and theme -3 queued (ThemeClass::Queue). Answers the
	// chosen item's ID.
	int Run();

	GraphicMenu(GraphicMenu const &) = delete;
	GraphicMenu & operator=(GraphicMenu const &) = delete;

	MSEngine Engine;                          // +0x04
	Wstring BackgroundName;                   // +0x4C  "Title.PCX"
	Wstring ThemeName;                        // +0x50  "Intro"; INI "Theme"
	MSAnim * Background = nullptr;            // +0x54
	DynamicVectorClass<GraphicMenuItem *> Items; // +0x58  vtable 0x7EA604; Items +0x5C, Count +0x68
};

// The cursors the menu and the shortcut item walk their vectors with.
using MenuItemCursor = VectorCursor<GraphicMenuItem *, DynamicVectorClass<GraphicMenuItem *>>;
using MenuKeyCursor = VectorCursor<unsigned, DynamicVectorClass<unsigned>>;

template<> MenuItemCursor::~VectorCursor();
template<> bool MenuItemCursor::IsValid() const;
template<> void MenuItemCursor::Next();
template<> void MenuItemCursor::Previous();
template<> MenuKeyCursor::~VectorCursor();
template<> bool MenuKeyCursor::IsValid() const;
template<> void MenuKeyCursor::Next();
template<> void MenuKeyCursor::Previous();
