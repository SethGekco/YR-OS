#include "pending/seams_execute.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4F9B70 HouseClass::MakeAlly(HouseClass*, bool)
void HouseClass_MakeAlly(HouseClass * self, HouseClass * other, bool announce)
{
	Pending::Call<void>(0x4F9B70, self, other, announce);
}

// pending 0x4F9F90 HouseClass::MakeEnemy(HouseClass*, bool)
void HouseClass_MakeEnemy(HouseClass * self, HouseClass * other, bool announce)
{
	Pending::Call<void>(0x4F9F90, self, other, announce);
}

// pending 0x4FC6D0 HouseClass::DestroyAll()
void HouseClass_DestroyAll(HouseClass * self)
{
	Pending::Call<void>(0x4FC6D0, self);
}

// pending 0x501400 HouseClass::AllToHunt()
void HouseClass_AllToHunt(HouseClass * self)
{
	Pending::Call<void>(0x501400, self);
}

// pending 0x50D6D0 HouseClass::sub_50D6D0(CellStruct)
void HouseClass_sub_50D6D0(HouseClass * self, CellStruct cell)
{
	Pending::Call<void>(0x50D6D0, self, cell);
}

// pending 0x50C210 HouseClass::sub_50C210()
void HouseClass_sub_50C210(HouseClass * self)
{
	Pending::Call<void>(0x50C210, self);
}

// pending 0x4549B0 BuildingClass::sub_4549B0()
void BuildingClass_sub_4549B0(BuildingClass * self)
{
	Pending::Call<void>(0x4549B0, self);
}

// pending 0x457DE0 BuildingClass::sub_457DE0(int, int)
void BuildingClass_sub_457DE0(BuildingClass * self, int first, int second)
{
	Pending::Call<void>(0x457DE0, self, first, second);
}

// pending 0x70D990 TechnoClass::sub_70D990(bool)
int TechnoClass_sub_70D990(TechnoClass * self, bool flag)
{
	return Pending::Call<int>(0x70D990, self, flag);
}

// pending 0x70F120 sub_70F120(FootClass *, int)
void sub_70F120(FootClass * techno, int bubble)
{
	Pending::Call<void>(0x70F120, techno, bubble);
}

// pending 0x57B790 MapClass::sub_57B790(CellStruct *)
void MapClass_sub_57B790(MapClass * self, CellStruct * cell)
{
	Pending::Call<void>(0x57B790, self, cell);
}

// pending 0x578710 MapClass::sub_578710()
CellClass * MapClass_sub_578710(MapClass * self)
{
	return Pending::Call<CellClass *>(0x578710, self);
}

// pending 0x567F70 MapClass::sub_567F70(CoordStruct *, int)
void MapClass_sub_567F70(MapClass * self, CoordStruct * coords, int radius)
{
	Pending::Call<void>(0x567F70, self, coords, radius);
}

// pending 0x578100 MapClass::sub_578100()
void MapClass_sub_578100(MapClass * self)
{
	Pending::Call<void>(0x578100, self);
}

// pending 0x581F50 MapClass::sub_581F50()
void MapClass_sub_581F50(MapClass * self)
{
	Pending::Call<void>(0x581F50, self);
}

// pending 0x588AC0 MapClass::sub_588AC0()
void MapClass_sub_588AC0(MapClass * self)
{
	Pending::Call<void>(0x588AC0, self);
}

// pending 0x586AC0 MapClass::sub_586AC0(CellStruct *, CellStruct *, bool)
CellStruct * MapClass_sub_586AC0(MapClass * self, CellStruct * result, CellStruct * cell, bool flag)
{
	return Pending::Call<CellStruct *>(0x586AC0, self, result, cell, flag);
}

// pending 0x577C90 MapClass::sub_577C90(HouseClass *)
void MapClass_sub_577C90(MapClass * self, HouseClass * house)
{
	Pending::Call<void>(0x577C90, self, house);
}

// pending 0x4ACAC0 DisplayClass::sub_4ACAC0()
void DisplayClass_sub_4ACAC0(DisplayClass * self)
{
	Pending::Call<void>(0x4ACAC0, self);
}

// pending 0x4F4480 GScreenClass::Render()
void GScreenClass_Render(MapClass * self)
{
	Pending::Call<void>(0x4F4480, self);
}

// pending 0x655990 RadarClass::sub_655990()
void RadarClass_sub_655990(RadarClass * self)
{
	Pending::Call<void>(0x655990, self);
}

// pending 0x653810 RadarClass::sub_653810(CellStruct *, HouseClass *)
bool RadarClass_sub_653810(RadarClass * self, CellStruct * cell, HouseClass * house)
{
	return Pending::Call<bool>(0x653810, self, cell, house);
}

