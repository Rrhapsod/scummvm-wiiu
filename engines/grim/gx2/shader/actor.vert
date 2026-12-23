#version 450
// EMI actor without lights, after shaders/emi_actor.vertex. Booleans are floats
// (> 0.5 = on), because GX2 has separate registers for bool.
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 texcoord;
layout(location = 2) in vec4 color;

uniform mat4 modelMatrix;
uniform mat4 viewMatrix;
uniform mat4 projMatrix;
uniform vec4 cameraPos;
uniform float textured;
uniform float useVertexAlpha;
uniform vec4 uniformColor;
uniform float shadowActive;
uniform vec4 shadowColor;
uniform vec4 shadowLight;
uniform vec4 shadowPoint;
uniform vec4 shadowNormal;

out vec2 Texcoord;
out vec4 Color;

void main() {
	vec4 pos = vec4(position, 1.0);
	pos = modelMatrix * pos;
	if (shadowActive > 0.5) {
		pos /= pos.w;
		vec3 l = pos.xyz - shadowLight.xyz;
		float d = dot(shadowPoint.xyz - shadowLight.xyz, shadowNormal.xyz) / dot(l, shadowNormal.xyz);
		vec3 p = shadowLight.xyz + d * l;
		pos = vec4(p, 1.0);
	}
	pos -= vec4(cameraPos.xyz * pos.w, 0.0);
	pos = viewMatrix * pos;
	pos /= pos.w;
	pos.z *= -1.0;
	gl_Position = projMatrix * pos;

	if (shadowActive > 0.5)
		Color = vec4(shadowColor.xyz, 1.0);
	else
		Color = color;
	if (useVertexAlpha < 0.5)
		Color.a = 1.0;
	Color *= uniformColor;
	if (textured > 0.5)
		Texcoord = texcoord;
	else
		Texcoord = vec2(0.0, 0.0);
}
