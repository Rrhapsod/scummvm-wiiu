#version 450
// Abgedunkelter Ausschnitt - nach shaders/grim_dim.vertex (Ecken in Bildpunkten,
// Ursprung oben links; GL hatte unten links, deshalb hier ohne Spiegeln)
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
