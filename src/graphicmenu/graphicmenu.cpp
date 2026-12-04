#include "graphicmenu/graphicmenu.h"

#include "convert/convertclass.h"
#include "file/ccfileclass.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "shell/msanim.h"
#include "shell/msfont.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <new>

static_assert(sizeof(void *) != 4 || sizeof(GraphicMenuItem) == 0x10);
static_assert(sizeof(void *) != 4 || sizeof(GraphicMenuAnimItem) == 0x28);
static_assert(sizeof(void *) != 4 || sizeof(GraphicMenuImageItem) == 0x38);
static_assert(sizeof(void *) != 4 || sizeof(GraphicMenuShortcutItem) == 0x28);
static_assert(sizeof(void *) != 4 || sizeof(GraphicMenu) == 0x70);

// gamemd 0x4F3A50 GraphicMenuItem::GraphicMenuItem(int) (?)
GraphicMenuItem::GraphicMenuItem(int id) : ID(id)
{
}

// gamemd 0x4F3A70 GraphicMenuItem::~GraphicMenuItem()
// gamemd 0x4F3B20 GraphicMenuItem::~GraphicMenuItem() (deleting)
GraphicMenuItem::~GraphicMenuItem()
{
	if (SelectSound != nullptr) { // +0x0C
		SelectSound->~MenuSound(); // 0x5D0580
		::operator delete(SelectSound);
	}
}

// gamemd 0x4F3B00 GraphicMenuItem::Handles_Key(unsigned) (?)
bool GraphicMenuItem::Handles_Key(unsigned key)
{
	(void)key;
	return false;
}

// gamemd 0x4F3AF0 GraphicMenuItem::Contains(Point2D const &) (?)
bool GraphicMenuItem::Contains(Point2D const & point)
{
	(void)point;
	return false;
}

// gamemd 0x4F3B10 GraphicMenuItem::Activate(MSEngine *) (?)
void GraphicMenuItem::Activate(MSEngine * engine)
{
	(void)engine;
	if (SelectSound != nullptr) { // +0x0C
		SelectSound->Play(); // 0x5D0590
	}
}

// gamemd 0x4F3AD0 GraphicMenuItem::Selected_Changed(bool) (?)
void GraphicMenuItem::Selected_Changed(bool selected)
{
	(void)selected;
}

// gamemd 0x4F3AE0 GraphicMenuItem::Enabled_Changed(bool) (?)
void GraphicMenuItem::Enabled_Changed(bool enabled)
{
	(void)enabled;
}

// gamemd 0x4F3A90 GraphicMenuItem::Set_Selected(bool) (?)
void GraphicMenuItem::Set_Selected(bool selected)
{
	if (selected != Selected) { // +0x08
		Selected = selected;
		Selected_Changed(selected); // slot 4
	}
}

// gamemd 0x4F3AB0 GraphicMenuItem::Set_Enabled(bool) (?)
// (Not a ledger function: 0x4F2280 calls it.)
void GraphicMenuItem::Set_Enabled(bool enabled)
{
	if (enabled != Enabled) { // +0x09
		Enabled = enabled;
		Enabled_Changed(enabled); // slot 5
	}
}

// gamemd 0x4F2F10 GraphicMenuAnimItem::GraphicMenuAnimItem(int, MSEngine *, Point2D const &, RectangleStruct const &, Wstring const &, Wstring const &, int, bool) (?)
GraphicMenuAnimItem::GraphicMenuAnimItem(int id, MSEngine * engine, Point2D const & origin,
	RectangleStruct const & rect, Wstring const & image, Wstring const & palette, int delay, bool loop)
	: GraphicMenuItem(id), Rect(rect)
{
	CCFileClass imageFile(image);
	CCFileClass paletteFile(palette);
	if (imageFile.Exists(false) && paletteFile.Exists(false)) {
		{
			Wstring const name(palette.PeekBuffer());
			Palette = MSFont::Load_Palette(name); // +0x24
		}
		// operator new(0x40) and the constructor; Add only for a made one.
		MSAnim * const anim = new MSShapeAnim(image, origin.X, origin.Y, Palette, delay, loop, 0);
		if (anim != nullptr) {
			engine->Add(anim);
		}
	}
	// The two files' destructors (Buffer's and BufferIOFileClass's in line)
	// at the end.
}

