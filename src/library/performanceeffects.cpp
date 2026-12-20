// Library Performance: the renderer's picture effects (performanceeffects.h).
// Plugin code, not a conversion: the shaders' text and Effects=.

#include "library/performanceeffects.h"

#include "platform/stricmp.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace Library {
namespace Performance {

namespace {

// GLSL 1.10 (OpenGL 2.0). Pixel() holds the place to the picture's own
// texels: the texture is a power of two, larger than the picture, and the
// rest of it is not the picture.
char const Prelude[] = R"(#version 110
uniform sampler2D Picture;
uniform vec2 PictureSize;
uniform vec2 TextureSize;
uniform vec2 OutputSize;
uniform float Strength;
uniform float Time;
varying vec2 Coord;

vec3 Pixel(vec2 offset)
{
	vec2 first = vec2(0.5) / TextureSize;
	vec2 last = (PictureSize - vec2(0.5)) / TextureSize;
	return texture2D(Picture, clamp(Coord + offset / TextureSize, first, last)).rgb;
}
)";

char const Vertex[] = R"(#version 110
varying vec2 Coord;

void main()
{
	Coord = gl_MultiTexCoord0.xy;
	gl_Position = gl_Vertex;
}
)";

struct Built_In
{
	char const * Name;
	char const * Body;
};

// Each effect at Strength 0 leaves the picture as it is.
Built_In const BuiltIns[] = {
	// Edges made crisper: the pixel pushed away from its four neighbours'
	// average.
	{"Sharpen", R"(
void main()
{
	vec3 here = Pixel(vec2(0.0));
	vec3 around = Pixel(vec2(0.0, -1.0)) + Pixel(vec2(0.0, 1.0)) + Pixel(vec2(-1.0, 0.0)) + Pixel(vec2(1.0, 0.0));
	vec3 sharpened = here + (here * 4.0 - around) * (Strength * 0.35);
	gl_FragColor = vec4(clamp(sharpened, 0.0, 1.0), 1.0);
}
)"},
	// Dull colours made stronger, strong ones (and greys) left nearly as
	// they are.
	{"Vibrance", R"(
void main()
{
	vec3 here = Pixel(vec2(0.0));
	float luma = dot(here, vec3(0.299, 0.587, 0.114));
	float saturation = max(here.r, max(here.g, here.b)) - min(here.r, min(here.g, here.b));
	vec3 vivid = mix(vec3(luma), here, 1.0 + Strength * 1.5 * (1.0 - saturation));
	gl_FragColor = vec4(clamp(vivid, 0.0, 1.0), 1.0);
}
)"},
	// Darks darker and lights lighter along a smooth curve (black and white
	// stay).
	{"Contrast", R"(
void main()
{
	vec3 here = Pixel(vec2(0.0));
	vec3 curved = here * here * (3.0 - 2.0 * here);
	gl_FragColor = vec4(mix(here, curved, Strength), 1.0);
}
)"},
	// Light around bright things: the bright parts of a wide neighbourhood,
	// blurred, added.
	{"Bloom", R"(
void main()
{
	vec3 here = Pixel(vec2(0.0));
	vec3 light = vec3(0.0);
	float total = 0.0;
	for (int y = -3; y <= 3; ++y) {
		for (int x = -3; x <= 3; ++x) {
			vec2 offset = vec2(float(x), float(y));
			float weight = exp(-dot(offset, offset) / 5.0);
			vec3 there = Pixel(offset * 2.0);
			float bright = max(there.r, max(there.g, there.b));
			light += there * (weight * smoothstep(0.6, 1.0, bright));
			total += weight;
		}
	}
	gl_FragColor = vec4(clamp(here + light / total * (Strength * 1.5), 0.0, 1.0), 1.0);
}
)"},
	// Fast approximate anti-aliasing: jagged edges blended along their
	// direction (found from the neighbours' brightness).
	{"FXAA", R"(
void main()
{
	vec3 toLuma = vec3(0.299, 0.587, 0.114);
	vec3 middle = Pixel(vec2(0.0));
	float lumaNW = dot(Pixel(vec2(-1.0, -1.0)), toLuma);
	float lumaNE = dot(Pixel(vec2(1.0, -1.0)), toLuma);
	float lumaSW = dot(Pixel(vec2(-1.0, 1.0)), toLuma);
	float lumaSE = dot(Pixel(vec2(1.0, 1.0)), toLuma);
	float lumaM = dot(middle, toLuma);
	float lowest = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
	float highest = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
	vec2 along = vec2((lumaSW + lumaSE) - (lumaNW + lumaNE), (lumaNW + lumaSW) - (lumaNE + lumaSE));
	float reduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25 / 8.0), 1.0 / 128.0);
	float shortest = 1.0 / (min(abs(along.x), abs(along.y)) + reduce);
	along = clamp(along * shortest, vec2(-8.0), vec2(8.0));
	vec3 blendNear = 0.5 * (Pixel(along * (1.0 / 3.0 - 0.5)) + Pixel(along * (2.0 / 3.0 - 0.5)));
	vec3 blendFar = blendNear * 0.5 + 0.25 * (Pixel(along * -0.5) + Pixel(along * 0.5));
	float lumaFar = dot(blendFar, toLuma);
	vec3 blended = (lumaFar < lowest || lumaFar > highest) ? blendNear : blendFar;
	gl_FragColor = vec4(mix(middle, blended, Strength), 1.0);
}
)"},
	// Every other row of the game's pixels darker, as on an old screen.
	{"Scanlines", R"(
void main()
{
	vec3 here = Pixel(vec2(0.0));
	float row = floor(Coord.y * TextureSize.y);
	float odd = row - 2.0 * floor(row / 2.0);
	gl_FragColor = vec4(here * (1.0 - odd * Strength * 0.6), 1.0);
}
)"},
	// The corners darker than the middle.
	{"Vignette", R"(
void main()
{
	vec3 here = Pixel(vec2(0.0));
	vec2 place = Coord * TextureSize / PictureSize - vec2(0.5);
	float spread = dot(place, place) * 2.0;
	gl_FragColor = vec4(here * (1.0 - Strength * 0.7 * spread * spread), 1.0);
}
)"},
};

