#include "pending/seams_net.h"

#include "runtime/pending.h"

// pending 0x663D60 FUN_00663d60
char Seam::Peers_Channel(int id)
{
	return Pending::Call<char>(0x663D60, id);
}

// pending 0x64DE80 FUN_0064de80
void Seam::Add_CRC(unsigned * crc, int value)
{
	Pending::Call<void>(0x64DE80, crc, value);
}
