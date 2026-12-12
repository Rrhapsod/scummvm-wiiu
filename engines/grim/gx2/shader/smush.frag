#version 450
in vec2 Texcoord;
out vec4 outColor;
layout(binding = 0) uniform sampler2D tex;
void main() {
	vec4 c = texture(tex, Texcoord);
	outColor = vec4(c.rgb, 1.0);
}