// pending 0x6A7590 SidebarClass::SetTab(int)
void SidebarClass_SetTab(SidebarClass * self, int tab)
{
	Pending::Call<void>(0x6A7590, self, tab);
}

// pending 0x6AC5F0 SidebarClass::sub_6AC5F0(TechnoTypeClass *, int)
void SidebarClass_sub_6AC5F0(SidebarClass * self, TechnoTypeClass * type, int value)
{
	Pending::Call<void>(0x6AC5F0, self, type, value);
}

// pending 0x6D6070 TacticalClass::SetTacticalPosition(CoordStruct*)
void TacticalClass_SetTacticalPosition(TacticalClass * self, CoordStruct * coords)
{
	Pending::Call<void>(0x6D6070, self, coords);
}

// pending 0x7B9A60 WWMouseClass::CaptureMouse()
void WWMouseClass_CaptureMouse(WWMouseClass * self)
{
	Pending::Call<void>(0x7B9A60, self);
}

// pending 0x539EB0 LightningStorm::Start(int, int, CellStruct, HouseClass*)
void LightningStorm_Start(int duration, int deferment, CellStruct cell, HouseClass * owner)
{
	Pending::Call<void>(0x539EB0, duration, deferment, cell, owner);
}

// pending 0x53A140 LightningStorm::Strike(CellStruct)
void LightningStorm_Strike(CellStruct cell)
{
	Pending::Call<void>(0x53A140, cell);
}

// pending 0x53AD00 ScenarioClass::RecalcLighting(int, int, int, bool)
void ScenarioClass_RecalcLighting(int red, int green, int blue, bool tint)
{
	Pending::Call<void>(0x53AD00, red, green, blue, tint);
}

// pending 0x53B460 ChronoScreenEffect::Start(int)
void ChronoScreenEffect_Start(int duration)
{
	Pending::Call<void>(0x53B460, duration);
}

// pending 0x65D8E0 sub_65D8E0(TeamTypeClass *, int)
bool sub_65D8E0(TeamTypeClass * type, int waypoint)
{
	return Pending::Call<bool>(0x65D8E0, type, waypoint);
}

// pending 0x65EC30 sub_65EC30(TeamTypeClass *, int)
bool sub_65EC30(TeamTypeClass * type, int waypoint)
{
	return Pending::Call<bool>(0x65EC30, type, waypoint);
}

// pending 0x422B20 AnimTypeClass::sub_422B20(char const *)
int AnimTypeClass_sub_422B20(char const * name)
{
	return Pending::Call<int>(0x422B20, name);
}

// pending 0x773030 WeaponTypeClass::sub_773030(char const *)
int WeaponTypeClass_sub_773030(char const * name)
{
	return Pending::Call<int>(0x773030, name);
}

// pending 0x48ACE0 sub_48ACE0(CoordStruct)
int sub_48ACE0(CoordStruct coords)
{
	return Pending::Call<int>(0x48ACE0, coords);
}

// pending 0x46B050 BulletTypeClass::CreateBullet(AbstractClass*, TechnoClass*, int, WarheadTypeClass*, int, bool)
BulletClass * BulletTypeClass_CreateBullet(BulletTypeClass * self, AbstractClass * target, TechnoClass * owner, int damage, WarheadTypeClass * warhead, int speed, bool bright)
{
	return Pending::Call<BulletClass *>(0x46B050, self, target, owner, damage, warhead, speed, bright);
}

// pending 0x468670 BulletClass::MoveTo(CoordStruct const &, Vector3D<double> const &)
void BulletClass_MoveTo(BulletClass * self, CoordStruct * where, Vector3D<double> * velocity)
{
	Pending::Call<void>(0x468670, self, where, velocity);
}

// pending 0x72DDB0 sub_72DDB0()
void sub_72DDB0()
{
	Pending::Call<void>(0x72DDB0);
}

// pending 0x72DEF0 sub_72DEF0()
void sub_72DEF0()
{
	Pending::Call<void>(0x72DEF0);
}

// pending 0x6842F0 sub_6842F0(bool)
void sub_6842F0(bool flag)
{
	Pending::Call<void>(0x6842F0, flag);
}

// pending 0x5BF260 sub_5BF260(int, int, int, int, int)
void sub_5BF260(int movie, int theme, int first, int second, int third)
{
	Pending::Call<void>(0x5BF260, movie, theme, first, second, third);
}

// pending 0x5BF390 sub_5BF390(int, bool)
void sub_5BF390(int movie, bool pause)
{
	Pending::Call<void>(0x5BF390, movie, pause);
}

// pending 0x7315A0 sub_7315A0()
void sub_7315A0()
{
	Pending::Call<void>(0x7315A0);
}

} // namespace Seam
