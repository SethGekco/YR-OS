// Library Delta 3 (Phobos 0.3), batch d-7b: a simple deployer's
// DeployingAnim.AllowAnyDirection=, .KeepUnitVisible=,
// .ReverseForUndeploy= and .UseUnitDrawer= (delta3deploy.cpp) through
// UnitClass::Deploy and Undeploy on the wave 12n world (the set-up of
// w12n_deploy_test). UnitClass::DrawIt's early return is checked by the
// code review; Deploy_Visible here.

#include "w12n_common.h"
#include "w12a_typerules.h"

#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W12n;

namespace {

World * world = nullptr;

struct Things
{
	HouseClass House;
	UnitTypeClass Type;
	AnimTypeClass Deploying;
	Vehicle Unit;
	Motor Loco;
};

int paletteStandIn = 0;
LightConvertClass * const Palette = reinterpret_cast<LightConvertClass *>(&paletteStandIn);
ColorScheme * scheme = nullptr;

void Ready(Things & t)
{
	world->Reset();
	t.Type.IsSimpleDeployer = true;
	t.Type.DeployingAnim = &t.Deploying;
	t.Type.DeployToLand = false;
	t.Type.DeploySound = -1;
	t.Type.UndeploySound = -1;
	t.Type.DeploysInto = nullptr;
	t.Type.SpeedType = 2;
	t.Type.Strength = 100;
	t.Deploying.Start = 2;
	t.Deploying.End = 6;
	t.Deploying.Rate = 3;
	t.House.IsHumanPlayer = false;
	t.House.IsInPlayerControl = false;
	t.Unit.Type = &t.Type;
	t.Unit.Owner = &t.House;
	t.Unit.Locomotor = &t.Loco;
	t.Loco.RefCount = 1;
	t.Unit.Height = 0;
	t.Unit.InAir = false;
	t.Unit.Deployed = false;
	t.Unit.Deploying = false;
	t.Unit.Undeploying = false;
	t.Unit.DeployAnim = nullptr;
	t.Unit.Destination = nullptr;
	t.Unit.Target = nullptr;
	t.Unit.Disguised = false;
	t.Unit.CurrentMission = Mission::Guard;
	t.Unit.QueuedMission = Mission::None;
	t.Unit.PrimaryFacing = FacingClass(4);
	t.Unit.Animation.Value = 0;
	t.House.ColorSchemeIndex = scheme->ArrayIndex - 1;
	t.Loco.Link_To_Object(&t.Unit);
	Place(t.Unit, Centre(5, 5));
}

void Forget(Things & t, int anims, int destroyed)
{
	t.Unit.DeployAnim = nullptr;
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		DisplayClass::Instance.Remove(AnimClass::Array.Items[i]);
	}
	DropAnims(anims, destroyed);
}

void Read(Things & t, CCINIClass & rules, std::initializer_list<Library::Id> ids)
{
	Library::Clear();
	for (Library::Id id : ids) {
		Library::Select(id);
	}
	Library::Read_Techno_Type(&t.Type, &rules);
}

void TestKeys(Things & t)
{
	std::strcpy(t.Type.ID, "D3DAVEH");
	CCINIClass rules;
	rules.WriteString("D3DAVEH", "DeployingAnim.KeepUnitVisible", "yes");
	rules.WriteString("D3DAVEH", "DeployingAnim.ReverseForUndeploy", "no");
	rules.WriteString("D3DAVEH", "DeployingAnim.UseUnitDrawer", "no");
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;

	Read(t, rules, {Library::Id::Delta2});
	Ready(t);
	Check("Delta2: hidden while deploying", !Library::Delta3::Deploy_Visible(&t.Unit));
	t.Unit.Deploy();
	Check("Delta2: the house's palette", t.Unit.DeployAnim != nullptr && t.Unit.DeployAnim->LightConvert == Palette);
	Forget(t, anims, destroyed);

	Read(t, rules, {Library::Id::Delta3});
	Ready(t);
	Check("KeepUnitVisible=yes", Library::Delta3::Deploy_Visible(&t.Unit));
	t.Unit.Deploy();
	Check("UseUnitDrawer=no: deploying with the animation's own palette", t.Unit.Deploying
		&& t.Unit.DeployAnim != nullptr && t.Unit.DeployAnim->LightConvert == nullptr && !t.Unit.DeployAnim->Reverse);
	Forget(t, anims, destroyed);
	Ready(t);
	t.Unit.Deployed = true;
	t.Unit.Undeploy();
	Check("ReverseForUndeploy=no: undeploying forwards", t.Unit.Undeploying && t.Unit.DeployAnim != nullptr
		&& !t.Unit.DeployAnim->Reverse);
	Forget(t, anims, destroyed);

	// Unset: gamemd's way.
	CCINIClass plain;
	std::strcpy(t.Type.ID, "D3DAPLAIN");
	Read(t, plain, {Library::Id::Delta3});
	Ready(t);
	t.Unit.Deployed = true;
	t.Unit.Undeploy();
	Check("unset: backwards, in the house's palette", t.Unit.DeployAnim != nullptr && t.Unit.DeployAnim->Reverse
		&& t.Unit.DeployAnim->LightConvert == Palette);
	Check("unset: hidden", !Library::Delta3::Deploy_Visible(&t.Unit));
	Forget(t, anims, destroyed);
	Library::Clear();
}