// gamemd 0x4F3070 GraphicMenuAnimItem::~GraphicMenuAnimItem()
// gamemd 0x4F30E0 GraphicMenuAnimItem::~GraphicMenuAnimItem() (deleting)
GraphicMenuAnimItem::~GraphicMenuAnimItem()
{
	if (Palette != nullptr) { // +0x24
		delete Palette; // slot 0 with 1
	}
}

// gamemd 0x4F3090 GraphicMenuAnimItem::Contains(Point2D const &) (?)
bool GraphicMenuAnimItem::Contains(Point2D const & point)
{
	if (!Enabled) { // +0x09
		return false;
	}
	return Rect.X <= point.X && point.X < Rect.Width + Rect.X     // +0x10, +0x18
		&& Rect.Y <= point.Y && point.Y < Rect.Height + Rect.Y;   // +0x14, +0x1C
}

// gamemd 0x4F3460 GraphicMenuImageItem::GraphicMenuImageItem(int, MSEngine *, Point2D const &, RectangleStruct const &, Wstring const &, Wstring const &, Wstring const &, Wstring const &, Wstring const &) (?)
GraphicMenuImageItem::GraphicMenuImageItem(int id, MSEngine * engine, Point2D const & position,
	RectangleStruct const & rect, Wstring const & image, Wstring const & highlight, Wstring const & disabled,
	Wstring const & sound, Wstring const & movie)
	: GraphicMenuItem(id), Engine(engine), Rect(rect)
{
	MenuSound * made = nullptr;
	if (sound.Length() != 0) {
		void * const memory = ::operator new(MenuSoundSize);
		if (memory != nullptr) {
			Wstring const key("HighlightSound");
			made = new (memory) MenuSound(key, sound); // 0x5D0470
		}
	}
	HighlightSound = made; // +0x30
	Movie = movie;         // +0x34
	if (highlight.Length() != 0) {
		Highlight = new MSPCXAnim(highlight, &engine->Anims, position, true); // +0x28 (operator new 0x3C)
		if (Highlight != nullptr) {
			Highlight->SetVisible(false); // slot 1
			engine->Add(Highlight);
		}
	}
	if (image.Length() != 0) {
		Image = new MSPCXAnim(image, &engine->Anims, position, true); // +0x24 (operator new 0x3C)
		if (Image != nullptr) {
			engine->Add(Image);
		}
	}
	if (disabled.Length() != 0) {
		Disabled = new MSPCXAnim(disabled, &engine->Anims, position, true); // +0x2C (operator new 0x3C)
		if (Disabled != nullptr) {
			Disabled->SetVisible(false); // slot 1
			engine->Add(Disabled);
		}
	}
}

// gamemd 0x4F3600 GraphicMenuImageItem::~GraphicMenuImageItem()
// gamemd 0x4F3840 GraphicMenuImageItem::~GraphicMenuImageItem() (deleting)
GraphicMenuImageItem::~GraphicMenuImageItem()
{
	if (HighlightSound != nullptr) { // +0x30
		HighlightSound->~MenuSound(); // 0x5D0580
		::operator delete(HighlightSound);
	}
	// Movie (+0x34) and the base follow.
}

// gamemd 0x4F3640 GraphicMenuImageItem::Contains(Point2D const &) (?)
bool GraphicMenuImageItem::Contains(Point2D const & point)
{
	if (!Enabled) { // +0x09
		return false;
	}
	return Rect.X <= point.X && point.X < Rect.Width + Rect.X     // +0x14, +0x1C
		&& Rect.Y <= point.Y && point.Y < Rect.Height + Rect.Y;   // +0x18, +0x20
}

