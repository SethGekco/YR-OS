#pragma once

// The rules' movie list helpers (wave 15a). The names are kept in
// MovieInfo::Array (movie/movie.h).
namespace Movies {

// (?) The index in MovieInfo::Array of the movie named `name` (compared
// without case); -1 for a null name, "<none>" (any case) or a name not in
// the list. A __fastcall (the name in ECX). Named by behavior.
int FindIndex(char const * name);

} // namespace Movies
