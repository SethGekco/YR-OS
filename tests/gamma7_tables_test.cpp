// Library Gamma 7 (Ares 0.A): language-neutral string tables. An extra
// table loads when its header's language is ra2md.csf's or -1; before the
// series every extra table loads. The hook (Alpha 7's Merge, for
// stringtable00.csf to stringtable99.csf) is checked by the code review.

#include "w12n_common.h"

#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W12n;

int main()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: any language", Library::Gamma7::Table_Loads(4, 0));
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Check("gamma7: ra2md.csf's language", Library::Gamma7::Table_Loads(0, 0));
	Check("gamma7: language-neutral", Library::Gamma7::Table_Loads(-1, 4));
	Check("gamma7: not another language", !Library::Gamma7::Table_Loads(4, 0));
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
