#version 450
in vec2 Texcoord;
out vec4 outColor;
layout(binding = 0) uniform sampler2D tex;
uniform vec4 color;
void main() {
	outColor = vec4(color.xyz, texture(tex, Texcoord).a);
}
