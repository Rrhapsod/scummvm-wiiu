#version 450
// Grim-Figur ohne Licht - nach shaders/grim_actor.vertex (11.12.2026)
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 texcoord;

uniform mat4 modelMatrix;
uniform mat4 viewMatrix;
uniform mat4 projMatrix;
uniform mat4 extraMatrix;
uniform float textured;
uniform vec4 texScale;
uniform float shadowActive;
uniform vec4 shadowColor;
uniform vec4 shadowLight;
uniform vec4 shadowPoint;
uniform vec4 shadowNormal;

out vec2 Texcoord;
out vec4 Color;

void main() {
	vec4 pos = modelMatrix * extraMatrix * vec4(position, 1.0);
	if (shadowActive > 0.5) {
		pos /= pos.w;
		vec3 l = pos.xyz - shadowLight.xyz;
		float d = dot(shadowPoint.xyz - shadowLight.xyz, shadowNormal.xyz) / dot(l, shadowNormal.xyz);
		vec3 p = shadowLight.xyz + d * l;
		pos = vec4(p, 1.0);
	}
	vec4 positionView = viewMatrix * pos;
	gl_Position = projMatrix * positionView;

	// Die Farbe je Ecke ist bei Grim immer weiss (disableVertexAttribute)
	if (shadowActive > 0.5)
		Color = vec4(shadowColor.xyz, 1.0);
	else
		Color = vec4(1.0, 1.0, 1.0, 1.0);

	if (textured > 0.5)
		Texcoord = vec2(0.0, 1.0) + (texcoord / texScale.xy);
	else
		Texcoord = vec2(0.0, 0.0);
}
