// VERIFIES 0x697E70 (SessionClass::Am_I_Master). Expected values worked out
// by hand from the pseudocode.
#include "session/sessionclass.h"

#include "house/houseclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Copy(WideChar * dest, WideChar const * text)
{
	while ((*dest++ = *text++) != 0) {
	}
}

} // namespace

int main()
{
	SessionClass & session = SessionClass::Instance;
	HouseClass h0;
	HouseClass h1;
	HouseClass ai;
	h0.ArrayIndex = 0;
	h1.ArrayIndex = 1;
	ai.ArrayIndex = 2;
	h0.IsHumanPlayer = true;
	h1.IsHumanPlayer = true;
	Copy(h0.UIName, u"boss");
	Copy(h1.UIName, u"Other");
	HouseClass * houses[3] = {&ai, &h0, &h1};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = &h1;

	// Internet: by id first.
	session.GameMode = static_cast<int>(GameMode::Internet);
	session.MasterPlayerID = 1;
	Check("the id names the master", session.Am_I_Master(&h1) && !session.Am_I_Master(&h0));
	Check("null asks about the current player", session.Am_I_Master(nullptr));
	// Then by name, ignoring case.
	session.MasterPlayerID = -1;
	Copy(session.MasterPlayerName, u"BOSS");
	Check("the name names the master", session.Am_I_Master(&h0));
	Check("another name falls through to the first live human", !session.Am_I_Master(&h1));
	h0.Defeated = true;
	Check("a defeated house is skipped in the fallback", session.Am_I_Master(&h1));
	Check("but the name still works", session.Am_I_Master(&h0));
	h0.Defeated = false;

	// Other modes: the first human house not defeated.
	session.GameMode = static_cast<int>(GameMode::Skirmish);
	Check("skirmish: the first live human", session.Am_I_Master(&h0) && !session.Am_I_Master(&h1) && !session.Am_I_Master(&ai));
	h0.Defeated = true;
	Check("once defeated the next human is master", !session.Am_I_Master(&h0) && session.Am_I_Master(&h1));
	h1.Defeated = true;
	Check("no live human: nobody", !session.Am_I_Master(&h0) && !session.Am_I_Master(&h1) && !session.Am_I_Master(&ai));
	HouseClass::CurrentPlayer = nullptr;
	session.GameMode = static_cast<int>(GameMode::Internet);
	session.MasterPlayerID = 0;
	Check("internet with no player at all: the fallback, nobody", !session.Am_I_Master(nullptr));

	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
