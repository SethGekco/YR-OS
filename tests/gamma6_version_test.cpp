// Library Gamma 6 (Ares 0.8): uimd.ini's [VersionInfo] Name= (Yuri's
// Revenge) and Version= (1.001), at most 63 characters each, read with
// the UI settings and written to the debug log. The hook (Gamma 2's
// Read_Settings) is checked by the code review.

#include "w12n_common.h"

#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace W12n;

int main()
{
	CCINIClass ui;
	ui.WriteString("VersionInfo", "Name", "Test Mod");
	ui.WriteString("VersionInfo", "Version", "2.5b");
	CCINIClass empty;
	std::string const longName(80, 'N');
	CCINIClass wide;
	wide.WriteString("VersionInfo", "Name", longName.c_str());

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Library::Gamma6::Read_Version(&ui);
	Check("gamma5: not read", std::strcmp(Library::Gamma6::Mod_Name(), "Yuri's Revenge") == 0);
	Library::Select(Library::Id::Gamma6);
	Library::Gamma6::Read_Version(&empty);
	Check("gamma6: the defaults", std::strcmp(Library::Gamma6::Mod_Name(), "Yuri's Revenge") == 0
		&& std::strcmp(Library::Gamma6::Mod_Version(), "1.001") == 0);
	Library::Gamma6::Read_Version(&ui);
	Check("gamma6: Name= and Version=", std::strcmp(Library::Gamma6::Mod_Name(), "Test Mod") == 0
		&& std::strcmp(Library::Gamma6::Mod_Version(), "2.5b") == 0);
	Library::Gamma6::Read_Version(&wide);
	Check("gamma6: at most 63 characters", std::strlen(Library::Gamma6::Mod_Name()) == 63);
	Library::Clear();
	Check("cleared: the defaults", std::strcmp(Library::Gamma6::Mod_Name(), "Yuri's Revenge") == 0
		&& std::strcmp(Library::Gamma6::Mod_Version(), "1.001") == 0);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
