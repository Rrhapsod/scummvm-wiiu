#version 450
// Emergency font, after shaders/grim_emerg.vertex
layout(location = 0) in vec2 position;
layout(location = 1) in vec2 texcoord;
uniform vec4 sizeWH;
uniform vec4 offsetXY;
uniform vec4 texOffsetXY;
uniform vec4 texScale;
out vec2 Texcoord;
void main() {
	vec2 tex = texcoord;
	tex.y = 1.0 - tex.y;
	tex *= texScale.xy;
	Texcoord = texOffsetXY.xy + tex;
	vec2 pos = offsetXY.xy + position * sizeWH.xy;
	pos.x = pos.x * 2.0 - 1.0;
	pos.y = -1.0 * (pos.y * 2.0 - 1.0);
	gl_Position = vec4(pos, 0.0, 1.0);
}