// gamemd 0x4F37A0 GraphicMenuImageItem::Activate(MSEngine *) (?)
void GraphicMenuImageItem::Activate(MSEngine * engine)
{
	GraphicMenuItem::Activate(engine);
	bool const exists = CCFileClass(Movie).Exists(false); // slot 5; the file goes at once
	if (exists) {
		// operator new(0x30) and the constructor.
		MSAnim * const anim = new MSVQAnim(Movie, DSurface::Alternate, &engine->Anims, true);
		if (anim != nullptr) {
			engine->Wait_For(anim, 300000);
		}
	}
}

void GraphicMenuImageItem::Show(bool enabled, bool selected)
{
	if (Image != nullptr) {
		Image->SetVisible(enabled && !selected); // slot 1
	}
	if (Highlight != nullptr) {
		Highlight->SetVisible(enabled && selected); // slot 1
	}
	if (Disabled != nullptr) {
		Disabled->SetVisible(!enabled); // slot 1
	}
	// The argument is the rectangle's address (+0x14), which the engine
	// does not read.
	Engine->DrawToBackground_All(0); // +0x10
	Engine->Redraw_All();
}

// gamemd 0x4F3690 GraphicMenuImageItem::Selected_Changed(bool) (?)
void GraphicMenuImageItem::Selected_Changed(bool selected)
{
	Show(Enabled, selected); // +0x09
	if (selected && HighlightSound != nullptr) { // +0x30
		HighlightSound->Play(); // 0x5D0590
	}
}

// gamemd 0x4F3720 GraphicMenuImageItem::Enabled_Changed(bool) (?)
void GraphicMenuImageItem::Enabled_Changed(bool enabled)
{
	Show(enabled, Selected); // +0x08
}

// gamemd 0x4F3C40 GraphicMenuShortcutItem::GraphicMenuShortcutItem(int, Wstring const &) (?)
GraphicMenuShortcutItem::GraphicMenuShortcutItem(int id, Wstring const & keys) : GraphicMenuItem(id)
{
	Wstring token;
	int at = keys.GetToken(0, ",", token);
	while (token.Length() != 0) {
		unsigned const key = Key_From_Text(token);
		if (key != 0) {
			Keys.AddItem(key); // in line
		}
		at = keys.GetToken(at, ",;", token);
		if (at == -1) {
			token.ReleaseBuffer();
		}
	}
}

// gamemd 0x4F3E90 GraphicMenuShortcutItem::~GraphicMenuShortcutItem()
// gamemd 0x4F3F60 GraphicMenuShortcutItem::~GraphicMenuShortcutItem() (deleting)
GraphicMenuShortcutItem::~GraphicMenuShortcutItem()
{
	// Keys' destructor (+0x10) and the base's follow.
}

// gamemd 0x4F3EE0 GraphicMenuShortcutItem::Handles_Key(unsigned) (?)
bool GraphicMenuShortcutItem::Handles_Key(unsigned key)
{
	if (!Enabled) { // +0x09
		return false;
	}
	MenuKeyCursor cursor(&Keys, 0); // in line
	while (cursor.IsValid() && cursor.Vector->Items[cursor.Index] != key) {
		cursor.Next();
	}
	return cursor.IsValid();
}

// gamemd 0x4F3D40 Key_From_Text(Wstring const &) (?)
unsigned Key_From_Text(Wstring const & text)
{
	struct Named
	{
		char const * Name;
		unsigned Key;
	};
	// 0x824320, searched from the last.
	static Named const Names[2] = {{"backspace", 8}, {"esc", 0x1B}};

	unsigned key = 0;
	Wstring rest(text);
	rest.ToLower();
	Wstring head(rest);
	head.Resize(5);
	if (head == "ctrl-") {
		key = 0x200;
		rest.TrimRange(0, 5);
	}
	head = rest;
	head.Resize(4);
	if (head == "alt-") {
		key |= 0x400;
		rest.TrimRange(0, 4);
	}
	head = rest;
	head.Resize(6);
	if (head == "shift-") {
		key |= 0x100;
		rest.TrimRange(0, 6);
	}
	unsigned code = 0;
	std::size_t const length = rest.Length();
	if (length == 1) {
		code = static_cast<unsigned>(static_cast<int>(static_cast<signed char>(rest.GetChar(0))) - 0x20);
	} else if (length != 0) {
		for (int i = 1; i >= 0; --i) {
			if (!(rest != Names[i].Name)) {
				code = Names[i].Key;
				break;
			}
		}
	}
	if (code == 0) {
		return 0;
	}
	return key | code;
}

