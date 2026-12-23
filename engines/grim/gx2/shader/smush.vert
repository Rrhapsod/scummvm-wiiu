#version 450
// Movie frame, after shaders/grim_smush.vertex
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texcoord;
uniform vec4 scale;
uniform vec4 offset;
uniform vec4 texcrop;
out vec2 Texcoord;
void main() {
	Texcoord = texcoord * texcrop.xy;
	vec2 pos = scale.xy * position + offset.xy;
	pos.x = (pos.x * 2.0 - 1.0);
	pos.y = -1.0 * (pos.y * 2.0 - 1.0);
	gl_Position = vec4(pos, 0.0, 1.0);
}
