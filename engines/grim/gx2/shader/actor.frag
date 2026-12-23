#version 450
// EMI actors and sprites, after shaders/emi_actor.fragment
in vec2 Texcoord;
in vec4 Color;
out vec4 outColor;
layout(binding = 0) uniform sampler2D tex;
uniform float textured;
uniform float alphaRef;
uniform float meshAlpha;

void main() {
	outColor = Color;
	if (textured > 0.5) {
		vec4 texColor = texture(tex, Texcoord);
		outColor.rgba *= texColor.rgba;
		outColor.a *= meshAlpha;
		if (outColor.a < alphaRef)
			discard;
	}
}