// gamemd 0x4F2140 GraphicMenu::GraphicMenu() (?)
GraphicMenu::GraphicMenu() : BackgroundName("Title.PCX"), ThemeName("Intro")
{
}

// gamemd 0x4F21A0 GraphicMenu::~GraphicMenu()
// gamemd 0x4F2830 GraphicMenu::~GraphicMenu() (deleting)
GraphicMenu::~GraphicMenu()
{
	for (MenuItemCursor cursor(&Items, 0); cursor.IsValid(); cursor.Next()) {
		GraphicMenuItem * const item = cursor.Vector->Items[cursor.Index];
		if (item != nullptr) {
			delete item; // slot 0 with 1
		}
	}
	DSurface::Alternate->Fill(0); // slot 6
	DSurface::Hidden->Fill(0);    // slot 6
	DSurface::Primary->CopyFromWhole(DSurface::Hidden, false, true); // slot 1
	// Items (+0x58), ThemeName, BackgroundName and Engine follow.
}

// gamemd 0x4F2640 GraphicMenu::Set_Background(MSAnim *) (?)
void GraphicMenu::Set_Background(MSAnim * background)
{
	if (Background != nullptr) { // +0x54
		Engine.Replace(Background, background); // the arguments as the original passes them
		Background = background;
		return;
	}
	Engine.Add(background);
	Background = background;
}

// gamemd 0x4F2280 GraphicMenu::Enable_Item(int, bool) (?)
// (Not a ledger function; no caller in the executable.)
void GraphicMenu::Enable_Item(int id, bool enabled)
{
	for (MenuItemCursor cursor(&Items, 0); cursor.IsValid(); cursor.Next()) {
		GraphicMenuItem * const item = cursor.Vector->Items[cursor.Index];
		if (item->ID == id) { // +0x04
			item->Set_Enabled(enabled);
		}
	}
}

// gamemd 0x4F2680 GraphicMenu::Set_Theme(Wstring const &) (?)
void GraphicMenu::Set_Theme(Wstring const & name)
{
	ThemeName = name; // +0x50; 0x7B4940
}

// gamemd 0x4F2800 GraphicMenu::Set_Background_Name(Wstring const &) (?)
void GraphicMenu::Set_Background_Name(Wstring const & name)
{
	BackgroundName = name; // +0x4C; 0x7B4940
}

// gamemd 0x4F2690 GraphicMenu::Add_Item(GraphicMenuItem *) (?)
void GraphicMenu::Add_Item(GraphicMenuItem * item)
{
	Items.AddItem(item); // +0x58; in line, the answer dropped
}

// gamemd 0x4F26E0 GraphicMenu::Item_At(Point2D const &) (?)
GraphicMenuItem * GraphicMenu::Item_At(Point2D const & point)
{
	MenuItemCursor cursor(&Items, 0); // vtable 0x7EA644
	for (; cursor.IsValid(); cursor.Next()) {
		if (cursor.Vector->Items[cursor.Index]->Contains(point)) { // slot 2
			break;
		}
	}
	return cursor.IsValid() ? cursor.Vector->Items[cursor.Index] : nullptr;
}

// gamemd 0x4F2770 GraphicMenu::Item_For_Key(unsigned int) (?)
GraphicMenuItem * GraphicMenu::Item_For_Key(unsigned key)
{
	MenuItemCursor cursor(&Items, 0); // vtable 0x7EA644
	for (; cursor.IsValid(); cursor.Next()) {
		if (cursor.Vector->Items[cursor.Index]->Handles_Key(key)) { // slot 1
			break;
		}
	}
	return cursor.IsValid() ? cursor.Vector->Items[cursor.Index] : nullptr;
}

