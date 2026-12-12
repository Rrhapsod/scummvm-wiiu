#version 450
// Grim-Figur mit Licht - nach shaders/grim_actorlights.vertex (11.12.2026)
layout(location = 0) in vec3 position;
layout(location = 1) in vec2 texcoord;
layout(location = 2) in vec3 normal;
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
uniform vec4 lightsPosition[8];
uniform vec4 lightsDirection[8];
uniform vec4 lightsColor[8];
uniform vec4 lightsParams[8];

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

	vec3 light = vec3(0.0, 0.0, 0.0);
	vec3 normalEye = normalize((viewMatrix * (modelMatrix * extraMatrix * vec4(normal, 0.0))).xyz);
	for (int i = 0; i < 8; ++i) {
		float intensity = lightsColor[i].w;
		float light_type = lightsPosition[i].w;
		if (light_type >= 0.0) {
			vec3 vertexToLight = lightsPosition[i].xyz;
			if (light_type > 0.0) {
				vertexToLight -= positionView.xyz;
				float dist = length(vertexToLight);
				intensity /= 1.0 + dist * (0.0 + dist * 1.0);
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
			}
			intensity *= max(0.0, dot(normalEye, normalize(vertexToLight)));
		}
		light += lightsColor[i].xyz * intensity;
	}
	light /= max(1.0, max(max(light.x, light.y), light.z));
	Color *= vec4(light, 1.0);
}
