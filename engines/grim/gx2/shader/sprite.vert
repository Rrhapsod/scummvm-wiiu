#version 450
// EMI-Sprite - nach shaders/emi_sprite.vertex. Die Farbe je Ecke war dort
// immer (1,1,1,1) (disableVertexAttribute), sie entfaellt.
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 texcoord;

uniform mat4 modelMatrix;
uniform mat4 viewMatrix;
uniform mat4 projMatrix;
uniform mat4 extraMatrix;
uniform vec4 cameraPos;
uniform float textured;
uniform float useVertexAlpha;
uniform vec4 uniformColor;
uniform vec4 spriteColor;
uniform float shadowActive;
uniform vec4 shadowColor;

out vec2 Texcoord;
out vec4 Color;

void main() {
	vec4 pos = vec4(position, 1.0);
	vec4 offset = modelMatrix * vec4(0.0, 0.0, 0.0, 1.0);
	offset -= vec4(cameraPos.xyz * offset.w, 0.0);
	offset = viewMatrix * offset;
	pos = extraMatrix * pos;
	pos += vec4(offset.xyz * pos.w, 0.0);
	pos /= pos.w;
	pos.z *= -1.0;
	gl_Position = projMatrix * pos;

	if (shadowActive > 0.5)
		Color = vec4(shadowColor.xyz, 1.0);
	else
		Color = vec4(1.0, 1.0, 1.0, 1.0);
	if (useVertexAlpha < 0.5)
		Color.a = 1.0;
	Color *= uniformColor;
	Color *= spriteColor;
	if (textured > 0.5)
		Texcoord = texcoord;
	else
		Texcoord = vec2(0.0, 0.0);
}