bool Name_Character(char c)
{
	return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '-';
}

std::string Trimmed(std::string const & text)
{
	std::size_t first = 0;
	std::size_t last = text.size();
	while (first < last && std::isspace(static_cast<unsigned char>(text[first])) != 0) {
		++first;
	}
	while (last > first && std::isspace(static_cast<unsigned char>(text[last - 1])) != 0) {
		--last;
	}
	return text.substr(first, last - first);
}

} // namespace

std::vector<Effect_Request> Parse_Effects(char const * text, std::vector<std::string> * problems)
{
	std::vector<Effect_Request> effects;
	if (text == nullptr) {
		return effects;
	}
	std::string const all(text);
	std::size_t start = 0;
	while (start <= all.size()) {
		std::size_t comma = all.find(',', start);
		if (comma == std::string::npos) {
			comma = all.size();
		}
		std::string item = Trimmed(all.substr(start, comma - start));
		start = comma + 1;
		if (item.empty()) {
			continue;
		}
		Effect_Request effect;
		std::size_t const colon = item.find(':');
		if (colon != std::string::npos) {
			std::string const amount = Trimmed(item.substr(colon + 1));
			item = Trimmed(item.substr(0, colon));
			char * end = nullptr;
			long const value = std::strtol(amount.c_str(), &end, 10);
			if (amount.empty() || end == nullptr || *end != '\0') {
				if (problems != nullptr) {
					problems->push_back(item + ": the strength \"" + amount + "\" is not a number; 50 is used");
				}
			} else {
				effect.Strength = static_cast<int>(std::clamp<long>(value, 0, 100));
			}
		}
		bool valid = !item.empty();
		for (char const c : item) {
			valid = valid && Name_Character(c);
		}
		if (!valid) {
			if (problems != nullptr) {
				problems->push_back("\"" + item + "\": a name holds only letters, digits, _ and -; left out");
			}
			continue;
		}
		if (static_cast<int>(effects.size()) == MaxEffects) {
			if (problems != nullptr) {
				problems->push_back(item + ": more than " + std::to_string(MaxEffects) + " effects; left out");
			}
			continue;
		}
		char const * const body = Built_In_Effect(item.c_str());
		effect.BuiltIn = body != nullptr;
		if (body != nullptr) {
			effect.Body = body;
			// The built-in's own spelling.
			for (Built_In const & known : BuiltIns) {
				if (Platform_Stricmp(known.Name, item.c_str()) == 0) {
					item = known.Name;
				}
			}
		}
		effect.Name = item;
		effects.push_back(effect);
	}
	return effects;
}

std::vector<char const *> Built_In_Effects()
{
	std::vector<char const *> names;
	for (Built_In const & known : BuiltIns) {
		names.push_back(known.Name);
	}
	return names;
}

char const * Built_In_Effect(char const * name)
{
	if (name == nullptr) {
		return nullptr;
	}
	for (Built_In const & known : BuiltIns) {
		if (Platform_Stricmp(known.Name, name) == 0) {
			return known.Body;
		}
	}
	return nullptr;
}

char const * Effect_Prelude()
{
	return Prelude;
}

std::string Fragment_Source(std::string const & body)
{
	return std::string(Prelude) + body;
}

char const * Vertex_Source()
{
	return Vertex;
}

std::string Body_Line_Numbers(std::string const & message)
{
	int preludeLines = 0;
	for (char const * at = Prelude; *at != '\0'; ++at) {
		preludeLines += *at == '\n' ? 1 : 0;
	}
	std::string out;
	std::size_t start = 0;
	while (start < message.size()) {
		std::size_t end = message.find('\n', start);
		end = end == std::string::npos ? message.size() : end + 1;
		std::string line = message.substr(start, end - start);
		start = end;
		// Past an "ERROR: " or "WARNING: ", the place: "0:19", "0(19)".
		std::size_t at = 0;
		for (char const * prefix : {"ERROR: ", "WARNING: "}) {
			std::size_t const length = std::strlen(prefix);
			if (line.compare(0, length, prefix) == 0) {
				at = length;
			}
		}
		if (line.size() > at + 2 && line[at] == '0' && (line[at + 1] == ':' || line[at + 1] == '(')
			&& std::isdigit(static_cast<unsigned char>(line[at + 2])) != 0) {
			std::size_t digits = at + 2;
			while (digits < line.size() && std::isdigit(static_cast<unsigned char>(line[digits])) != 0) {
				++digits;
			}
			int const number = std::atoi(line.substr(at + 2, digits - at - 2).c_str());
			if (number > preludeLines) {
				line = line.substr(0, at) + "1" + line[at + 1] + std::to_string(number - preludeLines) + line.substr(digits);
			}
		}
		out += line;
	}
	return out;
}

std::string Effect_File(std::string const & name)
{
#ifdef _WIN32
	return "Shaders\\" + name + ".glsl";
#else
	return "Shaders/" + name + ".glsl";
#endif
}

} // namespace Performance
} // namespace Library
