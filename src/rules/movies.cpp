#include "rules/movies.h"

#include "movie/movie.h"
#include "platform/stricmp.h"

// gamemd 0x48DF30 Movies::FindIndex(char const *) (?)
int Movies::FindIndex(char const * name)
{
	if (name != nullptr && Platform_Stricmp("<none>", name) != 0) { // 0x7C8D20; 0x817474
		for (int i = 0; i < MovieInfo::Array.Count; ++i) { // 0xABF3A0
			if (Platform_Stricmp(name, MovieInfo::Array.Items[i]) == 0) { // 0xABF394
				return i;
			}
		}
	}
	return -1;
}
