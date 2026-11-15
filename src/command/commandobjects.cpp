// The object-cycling keyboard commands: NextObjectCommandClass and
// PrevObjectCommandClass (command/commands.h).

#include "command/commands.h"

#include "display/displayclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "text/stringtable.h"

namespace {

// The source file the commands' texts name to the string table.
char const InitSource[] = "D:\\ra2mdpost\\Init.CPP"; // 0x825FB8

// The four modes both commands end first (on the Map object 0x87F7E8).
void End_Modes()
{
	DisplayClass & display = DisplayClass::Instance;
	display.SetTogglePowerMode(0);     // 0x4AC820
	display.SetWaypointMode(0, false); // 0x4AC700
	display.SetRepairMode(0);          // 0x4AC8C0
	display.SetSellMode(0);            // 0x4AC660
}

// The first selected object, null without one.
ObjectClass * First_Selected()
{
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	return selected.Count == 0 ? nullptr : selected.Items[0]; // 0xA8ECC8; 0xA8ECBC
}

// `object` (when not null) becomes the only one selected, the view moves
// to it and the sidebar is redrawn.
void Select_Only(ObjectClass * object)
{
	if (object == nullptr) {
		return;
	}
	MapClass::UnselectAll(); // 0x48DC90
	object->Select();        // slot 83 (+0x14C), its answer dropped
	MapClass::Instance.CenterMap();       // 0x4AE290
	MapClass::Instance.RedrawSidebar(1);  // 0x4F42F0
}

} // namespace

// gamemd 0x538300 NextObjectCommandClass::~NextObjectCommandClass()
NextObjectCommandClass::~NextObjectCommandClass()
{
}

// gamemd 0x5365A0 NextObjectCommandClass::GetName() const
char const * NextObjectCommandClass::GetName() const
{
	return "NextObject"; // 0x827234
}

// gamemd 0x5365B0 NextObjectCommandClass::GetUIName() const
WideChar const * NextObjectCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_NEXT_OBJECT", nullptr, InitSource, 0x197E);
}

// gamemd 0x5365D0 NextObjectCommandClass::GetUICategory() const
WideChar const * NextObjectCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_SELECTION", nullptr, InitSource, 0x1980); // 0x827250
}

// gamemd 0x5365F0 NextObjectCommandClass::GetUIDescription() const
WideChar const * NextObjectCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_NEXT_OBJECT_DESC", nullptr, InitSource, 0x1982);
}

// gamemd 0x536610 NextObjectCommandClass::Execute(WWKey) const
void NextObjectCommandClass::Execute(unsigned) const
{
	End_Modes();
	// MERGE: the Map object; MapClass's walk (0x4AA2B0).
	Select_Only(MapClass::Instance.NextObject(First_Selected()));
}

// gamemd 0x5382E0 PrevObjectCommandClass::~PrevObjectCommandClass()
PrevObjectCommandClass::~PrevObjectCommandClass()
{
}

// gamemd 0x536A10 PrevObjectCommandClass::GetName() const
char const * PrevObjectCommandClass::GetName() const
{
	return "PreviousObject"; // 0x8273B0
}

// gamemd 0x536A20 PrevObjectCommandClass::GetUIName() const
WideChar const * PrevObjectCommandClass::GetUIName() const
{
	return StringTable::LoadString("TXT_PREV_OBJECT", nullptr, InitSource, 0x1AA1); // 0x8273C0
}

// gamemd 0x536A40 PrevObjectCommandClass::GetUICategory() const
WideChar const * PrevObjectCommandClass::GetUICategory() const
{
	return StringTable::LoadString("TXT_SELECTION", nullptr, InitSource, 0x1AA3);
}

// gamemd 0x536A60 PrevObjectCommandClass::GetUIDescription() const
WideChar const * PrevObjectCommandClass::GetUIDescription() const
{
	return StringTable::LoadString("TXT_PREV_OBJECT_DESC", nullptr, InitSource, 0x1AA5); // 0x8273D0
}

// gamemd 0x536A80 PrevObjectCommandClass::Execute(WWKey) const
void PrevObjectCommandClass::Execute(unsigned) const
{
	End_Modes();
	// MERGE: the Map object; DisplayClass's walk (0x4AA380).
	Select_Only(DisplayClass::Instance.NextObject(First_Selected()));
}
