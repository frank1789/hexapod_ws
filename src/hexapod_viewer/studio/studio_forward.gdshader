shader_type sky;
// The studio for Forward+, which keeps its lamps many times brighter than white. gl_compatibility does not, and the
// robot was tuned there. Not in the web viewer.

uniform sampler2D panorama : source_color, filter_linear;
uniform float energy;
uniform float brightest;

void sky() {
	COLOR = min(texture(panorama, SKY_COORDS).rgb * energy, vec3(brightest));
}
