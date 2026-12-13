// Library Beta 3 (NPatch AE): the new sides' own UI files by their
// one-based numbers, their load colours (S03Load to S05Load) and their
// voices (evamd.ini SideName=) (Adding_a_new_Side.htm).

#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/alpha7.h"
#include "library/alpha8.h"
#include "library/beta3.h"
#include "library/library.h"

#include <cstdio>
#include <cstdlib>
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

bool Same(char const * name, char const * expected)
{
	return name != nullptr && std::strcmp(name, expected) == 0;
}

void TestFiles()
{
	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Check("beta2: the fourth side only", Library::Alpha8::Fourth_Ui(3) && !Library::Alpha8::Fourth_Ui(4)
		&& Same(Library::Alpha8::Score_Shape_Name(3, 0), "S04SCRBK.SHP")
		&& Library::Alpha8::Score_Shape_Name(4, 0) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Check("beta3: sides 3 to 5 their own", Library::Alpha8::Fourth_Ui(3) && Library::Alpha8::Fourth_Ui(4)
		&& Library::Alpha8::Fourth_Ui(5) && !Library::Alpha8::Fourth_Ui(6) && !Library::Alpha8::Fourth_Ui(2));
	Check("the fourth side's names as before", Same(Library::Alpha8::Score_Shape_Name(3, 0), "S04SCRBK.SHP")
		&& Same(Library::Alpha8::End_Score_Shape_Name(3), "MP04SCRN.SHP"));
	Check("the fifth side's by its one-based number", Same(Library::Alpha8::Score_Shape_Name(4, 0), "S05SCRBK.SHP")
		&& Same(Library::Alpha8::Score_Shape_Name(4, 1), "S05SCRT.SHP")
		&& Same(Library::Alpha8::Score_Shape_Name(4, 2), "S05SCRA.SHP")
		&& Same(Library::Alpha8::Score_Palette_Name(4), "S05SCORE.PAL")
		&& Same(Library::Alpha8::End_Score_Palette_Name(4), "MP05SCRN.PAL"));
	Check("the sixth side's", Same(Library::Alpha8::End_Score_Shape_Name(5), "MP06SCRN.SHP")
		&& Same(Library::Alpha8::Score_Palette_Name(5), "S06SCORE.PAL"));
	Check("each side's name its own", Same(Library::Alpha8::Score_Palette_Name(3), "S04SCORE.PAL"));
	CCINIClass ini;
	ini.WriteString("Maximums", "_StillUseYuriUI", "true");
	Library::Alpha8::Read_Maximums(&ini);
	Check("_StillUseYuriUI: Yuri's for every new side", !Library::Alpha8::Fourth_Ui(3) && !Library::Alpha8::Fourth_Ui(5));
	Library::Clear();
}

void TestLoadColours()
{
	auto Make = [](char const * name) {
		ColorScheme * const scheme = new ColorScheme; // kept: the schemes are never destroyed
		scheme->ID = static_cast<char *>(std::malloc(std::strlen(name) + 1));
		std::strcpy(scheme->ID, name);
		scheme->ShadeCount = 1;
		return scheme;
	};
	ColorScheme * const fourth = Make("FourthLoad");
	ColorScheme * const s03 = Make("S03Load");
	ColorScheme * const s05 = Make("S05Load");

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	Check("beta2: FourthLoad", Library::Alpha2::Fourth_Load_Scheme(3) == fourth
		&& Library::Alpha2::Fourth_Load_Scheme(4) == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Check("beta3: S03Load for the fourth side, FourthLoad no longer", Library::Alpha2::Fourth_Load_Scheme(3) == s03);
	Check("beta3: none for the fifth (SovietLoad), S05Load for the sixth",
		Library::Alpha2::Fourth_Load_Scheme(4) == nullptr && Library::Alpha2::Fourth_Load_Scheme(5) == s05);
	Check("beta3: not for the old sides or a seventh", Library::Alpha2::Fourth_Load_Scheme(1) == nullptr
		&& Library::Alpha2::Fourth_Load_Scheme(6) == nullptr);
	Library::Clear();
}

void TestVoices()
{
	CCINIClass ini;
	ini.WriteString("EVA_NuclearSiloDetected", "SideName", "c001");
	ini.WriteString("EVA_NuclearSiloDetected", "Fourth", "cfth001");
	ini.WriteString("EVA_Other", "Fourth", "cfth002");
	auto const read = [&ini]() {
		Library::Alpha7::Read_Eva("EVA_NuclearSiloDetected", &ini);
		Library::Alpha7::Read_Eva("EVA_Other", &ini);
	};

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	read();
	Check("beta2: Fourth= for side 3", Same(Library::Alpha7::Fourth_Eva("EVA_NuclearSiloDetected", 3), "cfth001")
		&& Library::Alpha7::Fourth_Eva("EVA_NuclearSiloDetected", 4) == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	read();
	Check("beta3: s03c001 for the fourth side", Same(Library::Alpha7::Fourth_Eva("EVA_NuclearSiloDetected", 3), "s03c001"));
	Check("beta3: s04 and s05 for the fifth and sixth", Same(Library::Alpha7::Fourth_Eva("EVA_NuclearSiloDetected", 4), "s04c001")
		&& Same(Library::Alpha7::Fourth_Eva("EVA_NuclearSiloDetected", 5), "s05c001"));
	Check("beta3: a line without SideName= nothing, Fourth= no longer",
		Same(Library::Alpha7::Fourth_Eva("EVA_Other", 3), ""));
	Check("beta3: a seventh side gamemd's", Library::Alpha7::Fourth_Eva("EVA_NuclearSiloDetected", 6) == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Beta3);
	Check("cleared: forgotten, nothing heard", Same(Library::Alpha7::Fourth_Eva("EVA_NuclearSiloDetected", 3), ""));
	Library::Clear();
}

} // namespace

int main()
{
	TestFiles();
	TestLoadColours();
	TestVoices();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
