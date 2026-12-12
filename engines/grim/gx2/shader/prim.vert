#version 450
// Rechtecke und Linien - nach shaders/grim_primitive.vertex
layout(location = 0) in vec2 position;
uniform vec4 scaleWH;
void main() {
	vec2 pos = position * scaleWH.xy;
	pos.x = pos.x * 2.0 - 1.0;
	pos.y = -1.0 * (pos.y * 2.0 - 1.0);
	gl_Position = vec4(pos, 0.0, 1.0);
}
