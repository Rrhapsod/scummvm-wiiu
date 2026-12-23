#version 450
out vec4 outColor;
uniform vec4 color;
void main() {
	outColor = vec4(color.xyz, 1.0);
}
