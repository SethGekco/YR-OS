#include "scenario/dropshiploadout.h"

#include "runtime/pending.h"

// pending 0x4B6C30 Dropship_Loadout() (?)
void Dropship_Loadout()
{
	Pending::Call<void>(0x4B6C30);
}
