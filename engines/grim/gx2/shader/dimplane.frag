#version 450
out vec4 outColor;
uniform float dim;
void main() {
	outColor = vec4(0.0, 0.0, 0.0, dim);
}