// gamemd 0x4F28C0 VectorCursor<GraphicMenuItem *, DynamicVectorClass<GraphicMenuItem *>>::~VectorCursor() (deleting)
template<>
MenuItemCursor::~VectorCursor()
{
}

// gamemd 0x4F28B0 VectorCursor<GraphicMenuItem *, DynamicVectorClass<GraphicMenuItem *>>::IsValid() const (?)
template<>
bool MenuItemCursor::IsValid() const
{
	return Index < static_cast<unsigned>(Vector->Count); // +0x10
}

// gamemd 0x4F2B40 VectorCursor<GraphicMenuItem *, DynamicVectorClass<GraphicMenuItem *>>::Next() (?)
template<>
void MenuItemCursor::Next()
{
	++Index;
}

// gamemd 0x4F2B50 VectorCursor<GraphicMenuItem *, DynamicVectorClass<GraphicMenuItem *>>::Previous() (?)
template<>
void MenuItemCursor::Previous()
{
	--Index;
}

// gamemd 0x4F3FD0 VectorCursor<unsigned int, DynamicVectorClass<unsigned int>>::~VectorCursor() (deleting)
template<>
MenuKeyCursor::~VectorCursor()
{
}

// gamemd 0x4F3FC0 VectorCursor<unsigned int, DynamicVectorClass<unsigned int>>::IsValid() const (?)
template<>
bool MenuKeyCursor::IsValid() const
{
	return Index < static_cast<unsigned>(Vector->Count); // +0x10
}

// gamemd 0x4F3FF0 VectorCursor<unsigned int, DynamicVectorClass<unsigned int>>::Next() (?)
template<>
void MenuKeyCursor::Next()
{
	++Index;
}

// gamemd 0x4F4000 VectorCursor<unsigned int, DynamicVectorClass<unsigned int>>::Previous() (?)
template<>
void MenuKeyCursor::Previous()
{
	--Index;
}

// The items' INI readers. Each is a __fastcall in the executable (the
// section in ECX, the INI in EDX); the keys and defaults are temporaries
// made for each read, as the original makes them.

// gamemd 0x4F2C70 GraphicMenuAnimItem::Read_INI(Wstring &, INIClass &, MSEngine *, Point2D const *) (?)
GraphicMenuItem * GraphicMenuAnimItem::Read_INI(Wstring & section, INIClass & ini, MSEngine * engine,
	Point2D const * offset)
{
	Wstring idKey("ID"); // 0x81F550
	int const id = ini.ReadInteger(section, idKey, -1);
	if (id == -1) {
		return nullptr;
	}

	Wstring image;
	{
		Wstring none(""); // 0x889F64
		Wstring key("Image"); // 0x819420
		ini.ReadString(section, key, none, image);
	}
	if (image.Length() == 0) {
		return nullptr;
	}
	Wstring palette;
	{
		Wstring none("");
		Wstring key("Palette"); // 0x824254
		ini.ReadString(section, key, none, palette);
	}
	if (palette.Length() == 0) {
		return nullptr;
	}

	Point2D origin{0, 0};
	{
		Wstring key("Origin"); // 0x82424C
		Point2D read;
		origin = ini.ReadPoint2D(read, section, key, origin);
	}
	origin.X += offset->X;
	origin.Y += offset->Y;

	RectangleStruct rect{0, 0, 0, 0};
	{
		Wstring key("ActiveRect"); // 0x824240
		int const fallback[4] = {0, 0, 0, 0};
		int read[4];
		int const * const four = ini.Read4Integers(read, section, key, fallback);
		rect = RectangleStruct{four[0], four[1], four[2], four[3]};
	}
	rect.X += offset->X;
	rect.Y += offset->Y;

	bool const loop = ini.ReadBool(section.PeekBuffer(), "Loop", true); // 0x824238
	int rate;
	{
		Wstring key("Rate"); // 0x8185A4
		rate = ini.ReadInteger(section, key, 5);
	}
	// operator new 0x28 and the constructor 0x4F2F10.
	return new GraphicMenuAnimItem(id, engine, origin, rect, image, palette, rate, loop);
}

