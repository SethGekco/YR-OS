// CampaignClass::LoadFromINI (slot 25, wave 18, lower range): a campaign
// reads its section of battle.ini.
//
// Expected values by hand from the disassembly. The INI is a CCINIClass
// filled with WriteString; the movie list (MovieInfo::Array) is lent two
// names; no string table is loaded, so a label's description is the
// table's fatal text (StringTable::FatalText).
// VERIFIES 0x46CCD0
#include "campaign/campaignclass.h"

#include "ini/cciniclass.h"
#include "movie/movie.h"
#include "runtime/fixes.h"
#include "text/stringtable.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool SameWide(WideChar const * a, char16_t const * b)
{
	int i = 0;
	for (; b[i] != 0; ++i) {
		if (a[i] != static_cast<WideChar>(b[i])) {
			return false;
		}
	}
	return a[i] == 0;
}

} // namespace

int main()
{
	char const * movies[2] = {"ALLEND1", "SOVEND1"};
	DynamicVectorClass<char const *> & list = MovieInfo::Array;
	char const ** const oldItems = list.Items;
	int const oldCount = list.Count;
	list.Items = movies;
	list.Count = 2;

	{
		// Never deleted: a type's destructor announces it to the rules.
		CampaignClass & campaign = *new CampaignClass("ALLIES");
		CCINIClass ini;
		ini.WriteString("ALLIES", "Name", "Allied campaign");
		ini.WriteString("ALLIES", "CD", "2");
		ini.WriteString("ALLIES", "FinalMovie", "sovend1");
		ini.WriteString("ALLIES", "Scenario", "all01smd.map");
		ini.WriteString("ALLIES", "Description", "Name:Allies");
		Check("loaded", campaign.LoadFromINI(&ini));
		Check("the name (AbstractTypeClass's part)", std::strcmp(campaign.Name, "Allied campaign") == 0);
		Check("CD and the movie's index", campaign.idxCD == 2 && campaign.FinalMovie == 1);
		Check("scenario upper-cased", std::strcmp(campaign.Scenario, "ALL01SMD.MAP") == 0);
		Check("description through the string table", SameWide(campaign.Description, StringTable::FatalText));

		// A second read with the keys gone keeps what is there (the
		// scenario's own text is its default); an unknown movie keeps the
		// movie too.
		CCINIClass sparse;
		sparse.WriteString("ALLIES", "FinalMovie", "nomovie");
		sparse.WriteString("ALLIES", "DebugOnly", "yes");
		sparse.WriteString("ALLIES", "Description", "Test run");
		Check("sparse: loaded", campaign.LoadFromINI(&sparse));
		Check("sparse: CD, movie and scenario kept", campaign.idxCD == 2 && campaign.FinalMovie == 1
			&& std::strcmp(campaign.Scenario, "ALL01SMD.MAP") == 0);
		Check("debug: the text itself, marked", SameWide(campaign.Description, u"Test run - for debug/testing"));

		// No description in a debug campaign: only the mark.
		CCINIClass bare;
		bare.WriteString("ALLIES", "DebugOnly", "true");
		campaign.LoadFromINI(&bare);
		Check("debug, no text: the mark", SameWide(campaign.Description, u" - for debug/testing"));

		// A long debug text: under FIX CampaignDebugDescriptionBound the
		// description stops at 127 units (the executable widens past the
		// object's end).
		if constexpr (Fixes::Enabled) {
			char longText[400];
			std::memset(longText, 'x', 300);
			longText[300] = '\0';
			CCINIClass verbose;
			verbose.WriteString("ALLIES", "DebugOnly", "yes");
			verbose.WriteString("ALLIES", "Description", longText);
			campaign.LoadFromINI(&verbose);
			bool allX = true;
			for (int i = 0; i < 127; ++i) {
				allX = allX && campaign.Description[i] == 'x';
			}
			Check("long debug text: 127 units", allX && campaign.Description[127] == 0);
		}

		// No section: AbstractTypeClass's part fails, nothing read.
		CampaignClass & other = *new CampaignClass("OTHER");
		CCINIClass empty;
		empty.WriteString("ALLIES", "CD", "5");
		Check("no section: not loaded", !other.LoadFromINI(&empty));
		Check("no section: untouched", other.idxCD == -1 && other.FinalMovie == -1 && other.Scenario[0] == '\0');
	}

	list.Items = oldItems;
	list.Count = oldCount;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_campaign: all passed\n");
	return 0;
}
