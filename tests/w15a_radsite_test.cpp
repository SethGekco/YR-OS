// RadSiteClass's destructor (wave 15a), on the wave 10a world.
// VERIFIES 0x65B2F0
//
// Expected values by hand from the disassembly: the base cell's site is
// cleared (whatever site the cell holds; a cell off the map is the map's
// InvalidCell), the pointer is announced as gone (a site is neither an
// object nor a type: nothing hears of it beyond the display's checks), the
// light source is deleted and the site leaves Array, the items after it
// moving down. Lighting is switched off (LightSourceClass::LightingEnabled)
// so the light source only records its levels.
#include "w10a_world.h"

#include "lighting/lightsourceclass.h"
#include "radsite/radsiteclass.h"

using namespace W10a;

namespace {

bool InSites(RadSiteClass const * site)
{
	for (int i = 0; i < RadSiteClass::Array.Count; ++i) {
		if (RadSiteClass::Array.Items[i] == site) {
			return true;
		}
	}
	return false;
}

bool InLights(LightSourceClass const * light)
{
	for (int i = 0; i < LightSourceClass::Array.Count; ++i) {
		if (LightSourceClass::Array.Items[i] == light) {
			return true;
		}
	}
	return false;
}

void TestBaseCell(World & world)
{
	world.Reset();
	int const sites = RadSiteClass::Array.Count;
	int const lights = LightSourceClass::Array.Count;
	RadSiteClass * const site = new RadSiteClass();
	CellStruct const base{5, 5};
	site->SetBaseCell(&base);
	world.At(5, 5).SetRadSite(site);
	world.At(6, 5).SetRadSite(site); // another cell of its square
	LightSourceClass * const light = new LightSourceClass(1408, 1408, 0, 384, 1000, 0, 1000, 0);
	site->LightSource = light;
	Check("made: one more site, one more light", RadSiteClass::Array.Count == sites + 1
		&& LightSourceClass::Array.Count == lights + 1);

	delete site;
	Check("the base cell forgets the site", world.At(5, 5).GetRadSite() == nullptr);
	Check("the other cells keep what they hold", world.At(6, 5).GetRadSite() == site);
	world.At(6, 5).SetRadSite(nullptr);
	Check("the light is deleted (it left its list)", LightSourceClass::Array.Count == lights && !InLights(light));
	Check("the site left Array", RadSiteClass::Array.Count == sites && !InSites(site));
}

void TestOtherSite(World & world)
{
	// The cell's site is not compared: another site there is cleared too.
	world.Reset();
	RadSiteClass other;
	{
		RadSiteClass site;
		CellStruct const base{7, 7};
		site.SetBaseCell(&base);
		world.At(7, 7).SetRadSite(&other);
	}
	Check("another site on the base cell is cleared", world.At(7, 7).GetRadSite() == nullptr);
	Check("the other site stays in Array", InSites(&other));
}

void TestOffTheMap()
{
	// Off the map: the map's InvalidCell, given the coordinates.
	RadSiteClass other;
	MapClass::InvalidCell.SetRadSite(&other);
	{
		RadSiteClass site;
		CellStruct const base{-1, 3};
		site.SetBaseCell(&base);
	}
	Check("off the map: the InvalidCell's site cleared", MapClass::InvalidCell.GetRadSite() == nullptr
		&& MapClass::InvalidCell.MapCoords.X == -1 && MapClass::InvalidCell.MapCoords.Y == 3);
}

void TestArray(World & world)
{
	world.Reset();
	RadSiteClass::Array.Clear();
	RadSiteClass * const a = new RadSiteClass();
	RadSiteClass * const b = new RadSiteClass();
	RadSiteClass * const c = new RadSiteClass();
	delete b;
	Check("from the middle: the rest move down", RadSiteClass::Array.Count == 2 && RadSiteClass::Array.Items[0] == a
		&& RadSiteClass::Array.Items[1] == c);

	// A site no longer in Array takes nothing else with it.
	RadSiteClass::Array.RemoveItem(1); // c
	delete c;
	Check("not in Array: the others stay", RadSiteClass::Array.Count == 1 && RadSiteClass::Array.Items[0] == a);
	delete a;
	Check("the last one: Array empty", RadSiteClass::Array.Count == 0);
}

} // namespace

int main()
{
	static World world;
	LightSourceClass::LightingEnabled = false;
	TestBaseCell(world);
	TestOtherSite(world);
	TestOffTheMap();
	TestArray(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
