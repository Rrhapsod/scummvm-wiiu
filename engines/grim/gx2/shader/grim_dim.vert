#version 450
// Dimmed region, after shaders/grim_dim.vertex (origin at the top left, so no
// flip)
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texcoord;
uniform vec4 scaleWH;
out vec2 Texcoord;
void main() {
	Texcoord = texcoord;
	vec2 pos = position * scaleWH.xy;
	pos.x = pos.x * 2.0 - 1.0;
	pos.y = -1.0 * (pos.y * 2.0 - 1.0);
	gl_Position = vec4(pos, 0.0, 1.0);
}