// gamemd 0x4F3140 GraphicMenuImageItem::Read_INI(Wstring &, INIClass &, MSEngine *, Point2D const *) (?)
GraphicMenuItem * GraphicMenuImageItem::Read_INI(Wstring & section, INIClass & ini, MSEngine * engine,
	Point2D const * offset)
{
	Wstring idKey("ID");
	int const id = ini.ReadInteger(section, idKey, -1);
	if (id == -1) {
		return nullptr;
	}

	Point2D origin{0, 0};
	{
		Wstring key("Origin");
		Point2D read;
		origin = ini.ReadPoint2D(read, section, key, origin);
	}
	origin.X += offset->X;
	origin.Y += offset->Y;

	RectangleStruct rect{0, 0, 0, 0};
	{
		Wstring key("ActiveRect");
		int const fallback[4] = {0, 0, 0, 0};
		int read[4];
		int const * const four = ini.Read4Integers(read, section, key, fallback);
		rect = RectangleStruct{four[0], four[1], four[2], four[3]};
	}
	rect.X += offset->X;
	rect.Y += offset->Y;

	// Each string empty by default; none of them is required.
	auto const readString = [&](char const * name, Wstring & result) {
		Wstring none("");
		Wstring key(name);
		ini.ReadString(section, key, none, result);
	};
	Wstring image;
	Wstring highlighted;
	Wstring disabled;
	readString("Image", image);             // 0x819420
	readString("Highlighted", highlighted); // 0x8242CC
	readString("Disabled", disabled);       // 0x8242C0
	Wstring sound;
	readString("HighlightSound", sound);    // 0x8242B0
	Wstring movie;
	readString("SelectVQ", movie);          // 0x8242A4

	// operator new 0x38 and the constructor 0x4F3460.
	return new GraphicMenuImageItem(id, engine, origin, rect, image, highlighted, disabled, sound, movie);
}

// gamemd 0x4F3B80 GraphicMenuShortcutItem::Read_INI(Wstring &, INIClass &) (?)
GraphicMenuItem * GraphicMenuShortcutItem::Read_INI(Wstring & section, INIClass & ini)
{
	int id;
	{
		Wstring key("ID");
		id = ini.ReadInteger(section, key, -1);
	}
	if (id == -1) {
		return nullptr;
	}
	Wstring keys;
	{
		Wstring none("");
		Wstring key("Keys"); // 0x824340
		ini.ReadString(section, key, none, keys);
	}
	// operator new 0x28 and the constructor 0x4F3C40.
	return new GraphicMenuShortcutItem(id, keys);
}

// gamemd 0x4F38B0 GraphicMenuItem::Read_INI(Wstring &, INIClass &, MSEngine *, Point2D const *) (?)
GraphicMenuItem * GraphicMenuItem::Read_INI(Wstring & section, INIClass & ini, MSEngine * engine,
	Point2D const * offset)
{
	Wstring type;
	{
		Wstring none("");
		Wstring key("Type"); // 0x824314
		ini.ReadString(section, key, none, type);
	}

	GraphicMenuItem * item = nullptr;
	if (type == "Image") { // 0x7B4710
		item = GraphicMenuImageItem::Read_INI(section, ini, engine, offset);
	} else if (type == "Shortcut") { // 0x824308
		item = GraphicMenuShortcutItem::Read_INI(section, ini);
	} else if (type == "Anim") { // 0x817448
		item = GraphicMenuAnimItem::Read_INI(section, ini, engine, offset);
	} else {
		return nullptr;
	}
	if (item == nullptr) {
		return nullptr;
	}

	Wstring sound;
	bool found;
	{
		Wstring none("");
		Wstring key("SelectSound"); // 0x8242FC
		found = ini.ReadString(section, key, none, sound) > 0;
	}
	if (found) {
		// operator new of MenuSoundSize bytes; a block that did not come
		// is a null sound, as the original stores it.
		void * const block = ::operator new(MenuSoundSize, std::nothrow);
		item->SelectSound = block != nullptr // +0x0C
			? new (block) MenuSound(Wstring("SelectSound"), sound) // 0x5D0470
			: nullptr;
	}
	return item;
}

