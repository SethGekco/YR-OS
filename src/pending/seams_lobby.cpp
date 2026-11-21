#include "pending/seams_lobby.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x5DBB60 FUN_005dbb60()
void NetShare_LAN_Options_Text(char * buffer)
{
	Pending::Call<void>(0x5DBB60, buffer);
}

} // namespace Seam
