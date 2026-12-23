#version 450
// After shaders/grim_dim.fragment
in vec2 Texcoord;
out vec4 outColor;
layout(binding = 0) uniform sampler2D tex;
void main() {
	vec4 c = texture(tex, Texcoord);
	float val = (c.r + c.g + c.b) / 10.0;
	outColor = vec4(val, val, val, 1.0);
}