// gamemd 0x4F1B80 GraphicMenu::Load(Wstring const &, Wstring &) (?)
GraphicMenu * GraphicMenu::Load(Wstring const & fileName, Wstring & section)
{
	CCFileClass file(fileName); // 0x473A30
	if (!file.Exists(false)) { // 0x473C50
		return nullptr;
	}
	// The executable's INI is an INIClass with the vtable 0x7EA5F4, its
	// constructor in line; INIClass's own Load and destructor are called.
	INIClass ini;
	GraphicMenu * menu = nullptr;
	if (ini.Load(file, false)) { // 0x525A10; "1 or more"
		menu = Read_INI(ini, section);
	}
	return menu; // ~INIClass 0x5256F0, then the file's 0x43AE50, 0x431B80
}

// gamemd 0x4F1CA0 GraphicMenu::Read_INI(INIClass &, Wstring &) (?)
GraphicMenu * GraphicMenu::Read_INI(INIClass & ini, Wstring & section)
{
	if (ini.GetSection(section.PeekBuffer()) == nullptr) { // 0x7B5440, 0x526810
		return nullptr;
	}
	// operator new 0x70; the constructor (0x4F2140) is in line here.
	GraphicMenu * const menu = new GraphicMenu();

	Wstring name;
	bool named;
	{
		Wstring none("");
		Wstring key("Background"); // 0x8241B4
		named = ini.ReadString(section, key, none, name) > 0;
	}
	// The name as read and ".PCX" (0x8241AC), stored whether there is one
	// or not (0x7B4DA0, 0x7B4940); kept to the end, as the original keeps it.
	Wstring const picture = name + ".PCX";
	menu->BackgroundName = picture; // +0x4C

	Point2D offset{0, 0};
	if (named) {
		Wstring const vqa = name + ".VQA"; // 0x8241A4
		MSAnim * background = nullptr;
		if (CCFileClass(vqa).Exists(false)) { // slot 5; the file goes at once
			// operator new 0x30 and 0x5CCC30. (The original goes on to the
			// next kind also when the block does not come.)
			background = new MSVQAnim(vqa, DSurface::Alternate, &menu->Engine.Anims, true);
		}
		if (background == nullptr) {
			Wstring const bik = name + ".BIK"; // 0x82419C
			if (CCFileClass(bik).Exists(false)) {
				RectangleStruct const area{0, 0, Drawing::RenderWidth, Drawing::RenderHeight}; // 0x8A00A4, 0x8A00A8
				// operator new 0x3C and 0x5CC760.
				background = new MSBinkAnim(bik, DSurface::Alternate, &menu->Engine.Anims, area, true);
			}
		}
		if (background == nullptr) {
			// operator new 0x3C and 0x5CE4A0, of a copy of the ".PCX" name's text.
			background = new MSPCXAnim(Wstring(picture.PeekBuffer()), &menu->Engine.Anims, true);
		}
		// Set_Background (0x4F2640), in line.
		if (menu->Background != nullptr) { // +0x54
			menu->Engine.Replace(menu->Background, background);
		} else {
			menu->Engine.Add(background);
		}
		menu->Background = background;
		RectangleStruct area;
		RectangleStruct const * const place = background->GetRect(&area); // slot 6
		offset = Point2D{place->X, place->Y};
	}

	{
		Wstring none("");
		Wstring key("Theme"); // 0x824194
		// The background's name's object holds the theme from here on.
		if (ini.ReadString(section, key, none, name) > 0) {
			menu->ThemeName = name; // +0x50
		}
	}

	int last;
	{
		Wstring key("ItemMax"); // 0x82418C
		last = ini.ReadInteger(section, key, 100);
	}
	for (int index = 0; index <= last; ++index) {
		char number[0x40];
		std::sprintf(number, "%d", index); // 0x7C8EF4, 0x817F6C
		bool listed;
		{
			Wstring none("");
			Wstring key(number);
			listed = ini.ReadString(section, key, none, name) > 0;
		}
		if (!listed) {
			continue;
		}
		GraphicMenuItem * const item = GraphicMenuItem::Read_INI(name, ini, &menu->Engine, &offset); // 0x4F38B0
		if (item != nullptr) {
			menu->Items.AddItem(item); // in line; Items +0x58
		}
	}
	return menu;
}

