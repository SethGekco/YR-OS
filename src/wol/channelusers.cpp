// The channel's users (wol/channelusers.h), wave 20b (upper range).

#include "wol/channelusers.h"

#include "runtime/pending.h"

// pending 0x785740 WOL::User_Left(TUser *) (?)
void WOL::User_Left(TUser * user)
{
	Pending::Call<void>(0x785740, user);
}
