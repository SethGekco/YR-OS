// An example effect of your own for YR OS's Performance plugin: copy it to
// Shaders\Sepia.glsl in the game's folder and add it to Effects= in
// RA2MD.INI's [Performance], for example Effects=Sepia:60. The prelude
// before it (docs/PLUGINS.md, "Effects of your own") gives Pixel(),
// Strength and the sizes.
void main()
{
	vec3 here = Pixel(vec2(0.0));
	vec3 aged = vec3(dot(here, vec3(0.393, 0.769, 0.189)),
		dot(here, vec3(0.349, 0.686, 0.168)),
		dot(here, vec3(0.272, 0.534, 0.131)));
	gl_FragColor = vec4(mix(here, clamp(aged, 0.0, 1.0), Strength), 1.0);
}
