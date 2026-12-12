#version 450
// Festfunktion von OpenGL 1.x fuer die Syberia-Engine (tetraedge) auf der
// Wii U nachgebaut (12.12.2026): Beleuchtung je Ecke wie glLight/glMaterial
// (ohne GL_COLOR_MATERIAL, ohne GL_NORMALIZE, Betrachter im Unendlichen),
// Texturmatrix und glTexGen(GL_EYE_LINEAR) fuer das Schattenbild.
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 texcoord;
layout(location = 3) in vec4 color;
uniform mat4 uMVP;
uniform mat4 uMV;
uniform mat4 uNormal;
uniform mat4 uTex;
uniform mat4 uGen;
uniform vec4 uSchalter;   // x Licht, y Farbe je Ecke, z Texturkoordinaten je Ecke, w TexGen
uniform vec4 uSchalter2;  // x Normale je Ecke, y Textur kopfueber (vom Chip gezeichnet)
uniform vec4 uFarbe;      // glColor
uniform vec4 uNormalFest; // glNormal
uniform vec4 uMatAmb;
uniform vec4 uMatDiff;
uniform vec4 uMatSpec;
uniform vec4 uMatEmis;
uniform vec4 uMatGlanz;   // x Glanzzahl
uniform vec4 uGlobAmb;
uniform vec4 uLAmb[8];
uniform vec4 uLDiff[8];
uniform vec4 uLSpec[8];
uniform vec4 uLPos[8];    // im Augenraum, w = 0 Richtung
uniform vec4 uLDir[8];    // Spotrichtung im Augenraum
uniform vec4 uLAtt[8];    // x konstant, y linear, z quadratisch, w an
uniform vec4 uLSpot[8];   // x cos(Kegel), y Exponent, z Spot ja

out vec4 Farbe;
out vec4 Tex;

void main() {
	vec4 p = vec4(position, 1.0);
	gl_Position = uMVP * p;
	vec4 eye = uMV * p;
	vec4 c = uFarbe;
	if (uSchalter.y > 0.5)
		c = color;
	if (uSchalter.x > 0.5) {
		vec3 n = uNormalFest.xyz;
		if (uSchalter2.x > 0.5)
			n = normal;
		n = mat3(uNormal) * n;
		vec3 summe = uMatEmis.rgb + uGlobAmb.rgb * uMatAmb.rgb;
		vec3 v = eye.xyz / eye.w;
		for (int i = 0; i < 8; i++) {
			if (uLAtt[i].w > 0.5) {
				vec3 L;
				float att = 1.0;
				if (uLPos[i].w == 0.0) {
					L = normalize(uLPos[i].xyz);
				} else {
					L = uLPos[i].xyz / uLPos[i].w - v;
					float d = length(L);
					L = L / d;
					att = 1.0 / (uLAtt[i].x + uLAtt[i].y * d + uLAtt[i].z * d * d);
				}
				if (uLSpot[i].z > 0.5) {
					float sd = dot(-L, normalize(uLDir[i].xyz));
					if (sd < uLSpot[i].x)
						att = 0.0;
					else if (uLSpot[i].y > 0.0)
						att = att * pow(max(sd, 0.0), uLSpot[i].y);
				}
				vec3 t = uLAmb[i].rgb * uMatAmb.rgb;
				float nl = dot(n, L);
				if (nl > 0.0) {
					t += nl * uLDiff[i].rgb * uMatDiff.rgb;
					vec3 h = normalize(L + vec3(0.0, 0.0, 1.0));
					float nh = dot(n, h);
					if (nh > 0.0) {
						float s = 1.0;
						if (uMatGlanz.x > 0.0)
							s = pow(nh, uMatGlanz.x);
						t += s * uLSpec[i].rgb * uMatSpec.rgb;
					}
				}
				summe += att * t;
			}
		}
		c = vec4(clamp(summe, 0.0, 1.0), clamp(uMatDiff.a, 0.0, 1.0));
	}
	Farbe = c;
	vec4 tc;
	if (uSchalter.w > 0.5) {
		tc = uGen * eye;
	} else {
		tc = vec4(0.0, 0.0, 0.0, 1.0);
		if (uSchalter.z > 0.5)
			tc.xy = texcoord;
	}
	tc = uTex * tc;
	if (uSchalter2.y > 0.5)
		tc.y = tc.w - tc.y;
	Tex = tc;
}
