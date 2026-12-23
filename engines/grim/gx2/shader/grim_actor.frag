#version 450
// Grim actor, after shaders/grim_actor.fragment. Tested against the depth of
// the painted background (texZBuf: r = low byte, g = high byte). zFlip reverses
// gl_FragCoord.y (option gx2_zflip).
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
uniform float zFlip;

void main() {
	if (hasZBuffer > 0.5) {
		float y = (gl_FragCoord.y - 0.5) / screenSize.y;
		if (zFlip > 0.5)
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
