// The network pass's forwarding seams (pending/seams_net.h).

#include "pending/seams_net.h"

#include "runtime/pending.h"

// pending 0x4A9840 DisplayClass::ScrollMap(int, int *, bool)
bool Seam::DisplayClass_ScrollMap(DisplayClass * self, int direction, int * distance, bool really)
{
	return Pending::Call<bool>(0x4A9840, self, direction, distance, really);
}

// pending 0x4F4320 GScreenClass::GetInputAndUpdate(DWORD &, int &, int &)
void Seam::MapClass_GetInputAndUpdate(MapClass * self, unsigned * key, int * x, int * y)
{
	Pending::Call<void>(0x4F4320, self, key, x, y);
}

// pending 0x4D2370 FUN_004D2370()
void Seam::Foot_Unknown4D2370()
{
	Pending::Call<void>(0x4D2370);
}

// pending 0x55AFB0 LogicClass::Update()
void Seam::LogicClass_Update(LogicClass * self)
{
	Pending::Call<void>(0x55AFB0, self);
}

// pending 0x637550 FUN_00637550()
void Seam::Planning_Unknown637550()
{
	Pending::Call<void>(0x637550);
}

// pending 0x637270 FUN_00637270()
void Seam::Planning_Unknown637270()
{
	Pending::Call<void>(0x637270);
}

// pending 0x643C50 ProgressScreenClass::SetPlayerProgress(int, double, int, int)
void Seam::ProgressScreenClass_SetPlayerProgress(ProgressScreenClass * self, int player, double percent, int a, int b)
{
	Pending::Call<void>(0x643C50, self, player, percent, a, b);
}

// pending 0x474430 CCINIClass::WriteCCFile(FileClass *, bool)
void Seam::CCINIClass_WriteCCFile(CCINIClass * self, FileClass * file, bool digest)
{
	Pending::Call<void>(0x474430, self, file, digest);
}

// pending 0x4A50A0 FUN_004A50A0(int)
void Seam::Delay_Ticks(int ticks)
{
	Pending::Call<void>(0x4A50A0, ticks);
}

// pending 0x5BB6E0 FUN_005BB6E0(int)
void Seam::ModemRegistryEntry_Construct(ModemRegistryEntry * self, int index)
{
	Pending::Call<void>(0x5BB6E0, self, index);
}

// pending 0x5BBEE0 FUN_005BBEE0()
// (The serial manager calls it through its thunk 0x5BBED0.)
void Seam::ModemRegistryEntry_Destruct(ModemRegistryEntry * self)
{
	Pending::Call<void>(0x5BBEE0, self);
}
