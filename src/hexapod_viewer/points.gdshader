// One vertex for each point; gl_PointSize makes a square of it, as wide as the gap to its neighbour was for the lens.
//
// Drawn once for each picture. The engine draws what is opaque twice, its depth first; what has an alpha it draws in the
// later pass only, and with depth_draw_always it hides and is hidden all the same. See docs/research/09b, section 12.
// The engine spells it so. cspell:ignore MODELVIEW
shader_type spatial;
render_mode unshaded, cull_disabled, shadows_disabled, fog_disabled, blend_mix, depth_draw_always;

// How far a point is from its neighbour, for each metre it is from the lens, which is the origin.
uniform float gap = 0.0023;

const float SMALLEST = 1.0;
const float LARGEST = 64.0;

varying flat vec3 colour;

void vertex() {
	float ahead = max(-(MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).z, 0.001);
	float pixels_of_a_metre = abs(PROJECTION_MATRIX[1][1]) * VIEWPORT_SIZE.y * 0.5 / ahead;
	POINT_SIZE = clamp(length(VERTEX) * gap * pixels_of_a_metre, SMALLEST, LARGEST);
	colour = COLOR.rgb;
	// gl_compatibility takes the colour as it is stored: made linear there, the room came out black. Forward+ wants it linear.
	if (!OUTPUT_IS_SRGB) {
		colour = pow((colour + vec3(0.055)) / 1.055, vec3(2.4));
	}
}

void fragment() {
	ALBEDO = colour;
	ALPHA = 1.0;
}
