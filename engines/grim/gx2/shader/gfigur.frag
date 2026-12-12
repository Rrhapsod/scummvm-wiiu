#version 450
// Grim-Figur - nach shaders/grim_actor.fragment. Die Figur wird gegen das
// Tiefenbild des gemalten Hintergrunds geprueft (texZBuf: r = niedriges Byte,
// g = hohes Byte). zKipp waehlt, wie gl_FragCoord.y hier zaehlt: GL zaehlt von
// unten, der Chip der Wii U vermutlich von oben (Schalter gx2_zkipp).
in vec2 Texcoord;
in vec4 Color;
out vec4 outColor;
layout(binding = 0) uniform sampler2D tex;
layout(binding = 1) uniform sampler2D texZBuf;
uniform float textured;
uniform float hasZBuffer;
uniform vec4 texcropZBuf;
uniform vec4 screenSize;
uniform float alphaRef;
uniform float zKipp;

void main() {
	if (hasZBuffer > 0.5) {
		float y = (gl_FragCoord.y - 0.5) / screenSize.y;
		if (zKipp > 0.5)
			y = 1.0 - y;
		vec2 zCoord = vec2((gl_FragCoord.x - 0.5) / screenSize.x, y);
		vec4 s = texture(texZBuf, zCoord * texcropZBuf.xy);
		float sceneZ = s.g + s.r / 256.0;
		if (gl_FragCoord.z * 1.0039 > sceneZ)
			discard;
	}
	outColor = Color;
	if (textured > 0.5)
		outColor *= texture(tex, Texcoord);
	if (outColor.a < alphaRef)
		discard;
}
