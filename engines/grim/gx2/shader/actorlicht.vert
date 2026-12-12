#version 450
// EMI-Figur mit Licht - nach shaders/emi_actorlights.vertex (11.12.2026).
// Wahrheitswerte als Kommazahl (> 0.5 = an): Bool-Register sind bei GX2 eigene
// Felder, Kommazahlen gehen den bekannten Weg ueber GX2SetVertexUniformReg.
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 texcoord;
layout(location = 2) in vec4 color;
layout(location = 3) in vec3 normal;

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
uniform mat4 normalMatrix;
uniform float hasAmbient;
uniform vec4 lightsPosition[8];
uniform vec4 lightsDirection[8];
uniform vec4 lightsColor[8];
uniform vec4 lightsParams[8];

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

	vec3 light = vec3(0.0, 0.0, 0.0);
	vec3 normalEye = normalize((normalMatrix * vec4(normal, 1.0)).xyz);
	for (int i = 0; i < 8; ++i) {
		float intensity = lightsColor[i].w;
		float light_type = lightsPosition[i].w;
		if (light_type >= 0.0) {
			vec3 vertexToLight;
			if (light_type > 0.0) {
				float falloffNear = lightsParams[i].x;
				float falloffFar = max(falloffNear, lightsParams[i].y);
				vertexToLight = lightsPosition[i].xyz - pos.xyz;
				float dist = length(vertexToLight);
				if (falloffFar == falloffNear)
					intensity = 0.0;
				else
					intensity *= clamp(1.0 - (dist - falloffNear) / (falloffFar - falloffNear), 0.0, 1.0);
				if (lightsDirection[i].w > -1.0) {
					float cosAngle = -dot(normalize(vertexToLight), normalize(lightsDirection[i].xyz));
					float cosPenumbra = clamp(lightsParams[i].w, 0.0, 1.0);
					float cosUmbra = clamp(lightsParams[i].z, 0.0, cosPenumbra);
					if (cosAngle <= cosPenumbra) {
						if (cosAngle < cosUmbra || cosPenumbra == cosUmbra)
							intensity = 0.0;
						else
							intensity *= (cosAngle - cosUmbra) / (cosPenumbra - cosUmbra);
					}
				}
			} else {
				vertexToLight = -lightsPosition[i].xyz;
			}
			intensity *= max(0.0, dot(normalEye, normalize(vertexToLight)));
		}
		light += lightsColor[i].xyz * intensity;
	}
	if (hasAmbient < 0.5)
		light += vec3(0.5, 0.5, 0.5);
	light /= max(1.0, max(max(light.x, light.y), light.z));
	Color *= vec4(light, 1.0);
}
