// Library Performance: the world effects (performanceworld.h). The model
// is plain arithmetic on its own particles; the game's side only reads the
// game (positions, health, what the player sees) and never draws a random
// number from the game's generators.

#include "library/performanceworld.h"

#include "abstract/abstractclass.h"
#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/performancegpu.h"
#include "map/mapclass.h"
#include "particle/particleclass.h"
#include "particle/particletypeclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace Library {
namespace Performance {

namespace {

constexpr float Pi = 3.14159265f;

float Lerp(float from, float to, float share)
{
	return from + (to - from) * share;
}

// The colour of dust on a theater: snow, sand, moon dust or earth.
void Dust_Colour(int theater, float & r, float & g, float & b)
{
	switch (theater) {
	case 1:
		r = 0.80f, g = 0.83f, b = 0.89f; // kicked-up snow, a little grey to read on snow
		break;
	case 3:
		r = 0.78f, g = 0.68f, b = 0.50f;
		break;
	case 5:
		r = 0.62f, g = 0.62f, b = 0.62f;
		break;
	default:
		r = 0.56f, g = 0.48f, b = 0.37f;
		break;
	}
}

Weather_Kind Weather_Named(char const * name, Weather_Kind fallback)
{
	static char const * const names[] = {"None", "Auto", "Rain", "Snow", "Hail", "Storm"};
	for (int index = 0; index < 6; ++index) {
		if (Platform_Stricmp(name, names[index]) == 0) {
			return static_cast<Weather_Kind>(index);
		}
	}
	return fallback;
}

} // namespace

bool World_Settings::Any() const
{
	return Exhaust > 0 || Steam > 0 || HeatHaze > 0 || Smoke > 0 || Dust > 0 || Debris > 0 || Particles > 0
		|| Leaves > 0 || SunRays > 0 || Clouds > 0 || (Weather != Weather_Kind::None && WeatherStrength > 0);
}

World_Settings Read_World_Settings(INIClass & ini)
{
	World_Settings settings;
	char const * const section = "Performance";
	int const all = std::clamp(ini.ReadInteger(section, "WorldEffects", 0), 0, 100);
	auto strength = [&](char const * key) { return std::clamp(ini.ReadInteger(section, key, all), 0, 100); };
	settings.Exhaust = strength("Exhaust");
	settings.Steam = strength("Steam");
	settings.HeatHaze = strength("HeatHaze");
	settings.Smoke = strength("Smoke");
	settings.Dust = strength("Dust");
	settings.Debris = strength("Debris");
	settings.Particles = strength("Particles");
	settings.Leaves = strength("Leaves");
	settings.SunRays = strength("SunRays");
	settings.Clouds = strength("Clouds");
	Weather_Kind const fallback = all > 0 ? Weather_Kind::Auto : Weather_Kind::None;
	char value[32] = {};
	ini.ReadString(section, "Weather", "", value, sizeof(value));
	settings.Weather = value[0] == '\0' ? fallback : Weather_Named(value, fallback);
	settings.WeatherStrength = std::clamp(ini.ReadInteger(section, "WeatherStrength", 50), 0, 100);
	settings.Wind = std::clamp(ini.ReadInteger(section, "Wind", 30), 0, 100);
	value[0] = '\0';
	ini.ReadString(section, "WindDirection", "Auto", value, sizeof(value));
	char * end = nullptr;
	long const degrees = std::strtol(value, &end, 10);
	if (end == value || Platform_Stricmp(value, "Auto") == 0) {
		settings.WindDirection = -1;
	} else {
		settings.WindDirection = static_cast<int>(((degrees % 360) + 360) % 360);
	}
	return settings;
}

std::string World_Description(World_Settings const & settings)
{
	static char const * const weathers[] = {"None", "Auto", "Rain", "Snow", "Hail", "Storm"};
	std::string line = "WorldEffects: Exhaust " + std::to_string(settings.Exhaust) + ", Steam "
		+ std::to_string(settings.Steam) + ", HeatHaze " + std::to_string(settings.HeatHaze) + ", Smoke "
		+ std::to_string(settings.Smoke) + ", Dust " + std::to_string(settings.Dust) + ", Debris "
		+ std::to_string(settings.Debris) + ", Particles " + std::to_string(settings.Particles) + ", Leaves "
		+ std::to_string(settings.Leaves) + ", SunRays " + std::to_string(settings.SunRays) + ", Clouds "
		+ std::to_string(settings.Clouds) + "; Weather " + weathers[static_cast<int>(settings.Weather)] + " "
		+ std::to_string(settings.WeatherStrength) + "; Wind " + std::to_string(settings.Wind) + " "
		+ (settings.WindDirection < 0 ? std::string("Auto") : std::to_string(settings.WindDirection));
	return line;
}

namespace {

char const WorldPass[] = R"(
uniform sampler2D HazeMask;
uniform vec4 Clip;
uniform vec2 View;
uniform vec2 Drift;
uniform float Haze;
uniform float Clouds;
uniform float SunRays;
uniform float Darkness;

float Hash(vec2 p)
{
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float Noise(vec2 p)
{
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 s = f * f * (3.0 - 2.0 * f);
	return mix(mix(Hash(i), Hash(i + vec2(1.0, 0.0)), s.x), mix(Hash(i + vec2(0.0, 1.0)), Hash(i + vec2(1.0, 1.0)), s.x), s.y);
}

// Cloud cover over a map pixel, carried by the wind.
float Cover(vec2 map)
{
	vec2 p = (map - Drift) / 560.0;
	float value = 0.0;
	float weight = 0.5;
	for (int octave = 0; octave < 4; ++octave) {
		value += weight * Noise(p);
		p = p * 2.03 + vec2(17.0, 9.0);
		weight *= 0.5;
	}
	return value;
}

void main()
{
	vec2 pixel = Coord * TextureSize;
	if (pixel.x < Clip.x || pixel.y < Clip.y || pixel.x >= Clip.z || pixel.y >= Clip.w) {
		gl_FragColor = vec4(Pixel(vec2(0.0)), 1.0);
		return;
	}
	// Heat haze: the picture read a little off where the air shimmers.
	vec2 offset = vec2(0.0);
	if (Haze > 0.0) {
		float mask = min(texture2D(HazeMask, Coord).r, 1.0);
		if (mask > 0.004) {
			vec2 p = pixel * 0.11;
			offset = (vec2(Noise(p + vec2(0.0, Time * 3.5)), Noise(p + vec2(7.3, Time * 3.1 + 2.0))) - 0.5) * mask * Haze * 6.0;
		}
	}
	vec3 color = Pixel(offset);
	// Cloud shadows drifting over the ground.
	if (Clouds > 0.0) {
		float shade = smoothstep(0.48, 0.76, Cover(View + pixel));
		color *= 1.0 - shade * Clouds * 0.4;
	}
	// Sun rays from above the battlefield's top left: shafts of warm
	// light, through the gaps between the clouds when there are clouds,
	// lighting the ground (black stays black).
	if (SunRays > 0.0) {
		vec2 size = Clip.zw - Clip.xy;
		vec2 light = Clip.xy - vec2(0.2, 0.45) * size;
		vec2 toward = light - pixel;
		float angle = atan(toward.y, toward.x);
		float shafts = 0.45 + 0.55 * Noise(vec2(angle * 26.0, Time * 0.12));
		if (Clouds > 0.0) {
			vec2 step = toward * (0.6 / 12.0);
			vec2 at = pixel;
			float open = 0.0;
			for (int k = 0; k < 12; ++k) {
				at += step;
				open += 1.0 - smoothstep(0.48, 0.76, Cover(View + at)) * Clouds;
			}
			open /= 12.0;
			shafts *= open * open;
		}
		float reach = 1.0 - clamp(length(toward) / (1.6 * length(size)), 0.0, 1.0);
		float bright = dot(color, vec3(0.299, 0.587, 0.114));
		color += vec3(1.0, 0.9, 0.72) * 0.3 * reach * shafts * SunRays * (0.05 + bright);
	}
	// A stormy sky: darker and colder.
	if (Darkness > 0.0) {
		color = mix(color, color * vec3(0.70, 0.74, 0.84), clamp(Darkness, 0.0, 1.0));
	}
	gl_FragColor = vec4(color, 1.0);
}
)";

} // namespace

char const * World_Shader()
{
	return WorldPass;
}

World_Model::World_Model(std::uint32_t seed) : state(seed != 0 ? seed : 0x9E3779B9u)
{
	windAngle = Random() * 2.0f * Pi;
}

void World_Model::Configure(World_Settings const & wanted, int theaterNow)
{
	settings = wanted;
	theater = theaterNow;
}

float World_Model::Random()
{
	// xorshift32: the effects' own numbers.
	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;
	return static_cast<float>(state >> 8) * (1.0f / 16777216.0f);
}

float World_Model::Random(float low, float high)
{
	return low + (high - low) * Random();
}

bool World_Model::Chance(float probability)
{
	return Random() < probability;
}

int World_Model::Spawn_Count(float rate, float seconds)
{
	float const wanted = std::max(rate, 0.0f) * seconds;
	int count = static_cast<int>(wanted);
	if (Chance(wanted - static_cast<float>(count))) {
		++count;
	}
	return std::min(count, 400);
}

void World_Model::Add(Particle const & particle)
{
	if (static_cast<int>(particles.size()) >= Most) {
		return;
	}
	particles.push_back(particle);
}

namespace {

// A particle's defaults: a soft puff that lives a second.
struct Particle_Maker
{
	Sprite_Kind Kind = Sprite_Kind::Puff;
	float Life = 1.0f;
	float Size0 = 2.0f;
	float Size1 = 6.0f;
	float R = 1.0f, G = 1.0f, B = 1.0f, A = 1.0f;
};

} // namespace

void World_Model::Emit(Emitter const & emitter, float seconds)
{
	float const exhaust = settings.Exhaust / 100.0f;
	float const steam = settings.Steam / 100.0f;
	float const haze = settings.HeatHaze / 100.0f;
	float const smoke = settings.Smoke / 100.0f;
	float const dust = settings.Dust / 100.0f;
	float const leaves = settings.Leaves / 100.0f;

	// A particle somewhere along the emitter's way this frame.
	auto make = [&](Sprite_Kind kind, float life, float size0, float size1, float r, float g, float b, float a) {
		Particle particle{};
		float const along = Random();
		particle.Kind = kind;
		particle.X = emitter.X - emitter.MovedX * along;
		particle.Y = emitter.Y - emitter.MovedY * along;
		particle.H = std::max(emitter.Height - emitter.MovedHeight * along, 0.0f);
		particle.Life = life;
		particle.Size0 = size0;
		particle.Size1 = size1;
		particle.R = r, particle.G = g, particle.B = b, particle.A = a;
		particle.Angle = Random(0.0f, 2.0f * Pi);
		return particle;
	};
	auto spray = [&](Particle & particle, float speed) {
		float const angle = Random(0.0f, 2.0f * Pi);
		float const by = Random(0.3f, 1.0f) * speed;
		particle.VX += std::cos(angle) * by;
		particle.VY += std::sin(angle) * by * 0.5f;
	};

	switch (emitter.Kind) {
	case Emitter_Kind::Engine: {
		// Diesel smoke puffed out behind, more when it drives.
		int const puffs = Spawn_Count((1.5f + 9.0f * emitter.Rate) * exhaust, seconds);
		for (int index = 0; index < puffs; ++index) {
			float const grey = Random(0.26f, 0.36f);
			Particle particle = make(Sprite_Kind::Puff, Random(1.0f, 1.8f), 2.5f, Random(8.0f, 12.0f), grey, grey, grey + 0.02f,
				Random(0.30f, 0.45f));
			particle.VX = emitter.DirX * 18.0f;
			particle.VY = emitter.DirY * 18.0f;
			spray(particle, 6.0f);
			particle.VH = Random(4.0f, 10.0f);
			particle.Drag = 1.6f, particle.Lift = 9.0f, particle.Windy = 0.8f;
			Add(particle);
		}
		int const shimmer = Spawn_Count((2.0f + 6.0f * emitter.Rate) * haze, seconds);
		for (int index = 0; index < shimmer; ++index) {
			Particle particle = make(Sprite_Kind::Haze, Random(0.4f, 0.7f), 4.0f, 7.0f, 1.0f, 1.0f, 1.0f, 0.5f);
			particle.VH = 10.0f, particle.Drag = 1.0f, particle.Windy = 0.5f;
			Add(particle);
		}
		break;
	}
	case Emitter_Kind::Thruster:
	case Emitter_Kind::Rocket: {
		bool const rocket = emitter.Kind == Emitter_Kind::Rocket;
		float const scale = std::max(emitter.Size, 0.4f);
		// The flame: short-lived, bright, along the exhaust's way.
		int const flames = Spawn_Count((rocket ? 45.0f : 30.0f) * exhaust * scale, seconds);
		for (int index = 0; index < flames; ++index) {
			Particle particle = make(Sprite_Kind::Glow, Random(0.08f, 0.18f), 3.5f * scale, 1.5f * scale, 1.0f,
				Random(0.55f, 0.75f), Random(0.20f, 0.35f), Random(0.6f, 0.9f));
			float const back = rocket ? -1.0f : 1.0f; // a rocket's Dir is its flight, a thruster's its exhaust
			particle.VX = emitter.DirX * 70.0f * back;
			particle.VY = emitter.DirY * 70.0f * back;
			spray(particle, 8.0f);
			particle.Drag = 2.0f;
			Add(particle);
		}
		// The trail: white vapour behind a rocket, thin smoke behind a jet.
		float const trailRate = rocket ? 40.0f * std::max(steam, exhaust * 0.5f) : 10.0f * exhaust;
		int const trail = Spawn_Count(trailRate * scale, seconds);
		for (int index = 0; index < trail; ++index) {
			float const white = rocket ? Random(0.86f, 0.96f) : Random(0.62f, 0.72f);
			Particle particle = make(Sprite_Kind::Puff, rocket ? Random(1.3f, 2.2f) : Random(0.7f, 1.1f), 2.0f * scale,
				Random(8.0f, 12.0f) * scale, white, white, white + 0.02f, rocket ? Random(0.30f, 0.45f) : Random(0.15f, 0.25f));
			spray(particle, 5.0f);
			particle.VH = Random(-2.0f, 4.0f);
			particle.Drag = 2.0f, particle.Lift = 3.0f, particle.Windy = 0.6f;
			Add(particle);
		}
		int const shimmer = Spawn_Count(18.0f * haze * scale, seconds);
		for (int index = 0; index < shimmer; ++index) {
			Particle particle = make(Sprite_Kind::Haze, Random(0.3f, 0.5f), 6.0f * scale, 10.0f * scale, 1.0f, 1.0f, 1.0f, 0.8f);
			particle.Drag = 1.0f, particle.Windy = 0.3f;
			Add(particle);
		}
		break;
	}
	case Emitter_Kind::Wake: {
		int const sprays = Spawn_Count((2.0f + 14.0f * emitter.Rate) * steam, seconds);
		for (int index = 0; index < sprays; ++index) {
			Particle particle = make(Sprite_Kind::Puff, Random(0.6f, 1.2f), 1.5f, Random(5.0f, 8.0f), 0.86f, 0.91f, 0.96f,
				Random(0.25f, 0.40f));
			particle.H = 0.0f;
			spray(particle, 16.0f);
			particle.VH = Random(5.0f, 15.0f);
			particle.Drag = 2.0f, particle.Gravity = 12.0f, particle.Windy = 0.5f;
			Add(particle);
		}
		break;
	}
	case Emitter_Kind::Dust: {
		float r = 0.0f, g = 0.0f, b = 0.0f;
		Dust_Colour(theater, r, g, b);
		int const clouds = Spawn_Count((1.0f + 10.0f * emitter.Rate) * dust, seconds);
		for (int index = 0; index < clouds; ++index) {
			float const shade = Random(0.92f, 1.05f);
			Particle particle = make(Sprite_Kind::Puff, Random(1.2f, 2.2f), 3.0f, Random(10.0f, 15.0f), r * shade, g * shade,
				b * shade, Random(0.18f, 0.30f));
			particle.H = Random(0.0f, 3.0f);
			spray(particle, 10.0f);
			particle.VH = Random(2.0f, 6.0f);
			particle.Drag = 1.3f, particle.Lift = 2.0f, particle.Windy = 0.9f;
			Add(particle);
		}
		break;
	}
	case Emitter_Kind::Damage:
	case Emitter_Kind::Burning: {
		bool const red = emitter.Kind == Emitter_Kind::Burning || emitter.Rate >= 0.9f;
		float const width = std::max(emitter.Size, 8.0f);
		float const more = std::max(width / 30.0f, 1.0f);
		int const columns = Spawn_Count((red ? 7.0f : 3.0f) * smoke * more, seconds);
		for (int index = 0; index < columns; ++index) {
			float const dark = red ? Random(0.10f, 0.20f) : Random(0.25f, 0.38f);
			Particle particle = make(Sprite_Kind::Puff, Random(2.5f, 4.0f), 3.0f, Random(14.0f, 20.0f), dark, dark,
				dark + 0.01f, Random(0.30f, 0.45f));
			particle.X += Random(-0.35f, 0.35f) * width;
			particle.Y += Random(-0.15f, 0.15f) * width;
			particle.VH = Random(10.0f, 20.0f);
			particle.Drag = 0.8f, particle.Lift = 20.0f, particle.Windy = 1.0f;
			Add(particle);
		}
		if (red) {
			int const flames = Spawn_Count(10.0f * smoke * more, seconds);
			for (int index = 0; index < flames; ++index) {
				Particle particle = make(Sprite_Kind::Glow, Random(0.25f, 0.45f), Random(3.0f, 5.0f), 1.5f, 1.0f,
					Random(0.45f, 0.65f), Random(0.10f, 0.20f), Random(0.5f, 0.8f));
				particle.X += Random(-0.3f, 0.3f) * width;
				particle.Y += Random(-0.12f, 0.12f) * width;
				particle.VH = Random(15.0f, 30.0f);
				particle.Drag = 1.0f, particle.Windy = 0.4f;
				Add(particle);
			}
			int const shimmer = Spawn_Count(8.0f * haze * more, seconds);
			for (int index = 0; index < shimmer; ++index) {
				Particle particle = make(Sprite_Kind::Haze, Random(0.6f, 1.0f), 8.0f, 14.0f, 1.0f, 1.0f, 1.0f, 0.7f);
				particle.X += Random(-0.3f, 0.3f) * width;
				particle.H += 10.0f;
				particle.VH = 18.0f, particle.Drag = 0.5f, particle.Windy = 0.6f;
				Add(particle);
			}
		}
		break;
	}
	case Emitter_Kind::Tree: {
		if (theater == 5) {
			break; // no air on the moon
		}
		float const wind = std::sqrt(windX * windX + windY * windY);
		int const shed = Spawn_Count(leaves * (0.03f + wind / 60.0f * 0.35f), seconds);
		for (int index = 0; index < shed; ++index) {
			Particle particle{};
			if (theater == 1) {
				// Snow shaken from the branches.
				particle = make(Sprite_Kind::Puff, Random(2.5f, 4.0f), Random(0.9f, 1.4f), 1.0f, 0.96f, 0.97f, 1.0f, 0.85f);
			} else {
				bool const autumn = Chance(0.3f);
				particle = make(Sprite_Kind::Leaf, Random(4.0f, 6.5f), Random(1.6f, 2.4f), Random(1.6f, 2.4f),
					autumn ? Random(0.55f, 0.75f) : Random(0.20f, 0.35f), autumn ? Random(0.35f, 0.50f) : Random(0.38f, 0.55f),
					Random(0.08f, 0.15f), 0.95f);
				particle.Spin = Random(-4.0f, 4.0f);
			}
			particle.X += Random(-10.0f, 10.0f);
			particle.Y += Random(-6.0f, 6.0f);
			particle.H = emitter.Height + Random(-8.0f, 8.0f);
			particle.Gravity = 22.0f, particle.Drag = 1.4f, particle.Windy = 1.0f, particle.Sway = 14.0f;
			particle.Settles = true;
			Add(particle);
		}
		break;
	}
	}
}

void World_Model::Burst_Out(Burst const & burst)
{
	float const debris = settings.Debris / 100.0f;
	float const smoke = settings.Smoke / 100.0f;
	float const dust = settings.Dust / 100.0f;
	float const haze = settings.HeatHaze / 100.0f;
	bool const wreck = burst.Kind == Burst_Kind::Wreck;
	float const size = std::clamp(burst.Size, 0.3f, 4.0f);
	float const root = std::sqrt(size);
	auto at = [&](Sprite_Kind kind, float life, float size0, float size1, float r, float g, float b, float a) {
		Particle particle{};
		particle.Kind = kind;
		particle.X = burst.X;
		particle.Y = burst.Y;
		particle.H = burst.Height;
		particle.Life = life;
		particle.Size0 = size0;
		particle.Size1 = size1;
		particle.R = r, particle.G = g, particle.B = b, particle.A = a;
		particle.Angle = Random(0.0f, 2.0f * Pi);
		return particle;
	};
	auto fling = [&](Particle & particle, float low, float high) {
		float const angle = Random(0.0f, 2.0f * Pi);
		float const speed = Random(low, high) * root;
		particle.VX = std::cos(angle) * speed;
		particle.VY = std::sin(angle) * speed * 0.5f;
	};

	if (debris > 0.0f) {
		// The flash, for Bloom to catch.
		Particle flash = at(Sprite_Kind::Glow, 0.16f, 9.0f * root, 14.0f * root, 1.0f, 0.86f, 0.6f, 0.85f * debris);
		Add(flash);
		int const sparks = static_cast<int>((wreck ? 14.0f : 5.0f + 8.0f * size) * debris);
		for (int index = 0; index < sparks; ++index) {
			Particle particle = at(Sprite_Kind::Spark, Random(0.35f, 0.8f), Random(0.6f, 1.0f), 0.5f, 1.0f, Random(0.7f, 0.9f),
				Random(0.3f, 0.5f), 1.0f);
			fling(particle, 70.0f, 200.0f);
			particle.VH = Random(40.0f, 180.0f);
			particle.Gravity = 320.0f, particle.Drag = 0.6f;
			Add(particle);
		}
		int const chunks = static_cast<int>((wreck ? 6.0f * size + 4.0f : 1.0f + 3.0f * size) * debris);
		for (int index = 0; index < chunks; ++index) {
			float const dark = Random(0.12f, 0.28f);
			Particle particle = at(Sprite_Kind::Chunk, Random(2.5f, 3.5f), Random(1.0f, wreck ? 2.6f : 1.8f), 0.0f, dark,
				dark * 0.95f, dark * 0.9f, 1.0f);
			particle.Size1 = particle.Size0;
			fling(particle, 30.0f, wreck ? 140.0f : 110.0f);
			particle.VH = Random(70.0f, 240.0f);
			particle.Gravity = 420.0f, particle.Drag = 0.2f, particle.Spin = Random(-12.0f, 12.0f);
			particle.Bounce = true;
			Add(particle);
		}
	}
	if (dust > 0.0f && !wreck && burst.Height < 8.0f) {
		float r = 0.0f, g = 0.0f, b = 0.0f;
		Dust_Colour(theater, r, g, b);
		int const ring = static_cast<int>((4.0f + 5.0f * size) * dust);
		for (int index = 0; index < ring; ++index) {
			Particle particle = at(Sprite_Kind::Puff, Random(1.4f, 2.4f), 3.0f * root, Random(12.0f, 18.0f) * root, r, g, b,
				Random(0.22f, 0.34f));
			fling(particle, 25.0f, 60.0f);
			particle.VH = Random(5.0f, 15.0f);
			particle.Drag = 2.0f, particle.Lift = 2.0f, particle.Windy = 0.8f;
			Add(particle);
		}
	}
	if (smoke > 0.0f) {
		int const column = static_cast<int>((wreck ? 6.0f : 2.0f + 2.5f * size) * smoke);
		for (int index = 0; index < column; ++index) {
			float const dark = Random(0.14f, 0.26f);
			Particle particle = at(Sprite_Kind::Puff, Random(2.5f, 4.5f), 4.0f * root, Random(16.0f, 24.0f) * root, dark, dark,
				dark, Random(0.30f, 0.42f));
			fling(particle, 5.0f, 20.0f);
			particle.H += Random(0.0f, 10.0f) * root;
			particle.VH = Random(15.0f, 35.0f);
			particle.Drag = 0.9f, particle.Lift = 18.0f, particle.Windy = 1.0f;
			Add(particle);
		}
		if (wreck) {
			// The wreck burns on for a while.
			if (fires.size() < 64) {
				fires.push_back(Fire{burst.X, burst.Y, burst.Height, size, Random(5.0f, 9.0f)});
			}
		}
	}
	if (haze > 0.0f) {
		int const shimmer = static_cast<int>((2.0f + 2.0f * size) * haze);
		for (int index = 0; index < shimmer; ++index) {
			Particle particle = at(Sprite_Kind::Haze, Random(0.8f, 1.4f), 10.0f * root, 22.0f * root, 1.0f, 1.0f, 1.0f, 0.9f);
			fling(particle, 5.0f, 15.0f);
			particle.VH = 20.0f, particle.Drag = 0.6f, particle.Windy = 0.5f;
			Add(particle);
		}
	}
}

void World_Model::Wind_Step(float seconds)
{
	bool const storm = weatherNow == Weather_Kind::Storm;
	float speed = settings.Wind / 100.0f * 80.0f;
	if (storm) {
		speed = std::max(speed * 1.8f, 50.0f);
	}
	if (theater == 5) {
		speed = 0.0f; // the moon
	}
	float const gust = 1.0f + 0.35f * std::sin(time * 0.7f) * std::sin(time * 0.23f + 1.0f);
	if (settings.WindDirection < 0) {
		windAngle += (Random() - 0.5f) * 0.25f * seconds + std::sin(time * 0.05f) * 0.01f * seconds;
	} else {
		windAngle = static_cast<float>(settings.WindDirection) * Pi / 180.0f;
	}
	windX = std::sin(windAngle) * speed * gust;
	windY = -std::cos(windAngle) * speed * gust;
	driftX += windX * 0.6f * seconds;
	driftY += windY * 0.6f * seconds;
}

void World_Model::Weather_Step(float seconds, float viewX, float viewY, int width, int height)
{
	float const strength = settings.WeatherStrength / 100.0f;
	if (strength <= 0.0f || width <= 0 || height <= 0) {
		return;
	}
	float const area = static_cast<float>(width) * static_cast<float>(height) / 1.0e6f;
	// Room kept for what the battle gives off.
	if (static_cast<int>(particles.size()) >= Most * 6 / 10) {
		return;
	}
	// Where a falling thing starts: over the view and its sides upwind,
	// its ground point anywhere it can land on the screen.
	auto drop = [&](float fallHeight) {
		Particle particle{};
		float const margin = 80.0f + std::abs(windX) * 1.5f;
		particle.X = Random(viewX - margin, viewX + static_cast<float>(width) + margin);
		particle.Y = Random(viewY, viewY + static_cast<float>(height) + fallHeight);
		particle.H = fallHeight;
		particle.Angle = Random(0.0f, 2.0f * Pi);
		particle.Sky = true;
		return particle;
	};
	switch (weatherNow) {
	case Weather_Kind::Rain:
	case Weather_Kind::Storm: {
		bool const storm = weatherNow == Weather_Kind::Storm;
		int const drops = Spawn_Count(area * strength * (storm ? 5000.0f : 2500.0f), seconds);
		for (int index = 0; index < drops; ++index) {
			Particle particle = drop(Random(200.0f, 360.0f));
			particle.Kind = Sprite_Kind::Streak;
			particle.Life = 2.0f; // it lands first
			particle.Size0 = particle.Size1 = Random(0.5f, 0.8f);
			// Grey-blue: seen on snow and on dark ground alike.
			particle.R = 0.56f, particle.G = 0.62f, particle.B = 0.72f, particle.A = Random(0.35f, 0.50f);
			particle.VX = windX * 1.4f;
			particle.VY = windY * 0.7f;
			particle.VH = -Random(600.0f, 760.0f);
			particle.Splash = true;
			Add(particle);
		}
		break;
	}
	case Weather_Kind::Snow: {
		int const flakes = Spawn_Count(area * strength * 320.0f, seconds);
		for (int index = 0; index < flakes; ++index) {
			Particle particle = drop(Random(150.0f, 300.0f));
			particle.Kind = Sprite_Kind::Puff;
			particle.Life = 12.0f;
			particle.Size0 = particle.Size1 = Random(0.8f, 1.7f);
			particle.R = 0.95f, particle.G = 0.96f, particle.B = 1.0f, particle.A = Random(0.65f, 0.9f);
			particle.VX = windX;
			particle.VY = windY * 0.5f;
			particle.VH = -Random(35.0f, 65.0f);
			// Falling as fast as the air lets it: Gravity / Drag.
			particle.Gravity = -particle.VH;
			particle.Drag = 1.0f, particle.Windy = 1.0f, particle.Sway = Random(8.0f, 16.0f);
			particle.Spin = Random(1.0f, 2.5f);
			particle.Settles = true;
			Add(particle);
		}
		break;
	}
	case Weather_Kind::Hail: {
		int const stones = Spawn_Count(area * strength * 900.0f, seconds);
		for (int index = 0; index < stones; ++index) {
			Particle particle = drop(Random(200.0f, 340.0f));
			particle.Kind = Sprite_Kind::Streak;
			particle.Life = 2.5f;
			particle.Size0 = particle.Size1 = Random(1.0f, 1.5f);
			particle.R = 0.80f, particle.G = 0.84f, particle.B = 0.90f, particle.A = Random(0.60f, 0.80f);
			particle.VX = windX;
			particle.VY = windY * 0.5f;
			particle.VH = -Random(480.0f, 620.0f);
			particle.Gravity = 300.0f;
			particle.Bounce = true;
			Add(particle);
		}
		break;
	}
	default:
		break;
	}
}

void World_Model::Step(float seconds, std::vector<Emitter> const & emitters, std::vector<Burst> const & bursts, float viewX,
	float viewY, int width, int height, bool storm)
{
	// The weather in force and the sky's shade change even when paused.
	weatherNow = settings.Weather;
	if (weatherNow == Weather_Kind::Auto) {
		weatherNow = storm ? Weather_Kind::Storm : theater == 1 ? Weather_Kind::Snow : Weather_Kind::None;
	}
	if (settings.WeatherStrength <= 0) {
		weatherNow = Weather_Kind::None;
	}
	if (!(seconds > 0.0f)) {
		return;
	}
	seconds = std::min(seconds, 0.1f);
	time += seconds;
	float const strength = settings.WeatherStrength / 100.0f;
	float target = 0.0f;
	switch (weatherNow) {
	case Weather_Kind::Storm:
		target = 0.55f * strength + 0.15f;
		break;
	case Weather_Kind::Rain:
		target = 0.25f * strength;
		break;
	case Weather_Kind::Hail:
		target = 0.35f * strength;
		break;
	case Weather_Kind::Snow:
		target = 0.08f * strength;
		break;
	default:
		break;
	}
	darkness += (target - darkness) * std::min(1.0f, seconds * 0.5f);
	Wind_Step(seconds);

	for (Emitter const & emitter : emitters) {
		Emit(emitter, seconds);
	}
	for (Burst const & burst : bursts) {
		Burst_Out(burst);
	}
	// The burning wrecks.
	for (std::size_t index = 0; index < fires.size();) {
		Fire & fire = fires[index];
		fire.Left -= seconds;
		if (fire.Left <= 0.0f) {
			fires[index] = fires.back();
			fires.pop_back();
			continue;
		}
		Emitter burning;
		burning.Kind = Emitter_Kind::Burning;
		burning.X = fire.X;
		burning.Y = fire.Y;
		burning.Height = fire.H;
		burning.Size = 10.0f * fire.Size;
		burning.Rate = std::min(fire.Left / 3.0f, 1.0f);
		Emit(burning, seconds * burning.Rate);
		++index;
	}
	Weather_Step(seconds, viewX, viewY, width, height);

	for (std::size_t index = 0; index < particles.size();) {
		Particle & particle = particles[index];
		particle.Age += seconds;
		if (particle.Age >= particle.Life) {
			particles[index] = particles.back();
			particles.pop_back();
			continue;
		}
		float const slow = std::min(1.0f, particle.Drag * seconds);
		// The air slows it toward the wind's speed (as much as it carries).
		particle.VX += (windX * particle.Windy - particle.VX) * slow;
		particle.VY += (windY * 0.5f * particle.Windy - particle.VY) * slow;
		particle.VH += (particle.Lift - particle.Gravity) * seconds - particle.VH * slow;
		particle.Angle += particle.Spin * seconds;
		float const sway = particle.Sway != 0.0f ? std::sin(particle.Angle) * particle.Sway : 0.0f;
		particle.X += (particle.VX + sway) * seconds;
		particle.Y += particle.VY * seconds;
		particle.H += particle.VH * seconds;
		if (particle.H < 0.0f) {
			particle.H = 0.0f;
			if (particle.Bounce && particle.VH < -40.0f) {
				particle.VH = -particle.VH * 0.35f;
				particle.VX *= 0.5f;
				particle.VY *= 0.5f;
				particle.Spin *= 0.5f;
			} else if (particle.Splash) {
				// Rain: a splash, and the drop is gone.
				Particle splash = particle;
				splash.Kind = Sprite_Kind::Puff;
				splash.Age = 0.0f;
				splash.Life = 0.25f;
				splash.Size0 = 0.8f;
				splash.Size1 = 2.6f;
				splash.A = 0.35f;
				splash.VX = splash.VY = splash.VH = 0.0f;
				splash.Drag = splash.Gravity = splash.Lift = splash.Windy = splash.Sway = 0.0f;
				splash.Splash = splash.Bounce = splash.Settles = false;
				particles[index] = splash;
				++index;
				continue;
			} else if (particle.Settles) {
				// Snow and leaves lie a while, then fade.
				particle.Settles = false;
				particle.VX = particle.VY = particle.VH = 0.0f;
				particle.Gravity = particle.Lift = particle.Windy = particle.Sway = particle.Spin = 0.0f;
				particle.Drag = 0.0f;
				particle.Life = particle.Age + 1.5f;
			} else {
				if (particle.Bounce || particle.Gravity > 0.0f) {
					// Debris at rest.
					particle.VX = particle.VY = particle.Spin = 0.0f;
					particle.Gravity = 0.0f;
					particle.Bounce = false;
				}
				particle.VH = std::max(particle.VH, 0.0f);
			}
		}
		++index;
	}
}

void World_Model::Sprites(std::vector<World_Sprite> & out, float viewX, float viewY, int left, int top, int width,
	int height, std::vector<Game_Particle> const & gameParticles, bool (*seen)(float x, float y)) const
{
	float const right = static_cast<float>(left + width);
	float const bottom = static_cast<float>(top + height);
	for (Particle const & particle : particles) {
		if (particle.Sky && seen != nullptr && !seen(particle.X, particle.Y)) {
			continue;
		}
		float const share = particle.Life > 0.0f ? particle.Age / particle.Life : 1.0f;
		World_Sprite sprite;
		sprite.Kind = particle.Kind;
		sprite.X = particle.X - viewX + static_cast<float>(left);
		sprite.Y = particle.Y - particle.H - viewY + static_cast<float>(top);
		sprite.Size = Lerp(particle.Size0, particle.Size1, share);
		float const reach = sprite.Size + 40.0f;
		if (sprite.X < left - reach || sprite.X > right + reach || sprite.Y < top - reach || sprite.Y > bottom + reach) {
			continue;
		}
		// In over the first tenth of its life, out over the last 40%.
		float const fade = std::min(1.0f, share / 0.1f) * std::min(1.0f, (1.0f - share) / 0.4f);
		bool const falling = particle.Kind == Sprite_Kind::Streak || particle.Kind == Sprite_Kind::Spark;
		sprite.A = particle.A * (falling ? std::min(1.0f, (1.0f - share) / 0.3f) : fade);
		sprite.Angle = particle.Angle;
		if (falling) {
			// Its way on the screen over the last 1/30 of a second.
			sprite.DX = particle.VX * 0.035f;
			sprite.DY = (particle.VY - particle.VH) * 0.035f;
		}
		sprite.R = particle.R;
		sprite.G = particle.G;
		sprite.B = particle.B;
		out.push_back(sprite);
	}
	float const soft = settings.Particles / 100.0f;
	if (soft <= 0.0f) {
		return;
	}
	for (Game_Particle const & particle : gameParticles) {
		World_Sprite sprite;
		sprite.X = particle.X - viewX + static_cast<float>(left);
		sprite.Y = particle.Y - viewY + static_cast<float>(top);
		if (sprite.X < left - 60 || sprite.X > right + 60 || sprite.Y < top - 60 || sprite.Y > bottom + 60) {
			continue;
		}
		sprite.R = particle.R;
		sprite.G = particle.G;
		sprite.B = particle.B;
		switch (particle.Behaves) {
		case 0: // gas: a wide soft cloud of its colour
			sprite.Kind = Sprite_Kind::Puff;
			sprite.Size = particle.Size * 2.4f;
			sprite.A = 0.28f * soft;
			break;
		case 2: // fire: a glow around it
			sprite.Kind = Sprite_Kind::Glow;
			sprite.Size = particle.Size * 2.4f;
			sprite.R = std::max(sprite.R, 0.9f);
			sprite.G = std::max(sprite.G * 0.8f, 0.35f);
			sprite.B *= 0.5f;
			sprite.A = 0.35f * soft;
			break;
		case 3: // spark
		case 4: // railgun
			sprite.Kind = Sprite_Kind::Glow;
			sprite.Size = particle.Size * 1.8f;
			sprite.A = 0.5f * soft;
			break;
		default: // smoke: softer and fuller
			sprite.Kind = Sprite_Kind::Puff;
			sprite.Size = particle.Size * 2.0f;
			sprite.A = 0.30f * soft;
			break;
		}
		out.push_back(sprite);
	}
}

// The game's side.

namespace {

World_Settings config;

int Div256(int value)
{
	return (value + ((value >> 31) & 0xFF)) >> 8;
}

// A point's map pixel: its ground point's (X, Y) and how many pixels above
// that it is. `height` leptons above the ground.
void Map_Pixel(CoordStruct const & coords, int height, float & x, float & y, float & above)
{
	Point2D pixel;
	TacticalClass::ProjectLeptons(&pixel, coords.X, coords.Y);
	int const ground = TacticalClass::AdjustForZ(coords.Z - height);
	x = static_cast<float>(Div256(pixel.X));
	y = static_cast<float>(Div256(pixel.Y) - ground);
	above = static_cast<float>(TacticalClass::AdjustForZ(coords.Z) - ground);
}

// Whether the player at this computer can see `coords`.
bool Seen(CoordStruct const & coords)
{
	if (MapClass::Instance.Cells.Items == nullptr) {
		return false; // no map
	}
	return !MapClass::Instance.IsLocationShrouded(coords) && !MapClass::Instance.IsLocationFogged(coords);
}

// Whether the ground at map pixel (x, y) is out of the shroud (as the view
// finds the cell under a click, IsoTransformMatrix at height 0).
bool Ground_Seen(float x, float y)
{
	TacticalClass const * const tactical = TacticalClass::Instance;
	if (tactical == nullptr || MapClass::Instance.Cells.Items == nullptr) {
		return true; // no map (a test)
	}
	Vector3D<float> pixel;
	pixel.X = x;
	pixel.Y = y;
	pixel.Z = 0.0f;
	Vector3D<float> leptons;
	Matrix3D_MatrixApply(&leptons, &tactical->IsoTransformMatrix, &pixel);
	CoordStruct const coords{static_cast<int>(leptons.X), static_cast<int>(leptons.Y), 0};
	return !MapClass::Instance.IsLocationShrouded(coords);
}

// Whether the player sees `techno` as itself: on the map, not cloaked or
// disguised to them.
bool Seen(TechnoClass const * techno, CoordStruct const & coords)
{
	if (!techno->IsOnMap || techno->InLimbo || techno->Health <= 0) {
		return false;
	}
	HouseClass const * const player = HouseClass::CurrentPlayer;
	bool const friendly = player != nullptr && (techno->Owner == player || player->IsAlliedWith(techno));
	if (!friendly) {
		if (techno->IsDisguised() || techno->VisualCharacter(0, nullptr) != 0 || !Seen(coords)) {
			return false;
		}
	} else if (techno->CloakState != 0) {
		return false; // cloaking, cloaked or uncloaking: quiet
	}
	return true;
}

bool Is_Tree(TerrainTypeClass const * type)
{
	if (type == nullptr || type->SpawnsTiberium) {
		return false;
	}
	auto has = [](char const * text, char const * part) {
		std::size_t const length = std::strlen(part);
		for (char const * at = text; *at != '\0'; ++at) {
			std::size_t index = 0;
			while (index < length && at[index] != '\0'
				&& std::tolower(static_cast<unsigned char>(at[index])) == part[index]) {
				++index;
			}
			if (index == length) {
				return true;
			}
		}
		return false;
	};
	if (has(type->Name, "veinhole") || has(type->Name, "tiberium")) {
		return false;
	}
	return has(type->Name, "tree") || std::strncmp(type->ID, "TREE", 4) == 0 || std::strncmp(type->ID, "TC0", 3) == 0;
}

// Where each techno, bullet and tree was last frame (its map pixel), to
// know how it moves.
struct Track
{
	float X, Y, H;          // this frame's
	float LastX, LastY, LastH; // the frame before's
	int Frame;
	float Speed; // pixels a game frame
	float DirX, DirY;
	bool Seen;
};

struct World_State
{
	World_Model Model{static_cast<std::uint32_t>(
		std::chrono::steady_clock::now().time_since_epoch().count() & 0xFFFFFFFFu)};
	std::unordered_map<void const *, Track> Tracks;
	std::vector<Burst> Bursts;
	std::vector<Emitter> Emitters;
	std::vector<Game_Particle> Particles;
	std::vector<World_Sprite> Sprites;
	std::chrono::steady_clock::time_point Last{};
	int LastFrame = -1;
	bool Started = false;
};

World_State & State()
{
	static World_State state;
	return state;
}

// The movement of `object` (at map pixel x, y, h) since it was last seen:
// its speed in pixels a game frame and its way on the screen.
Track & Follow(World_State & state, void const * object, float x, float y, float h, int frame)
{
	auto found = state.Tracks.find(object);
	if (found == state.Tracks.end()) {
		Track & track = state.Tracks[object];
		track = Track{x, y, h, x, y, h, frame, 0.0f, 0.0f, 0.0f, true};
		return track;
	}
	Track & track = found->second;
	track.Seen = true;
	track.LastX = track.X;
	track.LastY = track.Y;
	track.LastH = track.H;
	track.X = x;
	track.Y = y;
	track.H = h;
	float const dx = x - track.LastX;
	float const dy = y - track.LastY;
	float const dh = h - track.LastH;
	int const frames = frame - track.Frame;
	if (frames > 0) {
		float const length = std::sqrt(dx * dx + dy * dy);
		track.Speed = std::sqrt(dx * dx + dy * dy + dh * dh) / static_cast<float>(frames);
		if (length > 0.01f) {
			track.DirX = dx / length;
			track.DirY = dy / length;
		}
		track.Frame = frame;
	} else if (frames < 0) {
		track.Speed = 0.0f; // a new game
		track.Frame = frame;
	}
	return track;
}

void Moved(Emitter & emitter, Track const & track)
{
	emitter.MovedX = track.X - track.LastX;
	emitter.MovedY = track.Y - track.LastY;
	emitter.MovedHeight = track.H - track.LastH;
	// A jump (a teleport, a new game, a unit leaving a transport) leaves no trail.
	if (std::abs(emitter.MovedX) + std::abs(emitter.MovedY) + std::abs(emitter.MovedHeight) > 160.0f) {
		emitter.MovedX = emitter.MovedY = emitter.MovedHeight = 0.0f;
	}
}

void Gather_Technos(World_State & state, int frame, float viewX, float viewY, int width, int height)
{
	RulesClass const * const rules = RulesClass::Instance;
	double const yellow = rules != nullptr ? rules->ConditionYellow : 0.5;
	double const red = rules != nullptr ? rules->ConditionRed : 0.25;
	DynamicVectorClass<TechnoClass *> const & technos = TechnoClass::Array;
	for (int index = 0; index < technos.Count; ++index) {
		TechnoClass const * const techno = technos.Items[index];
		if (techno == nullptr) {
			continue;
		}
		CoordStruct coords;
		techno->GetCoords(&coords);
		int const lift = techno->GetHeight();
		float x = 0.0f, y = 0.0f, above = 0.0f;
		Map_Pixel(coords, lift, x, y, above);
		if (x < viewX - 200.0f || x > viewX + width + 200.0f || y < viewY - 200.0f || y > viewY + height + 300.0f) {
			continue;
		}
		if (!Seen(techno, coords)) {
			continue;
		}
		Track & track = Follow(state, techno, x, y, above, frame);
		AbstractType const kind = techno->WhatAmI();
		TechnoTypeClass const * const type = techno->GetTechnoType();
		if (type == nullptr) {
			continue;
		}
		bool const moving = track.Speed > 0.05f;
		float const rate = std::clamp(track.Speed / 3.0f, 0.0f, 1.0f);
		Emitter emitter;
		emitter.X = x;
		emitter.Y = y;
		emitter.Height = above;
		Moved(emitter, track);

		if (kind == AbstractType::Aircraft || ((kind == AbstractType::Unit || kind == AbstractType::Infantry) && type->JumpJet)) {
			if (above > 6.0f) {
				emitter.Kind = type->MissileSpawn ? Emitter_Kind::Rocket : Emitter_Kind::Thruster;
				if (emitter.Kind == Emitter_Kind::Rocket) {
					emitter.DirX = track.DirX;
					emitter.DirY = track.DirY;
				} else if (kind == AbstractType::Aircraft && moving) {
					emitter.DirX = -track.DirX; // behind it
					emitter.DirY = -track.DirY;
				} else {
					emitter.DirX = 0.0f; // down, hovering
					emitter.DirY = 1.0f;
				}
				emitter.Size = kind == AbstractType::Infantry ? 0.5f : 1.0f;
				state.Emitters.push_back(emitter);
				if (above < 90.0f && kind != AbstractType::Aircraft) {
					// Dust blown up beneath it.
					Emitter below = emitter;
					below.Kind = Emitter_Kind::Dust;
					below.Height = 0.0f;
					below.MovedHeight = 0.0f;
					below.Rate = 0.6f * (1.0f - above / 90.0f);
					state.Emitters.push_back(below);
				}
			}
		} else if (kind == AbstractType::Unit) {
			CellStruct const cellAt{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
			CellClass const * const cell = MapClass::Instance.GetCellAt(cellAt);
			LandType const land = cell != nullptr ? cell->Land : LandType::Clear;
			if (land == LandType::Water || land == LandType::Beach) {
				if (moving && land == LandType::Water) {
					emitter.Kind = Emitter_Kind::Wake;
					emitter.Rate = rate;
					state.Emitters.push_back(emitter);
				}
			} else if (moving && (land == LandType::Clear || land == LandType::Rough || land == LandType::Tiberium
									 || land == LandType::Weeds)) {
				Emitter cloud = emitter;
				cloud.Kind = Emitter_Kind::Dust;
				cloud.Rate = rate;
				cloud.Height = 0.0f;
				cloud.X -= track.DirX * 6.0f;
				cloud.Y -= track.DirY * 3.0f;
				state.Emitters.push_back(cloud);
			}
			if (!type->Organic && !type->Naval) {
				Emitter engine = emitter;
				engine.Kind = Emitter_Kind::Engine;
				engine.Rate = moving ? rate : 0.0f;
				engine.Height = above + 8.0f;
				if (moving) {
					engine.X -= track.DirX * 9.0f;
					engine.Y -= track.DirY * 5.0f;
					engine.DirX = -track.DirX;
					engine.DirY = -track.DirY;
				} else {
					engine.DirX = 0.0f;
					engine.DirY = -0.3f;
				}
				state.Emitters.push_back(engine);
			}
		}

		// Damage: smoke from yellow, flames from red.
		if (kind != AbstractType::Infantry && type->Strength > 0) {
			double const health = static_cast<double>(techno->Health) / static_cast<double>(type->Strength);
			if (health <= yellow) {
				Emitter damage = emitter;
				damage.Kind = Emitter_Kind::Damage;
				damage.Rate = health <= red ? 1.0f : 0.6f;
				damage.Height = above + 10.0f;
				damage.Size = 16.0f;
				if (kind == AbstractType::Building) {
					BuildingTypeClass const * const building = static_cast<BuildingClass const *>(techno)->Type;
					damage.Size = building != nullptr ? 30.0f * static_cast<float>(building->GetFoundationWidth()) : 60.0f;
					damage.Height = above + 25.0f;
				}
				damage.MovedX = damage.MovedY = damage.MovedHeight = 0.0f;
				state.Emitters.push_back(damage);
			}
		}
	}
}

void Gather_Bullets(World_State & state, int frame, float viewX, float viewY, int width, int height)
{
	DynamicVectorClass<BulletClass *> const & bullets = BulletClass::Array;
	for (int index = 0; index < bullets.Count; ++index) {
		BulletClass const * const bullet = bullets.Items[index];
		if (bullet == nullptr || bullet->Type == nullptr || bullet->Type->Inviso || bullet->Type->ROT <= 0) {
			continue;
		}
		CoordStruct const coords = bullet->Location;
		int const lift = bullet->GetHeight();
		float x = 0.0f, y = 0.0f, above = 0.0f;
		Map_Pixel(coords, lift, x, y, above);
		if (x < viewX - 200.0f || x > viewX + width + 200.0f || y < viewY - 300.0f || y > viewY + height + 300.0f) {
			continue;
		}
		if (!Seen(coords)) {
			continue;
		}
		Track & track = Follow(state, bullet, x, y, above, frame);
		Emitter emitter;
		emitter.Kind = Emitter_Kind::Rocket;
		emitter.X = x;
		emitter.Y = y;
		emitter.Height = above;
		emitter.DirX = track.DirX;
		emitter.DirY = track.DirY;
		emitter.Size = 0.7f;
		Moved(emitter, track);
		state.Emitters.push_back(emitter);
	}
}

void Gather_Trees(World_State & state, float viewX, float viewY, int width, int height)
{
	DynamicVectorClass<TerrainClass *> const & terrains = TerrainClass::Array;
	for (int index = 0; index < terrains.Count; ++index) {
		TerrainClass const * const terrain = terrains.Items[index];
		if (terrain == nullptr || !terrain->IsOnMap || !Is_Tree(terrain->Type)) {
			continue;
		}
		CoordStruct const coords = terrain->Location;
		float x = 0.0f, y = 0.0f, above = 0.0f;
		Map_Pixel(coords, 0, x, y, above);
		if (x < viewX - 40.0f || x > viewX + width + 40.0f || y < viewY - 20.0f || y > viewY + height + 60.0f) {
			continue;
		}
		if (!Seen(coords)) {
			continue;
		}
		Emitter emitter;
		emitter.Kind = Emitter_Kind::Tree;
		emitter.X = x;
		emitter.Y = y;
		emitter.Height = 38.0f;
		state.Emitters.push_back(emitter);
	}
}

void Gather_Particles(World_State & state, float viewX, float viewY, int width, int height)
{
	DynamicVectorClass<ParticleClass *> const & particles = ParticleClass::Array;
	for (int index = 0; index < particles.Count && state.Particles.size() < 3000; ++index) {
		ParticleClass const * const particle = particles.Items[index];
		if (particle == nullptr || particle->Type == nullptr) {
			continue;
		}
		CoordStruct const coords = particle->Location;
		float x = 0.0f, y = 0.0f, above = 0.0f;
		Map_Pixel(coords, 0, x, y, above);
		if (x < viewX - 60.0f || x > viewX + width + 60.0f || y < viewY - 60.0f || y > viewY + height + 60.0f) {
			continue;
		}
		if (!Seen(coords)) {
			continue;
		}
		Game_Particle shown;
		shown.Behaves = particle->Type->BehavesLike;
		shown.X = x;
		shown.Y = y;
		static float const sizes[] = {14.0f, 12.0f, 10.0f, 3.0f, 4.0f};
		shown.Size = shown.Behaves >= 0 && shown.Behaves <= 4 ? sizes[shown.Behaves] : 10.0f;
		ColorStruct colour = particle->Color;
		if (colour.R == 0 && colour.G == 0 && colour.B == 0) {
			colour = particle->Type->StartColor1;
		}
		shown.R = colour.R / 255.0f;
		shown.G = colour.G / 255.0f;
		shown.B = colour.B / 255.0f;
		if (shown.R + shown.G + shown.B < 0.05f) {
			shown.R = shown.G = shown.B = 0.5f;
		}
		state.Particles.push_back(shown);
	}
}

} // namespace

World_Settings const & World_Config()
{
	return config;
}

void Set_World_Settings(World_Settings const & settings)
{
	config = settings;
}

bool World_On()
{
	return config.Any() && Gpu_Renderer();
}

void World_Frame(Surface * surface)
{
	if (!World_On() || surface == nullptr || TacticalClass::Instance == nullptr) {
		return;
	}
	World_State & state = State();
	int const theater = ScenarioClass::Instance != nullptr ? ScenarioClass::Instance->Theater : 0;
	state.Model.Configure(config, theater);
	auto const now = std::chrono::steady_clock::now();
	float seconds = state.Started ? std::chrono::duration<float>(now - state.Last).count() : 0.0f;
	state.Started = true;
	state.Last = now;
	int const frame = Unsorted::CurrentFrame;
	if (frame == state.LastFrame) {
		seconds = 0.0f; // the game stands still (paused, or waiting): so do the effects
	}
	if (frame < state.LastFrame) {
		state.Tracks.clear(); // a new game
	}
	state.LastFrame = frame;

	Point2D const view = TacticalClass::Instance->TacticalPos;
	RectangleStruct const & bounds = DSurface::ViewBounds;
	float const viewX = static_cast<float>(view.X);
	float const viewY = static_cast<float>(view.Y);
	int const width = bounds.Width;
	int const height = bounds.Height;

	state.Emitters.clear();
	state.Particles.clear();
	for (auto & entry : state.Tracks) {
		entry.second.Seen = false;
	}
	if (seconds > 0.0f) {
		Gather_Technos(state, frame, viewX, viewY, width, height);
		Gather_Bullets(state, frame, viewX, viewY, width, height);
		if (config.Leaves > 0) {
			Gather_Trees(state, viewX, viewY, width, height);
		}
		// Those not seen this frame are forgotten (gone, or out of view).
		for (auto entry = state.Tracks.begin(); entry != state.Tracks.end();) {
			entry = entry->second.Seen ? std::next(entry) : state.Tracks.erase(entry);
		}
	}
	if (config.Particles > 0) {
		Gather_Particles(state, viewX, viewY, width, height);
	}
	state.Model.Step(seconds, state.Emitters, state.Bursts, viewX, viewY, width, height, LightningStorm::IsActive());
	if (seconds > 0.0f) {
		state.Bursts.clear();
	}

	// In the surface's pixels: the view's corner is at ViewBounds' corner.
	std::vector<World_Sprite> sprites;
	sprites.reserve(static_cast<std::size_t>(state.Model.Count()) + state.Particles.size());
	state.Model.Sprites(sprites, viewX, viewY, bounds.X, bounds.Y, width, height, state.Particles, Ground_Seen);
	World_Picture frameInfo;
	frameInfo.ViewX = viewX - static_cast<float>(bounds.X);
	frameInfo.ViewY = viewY - static_cast<float>(bounds.Y);
	frameInfo.DriftX = state.Model.Drift_X();
	frameInfo.DriftY = state.Model.Drift_Y();
	frameInfo.Haze = config.HeatHaze / 100.0f;
	frameInfo.Clouds = theater == 5 ? 0.0f : config.Clouds / 100.0f;
	frameInfo.SunRays = config.SunRays / 100.0f * (1.0f - std::min(state.Model.Darkness() * 2.0f, 1.0f));
	frameInfo.Darkness = state.Model.Darkness();
	frameInfo.Time = state.Model.Time();
	frameInfo.Theater = theater;
	Hand_World(surface, std::move(sprites), frameInfo);
}

void World_Blast(CoordStruct const & where, WarheadTypeClass const * warhead, int damage)
{
	if (!World_On() || damage <= 0 || TacticalClass::Instance == nullptr) {
		return;
	}
	World_State & state = State();
	if (state.Bursts.size() >= 256 || !Seen(where)) {
		return;
	}
	int const lift = std::max(where.Z - MapClass::Instance.GetZPos(where), 0);
	Burst burst;
	burst.Kind = Burst_Kind::Blast;
	Map_Pixel(where, lift, burst.X, burst.Y, burst.Height);
	float const spread = warhead != nullptr ? warhead->CellSpread : 0.0f;
	burst.Size = std::clamp(spread, 0.3f, 4.0f) * std::clamp(0.6f + static_cast<float>(damage) / 300.0f, 0.6f, 1.6f);
	state.Bursts.push_back(burst);
}

void World_Wreck(TechnoClass const * techno)
{
	if (!World_On() || techno == nullptr || TacticalClass::Instance == nullptr) {
		return;
	}
	World_State & state = State();
	CoordStruct coords;
	techno->GetCoords(&coords);
	if (state.Bursts.size() >= 256 || !Seen(coords)) {
		return;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	Burst burst;
	burst.Kind = Burst_Kind::Wreck;
	Map_Pixel(coords, techno->GetHeight(), burst.X, burst.Y, burst.Height);
	int const strength = type != nullptr ? type->Strength : 300;
	burst.Size = strength >= 1500 ? 3.0f : strength >= 600 ? 2.0f : 1.0f;
	state.Bursts.push_back(burst);
}

} // namespace Performance
} // namespace Library
