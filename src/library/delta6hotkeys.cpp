// Library Delta 6 (Phobos 0.5): the Deselect Object and Deselect 5
// Objects hotkeys; delta6.h.
//
// Two keyboard commands (no key bound; KEYBOARDMD.INI or the options'
// keyboard page binds them), in Delta 2's command class (the Interface
// category), named "DeselectObject" and "DeselectObject5" with the
// CSF entries TXT_DESELECT, TXT_DESELECT_DESC, TXT_DESELECT5 and
// TXT_DESELECT5_DESC (English text of our own where the strings file has
// none): each takes one or five objects out of the current selection,
// the last selected first (modelled: the page does not say which), through
// ObjectClass::Deselect (gamemd's: the object stops being followed too).
// Selection is this computer's own, so nothing goes to the other players.

#include "library/delta6.h"

#include "library/delta2.h"
#include "object/objectclass.h"

namespace Library {
namespace Delta6 {

namespace {

void Run_Deselect()
{
	Deselect_Last(1);
}

void Run_Deselect_Five()
{
	Deselect_Last(5);
}

} // namespace

int Deselect_Last(int count)
{
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects;
	int done = 0;
	while (done < count && selected.Count > 0) {
		int const before = selected.Count;
		ObjectClass * const last = selected.Items[before - 1];
		if (last != nullptr) {
			last->Deselect();
		}
		if (selected.Count == before) {
			// Not taken out (a selection that does not know it is
			// selected): out by hand, as Deselect would.
			selected.RemoveItem(before - 1);
			if (last != nullptr) {
				last->IsSelected = false;
			}
		}
		++done;
	}
	return done;
}

void Add_Commands()
{
	if (!In_Series()) {
		return;
	}
	Delta2::Add_Command("DeselectObject", "TXT_DESELECT", u"Deselect Object", "TXT_DESELECT_DESC",
		u"Takes the last selected object out of the selection.", Run_Deselect);
	Delta2::Add_Command("DeselectObject5", "TXT_DESELECT5", u"Deselect 5 Objects", "TXT_DESELECT5_DESC",
		u"Takes the last five selected objects out of the selection.", Run_Deselect_Five);
}

} // namespace Delta6
} // namespace Library
