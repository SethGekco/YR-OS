#include "session/playerprofile.h"

#include "runtime/pending.h"
#include "runtime/wstring.h"

// pending 0x778A20 PlayerProfile::Load(Wstring const &) (?)
void PlayerProfile::Load(RefCountPtr & profile, Wstring const & name)
{
	Pending::Call<void>(0x778A20, &profile, &name);
}

// pending 0x77A080 PlayerProfile::Save(Wstring const &) (?)
void PlayerProfile::Save(Wstring const & name)
{
	Pending::Call<void>(0x77A080, this, &name);
}

// gamemd 0x77A870 PlayerProfile::Add_Wins(int) (?)
void PlayerProfile::Add_Wins(int count)
{
	if (Wins != -1) { // +0x2C
		Changed = true; // +0x08
		Wins += count;
	}
}

// gamemd 0x77A890 PlayerProfile::Add_Losses(int) (?)
void PlayerProfile::Add_Losses(int count)
{
	if (Losses != -1) { // +0x30
		Changed = true;
		Losses += count;
	}
}

// gamemd 0x77A8B0 PlayerProfile::Add_Disconnects(int) (?)
void PlayerProfile::Add_Disconnects(int count)
{
	if (Disconnects != -1) { // +0x34
		Changed = true;
		Disconnects += count;
	}
}
