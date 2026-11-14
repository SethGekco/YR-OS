// The middle range's forwarding seams (pending/seams_middle.h).

#include "pending/seams_middle.h"

#include "runtime/pending.h"

// pending 0x4125F0 FUN_004125F0()
int Seam::Audio_Unknown4125F0()
{
	return Pending::Call<int>(0x4125F0);
}

// pending 0x412600 FUN_00412600()
int Seam::Audio_Unknown412600()
{
	return Pending::Call<int>(0x412600);
}

// pending 0x4E24A0 FUN_004E24A0()
unsigned Seam::Clock_Unknown4E24A0()
{
	return Pending::Call<unsigned>(0x4E24A0);
}

// 0x4116A0, not in the ledger (no marker)
unsigned Seam::Audio_Unknown4116A0(VQAHandle * handle)
{
	return Pending::Call<unsigned>(0x4116A0, handle);
}

// 0x411820, not in the ledger (no marker)
int Seam::Audio_Unknown411820(VQAHandle * handle, int command, void * data, int size)
{
	return Pending::Call<int>(0x411820, handle, command, data, size);
}

// pending 0x42F070 FUN_0042F070(BaseClass *, IStream *)
long Seam::BaseClass_Save(BaseClass * base, IStream * stream)
{
	return Pending::Call<long>(0x42F070, base, stream);
}

// pending 0x49FB70 FUN_0049FB70(CounterClass const *, IStream *)
long Seam::CounterClass_Save(CounterClass const * counter, IStream * stream)
{
	return Pending::Call<long>(0x49FB70, counter, stream);
}

// pending 0x42EE30 FUN_0042EE30(BaseClass *, IStream *)
long Seam::BaseClass_Load(BaseClass * base, IStream * stream)
{
	return Pending::Call<long>(0x42EE30, base, stream);
}

// pending 0x42F1E0 FUN_0042F1E0(BaseClass *)
void Seam::BaseClass_NoInit(BaseClass * base)
{
	Pending::Call<void>(0x42F1E0, base);
}

// pending 0x49FBE0 FUN_0049FBE0(CounterClass *, IStream *)
long Seam::CounterClass_Load(CounterClass * counter, IStream * stream)
{
	return Pending::Call<long>(0x49FBE0, counter, stream);
}

// pending 0x49F9B0 FUN_0049F9B0(CounterClass *)
void Seam::CounterClass_NoInit(CounterClass * counter)
{
	Pending::Call<void>(0x49F9B0, counter);
}

// pending 0x42EBE0 FUN_0042EBE0(BaseClass *, CCINIClass &, char const *)
void Seam::BaseClass_Read_INI(BaseClass * base, CCINIClass & ini, char const * section)
{
	Pending::Call<void>(0x42EBE0, base, &ini, section);
}
