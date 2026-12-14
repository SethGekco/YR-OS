// Library Gamma 2 (Ares 0.2): load screen text colours. The Load Screen
// Colors fix, [Country] LoadScreenText.Color= and missionmd.ini's
// [Mission] LoadScreenText.Color=.

#include "w10a_world.h"

#include "convert/colorscheme.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "ui/progressscreenclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace W10a;

namespace {

ColorScheme * Scheme(char const * id)
{
	ColorScheme * const made = new ColorScheme; // kept: the schemes are never destroyed
	made->ID = static_cast<char *>(std::malloc(std::strlen(id) + 1));
	std::strcpy(made->ID, id);
	made->ShadeCount = 1;
	return made;
}

void TestColours()
{
	ColorScheme * const allied = Scheme("AlliedLoad");
	ColorScheme * const soviet = Scheme("SovietLoad");
	ColorScheme * const purple = Scheme("Purple");
	ColorScheme * const mission = Scheme("G2MissionLoad");
	ColorScheme * const country = Scheme("G2CountryLoad");

	HouseTypeClass * houses[2] = {new HouseTypeClass("G2Land"), new HouseTypeClass("G2Other")}; // kept
	LentArray<HouseTypeClass *> lentHouses(HouseTypeClass::Array, houses, 2);
	SideClass sides[3];
	char const * const names[3] = {"GDI", "Nod", "ThirdSide"};
	SideClass * sideItems[3];
	for (int index = 0; index < 3; ++index) {
		std::strcpy(sides[index].ID, names[index]);
		sideItems[index] = &sides[index];
	}
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 3);
	NodeNameType node{};
	node.SetCountry(0);
	NodeNameType * nodes[1] = {&node};
	LentArray<NodeNameType *> lentNodes(NodeNameType::Array, nodes, 1);

	CCINIClass ini;
	ini.WriteString("G2Land", "LoadScreenText.Color", "G2CountryLoad");
	ini.WriteString("ThirdSide", "LoadScreenText.Color", "200,40,10");
	std::FILE * const out = std::fopen("MISSIONMD.INI", "wb");
	std::fputs("[G2OWN.MAP]\nLoadScreenText.Color=G2MissionLoad\n[ALL02.MAP]\nLoadScreenText.Color=NoSuchScheme\n", out);
	std::fclose(out);

	int const mode = SessionClass::Instance.GameMode;
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_General(&ini);

	// Campaigns.
	SessionClass::Instance.GameMode = 0;
	std::strcpy(SessionClass::Instance.ScenarioFilename, "all01umd.map");
	Check("an Allied campaign: blue", Library::Gamma1::Load_Scheme(1) == allied
		&& Library::Gamma1::Campaign_Load_Scheme() == allied);
	ProgressScreenClass::Instance.SetSide(1);
	Check("the loading screen's text", ProgressScreenClass::Instance.GetSideScheme() == allied);
	std::strcpy(SessionClass::Instance.ScenarioFilename, "SOV03UMD.MAP");
	Check("a Soviet campaign: red", Library::Gamma1::Campaign_Load_Scheme() == soviet);
	std::strcpy(SessionClass::Instance.ScenarioFilename, "G2OWN.MAP");
	Check("the mission's own scheme", Library::Gamma1::Campaign_Load_Scheme() == mission);
	std::strcpy(SessionClass::Instance.ScenarioFilename, "ALL02.MAP");
	Check("a scheme that is not there: the prefix's", Library::Gamma1::Campaign_Load_Scheme() == allied);
	std::strcpy(SessionClass::Instance.ScenarioFilename, "XYZ.MAP");
	Check("another mission: gamemd's", Library::Gamma1::Campaign_Load_Scheme() == nullptr);

	// Multiplayer.
	SessionClass::Instance.GameMode = 5;
	Check("not a campaign: no campaign colour", Library::Gamma1::Campaign_Load_Scheme() == nullptr);
	Check("the local country's scheme", Library::Gamma1::Load_Scheme(1) == country);
	node.SetCountry(1);
	Check("Yuri's side: purple", Library::Gamma1::Load_Scheme(2) == purple);
	Check("the side's R,G,B is no more; others gamemd's", Library::Gamma1::Load_Scheme(0) == nullptr
		&& Library::Gamma1::Load_Scheme(1) == nullptr);
	ProgressScreenClass::Instance.SetSide(2);
	Check("the local text", ProgressScreenClass::Instance.GetLocalScheme() == purple);

	Library::Select(Library::Id::Gamma1);
	SessionClass::Instance.GameMode = 0;
	std::strcpy(SessionClass::Instance.ScenarioFilename, "all01umd.map");
	Check("gamma1: no campaign colour", Library::Gamma1::Campaign_Load_Scheme() == nullptr);

	ProgressScreenClass::Instance.SetSide(0);
	SessionClass::Instance.GameMode = mode;
	SessionClass::Instance.ScenarioFilename[0] = '\0';
	Library::Clear();
	std::remove("MISSIONMD.INI");
	(void)soviet;
}

} // namespace

int main()
{
	static World world;
	TestColours();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