void TestDirection(Things & t)
{
	int const saved = RulesClass::Instance->DeployDir;
	RulesClass::Instance->DeployDir = 2 * 32; // east of the unit's north
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	CCINIClass rules;
	std::strcpy(t.Type.ID, "D3DATURN");
	Read(t, rules, {Library::Id::Gamma11, Library::Id::Delta3});
	Ready(t);
	t.Unit.Deploy();
	Check("Ares's DeployDir: turning first, no animation yet", t.Unit.Deploying && t.Unit.DeployAnim == nullptr);
	Forget(t, anims, destroyed);

	rules.WriteString("D3DATURN", "DeployingAnim.AllowAnyDirection", "yes");
	Read(t, rules, {Library::Id::Gamma11, Library::Id::Delta3});
	Ready(t);
	Check("AllowAnyDirection=yes", Library::Delta3::Deploys_Any_Way(&t.Unit));
	t.Unit.Deploy();
	Check("AllowAnyDirection=yes: the animation at once", t.Unit.Deploying && t.Unit.DeployAnim != nullptr);
	Forget(t, anims, destroyed);

	RulesClass::Instance->DeployDir = saved;
	Library::Clear();
}

// LIBRARY Delta6 DeployDir= (Phobos 0.5): a simple deployer turns to it
// on the ground first ([AudioVisual] DeployDir with a DeployingAnim=, none
// without), -1 any way; DeployingAnim.AllowAnyDirection= no longer asked.
void TestDeployDir(Things & t)
{
	int const saved = RulesClass::Instance->DeployDir;
	RulesClass::Instance->DeployDir = 2 * 32;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	CCINIClass rules;
	std::strcpy(t.Type.ID, "D6DDIR");
	auto east = [&]() {
		DirStruct facing{};
		facing.Raw = 0x4000;
		return facing;
	};

	Read(t, rules, {Library::Id::Delta5});
	Ready(t);
	t.Unit.Deploy();
	Check("delta5 alone: the animation at once", t.Unit.Deploying && t.Unit.DeployAnim != nullptr);
	Forget(t, anims, destroyed);

	Read(t, rules, {Library::Id::Delta6});
	Ready(t);
	t.Unit.Deploy();
	Check("delta6, a DeployingAnim: turning to [AudioVisual] DeployDir first", t.Unit.Deploying
		&& t.Unit.DeployAnim == nullptr && t.Unit.PrimaryFacing.DesiredFacing.Raw == 0x4000);
	t.Unit.PrimaryFacing.SetCurrent(east());
	t.Unit.PrimaryFacing.SetDesired(east());
	t.Unit.Deploy();
	Check("delta6: turned, the animation", t.Unit.Deploying && t.Unit.DeployAnim != nullptr);
	Forget(t, anims, destroyed);

	rules.WriteString("D6DDIR", "DeployingAnim.AllowAnyDirection", "yes");
	Read(t, rules, {Library::Id::Gamma11, Library::Id::Delta6});
	Ready(t);
	t.Unit.Deploy();
	Check("delta6: AllowAnyDirection= no longer asked", t.Unit.Deploying && t.Unit.DeployAnim == nullptr);
	Forget(t, anims, destroyed);

	rules.WriteString("D6DDIR", "DeployDir", "-1");
	Read(t, rules, {Library::Id::Gamma11, Library::Id::Delta6});
	Ready(t);
	t.Unit.Deploy();
	Check("delta6, DeployDir=-1: the animation at once (Ares's turn not asked)", t.Unit.Deploying
		&& t.Unit.DeployAnim != nullptr);
	Forget(t, anims, destroyed);

	CCINIClass plain;
	Read(t, plain, {Library::Id::Delta6});
	Ready(t);
	t.Type.DeployingAnim = nullptr;
	t.Unit.Deploy();
	Check("delta6, no DeployingAnim, no DeployDir: deployed at once", t.Unit.Deployed && !t.Unit.Deploying);

	rules.WriteString("D6DDIR", "DeployDir", "6");
	Read(t, rules, {Library::Id::Delta6});
	Ready(t);
	t.Type.DeployingAnim = nullptr;
	t.Unit.Deploy();
	Check("delta6, no DeployingAnim, DeployDir=6: turning, not deployed", !t.Unit.Deployed && t.Unit.Deploying
		&& t.Unit.PrimaryFacing.DesiredFacing.Raw == 0xC000);
	DirStruct west{};
	west.Raw = 0xC000;
	t.Unit.PrimaryFacing.SetCurrent(west);
	t.Unit.PrimaryFacing.SetDesired(west);
	t.Unit.Deploy();
	Check("delta6, DeployDir=6: turned, deployed", t.Unit.Deployed && !t.Unit.Deploying);
	Read(t, rules, {Library::Id::Delta5});
	Ready(t);
	t.Type.DeployingAnim = nullptr;
	t.Unit.Deploy();
	Check("delta5, no DeployingAnim: deployed at once (the key not read)", t.Unit.Deployed);
	t.Type.DeployingAnim = &t.Deploying;

	RulesClass::Instance->DeployDir = saved;
	Library::Clear();
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	scheme = new ColorScheme();
	scheme->LightConvert = Palette;
	Things * const things = new Things;
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = true;
	TestKeys(*things);
	TestDirection(*things);
	TestDeployDir(*things);
	MissionControlClass::Array[static_cast<int>(Mission::Guard)].Scatter = false;
	scheme->LightConvert = nullptr;
	delete scheme;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