// gamemd 0x4F2300 GraphicMenu::Run() (?)
int GraphicMenu::Run()
{
	ThemeClass & theme = ThemeClass::Instance; // 0xA83D10
	theme.Play(theme.FindIndex(ThemeName.PeekBuffer())); // 0x721210, 0x720BB0
	DSurface::Alternate->Fill(0); // slot 6
	DSurface::Hidden->Fill(0);    // slot 6
	DSurface::Primary->CopyFromWhole(DSurface::Hidden, false, true); // slot 1

	bool chosen = false;
	GraphicMenuItem * current = nullptr;
	InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720
	if (Background != nullptr) {
		Engine.Wait_For(Background, 300000); // 0x5D1DF0
	}
	RectangleStruct size;
	DSurface::Alternate->GetRect(&size); // slot 30; its answer is passed and not read
	Engine.DrawToBackground_All(0);      // 0x5D26C0
	Engine.Redraw_All();                 // 0x5D1E50

	// The first item `asks` says yes to, walked with a cursor (vtable
	// 0x7EA644) from the first.
	auto const first = [this](auto const & asks) -> GraphicMenuItem * {
		MenuItemCursor cursor(&Items, 0);
		while (cursor.IsValid() && !asks(cursor.Vector->Items[cursor.Index])) {
			cursor.Next();
		}
		return cursor.IsValid() ? cursor.Vector->Items[cursor.Index] : nullptr;
	};

	do {
		WWMouseClass * const mouse = WWMouseClass::Instance; // 0x887640
		mouse->HideCursor(); // slot 3
		Engine.Pause_While_Unfocused(); // 0x5D2530
		WWMouseClass::Instance->ShowCursor(); // slot 4
		Point2D point;
		point.Y = WWMouseClass::Instance->GetY(); // slot 12, asked first
		point.X = WWMouseClass::Instance->GetX(); // slot 11

		if (InputManagerClass::Instance->Check() == 0) { // 0x54F000
			GraphicMenuItem * const hit = first([&](GraphicMenuItem * item) { return item->Contains(point); });
			if (hit != current) {
				if (current != nullptr) {
					current->Set_Selected(false); // 0x4F3A90
				}
				current = hit;
				if (hit != nullptr) {
					hit->Set_Selected(true);
				}
			}
		} else {
			unsigned const key = InputManagerClass::Instance->Get(); // 0x54F050; the 16-bit key
			GraphicMenuItem * hit;
			if (key == 1 || key == 0xD) {
				hit = first([&](GraphicMenuItem * item) { return item->Contains(point); }); // slot 2
			} else {
				hit = first([&](GraphicMenuItem * item) { return item->Handles_Key(key); }); // slot 1
			}
			if (hit != nullptr) {
				if (current != hit) {
					if (current != nullptr) {
						current->Set_Selected(false);
					}
					hit->Set_Selected(true);
					current = hit;
				}
				chosen = true;
			}
		}
		Engine.Run(1); // 0x5D2410
	} while (!chosen);

	if (current != nullptr) {
		current->Activate(&Engine); // slot 3
	}
	Mouse_Release_Hold(); // 0x622610
	theme.Queue(-3); // 0x720B20
	return current != nullptr ? current->ID : -1; // +0x04
}
