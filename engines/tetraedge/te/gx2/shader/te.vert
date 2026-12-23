#version 450
// OpenGL 1.x fixed function for the Tetraedge engine: per-vertex lighting like
// glLight/glMaterial (no GL_COLOR_MATERIAL, no GL_NORMALIZE, infinite viewer),
// texture matrix and glTexGen(GL_EYE_LINEAR) for the shadow image.
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 texcoord;
layout(location = 3) in vec4 color;
uniform mat4 uMVP;
uniform mat4 uMV;
uniform mat4 uNormal;
uniform mat4 uTex;
uniform mat4 uGen;
uniform vec4 uFlags;   // x lighting, y vertex color, z vertex texcoord, w TexGen
uniform vec4 uFlags2;  // x vertex normal, y texture flipped (drawn by the GPU)
uniform vec4 uColor;      // glColor
uniform vec4 uConstNormal; // glNormal
uniform vec4 uMatAmb;
uniform vec4 uMatDiff;
uniform vec4 uMatSpec;
uniform vec4 uMatEmis;
uniform vec4 uMatShininess;   // x shininess
uniform vec4 uGlobAmb;
uniform vec4 uLAmb[8];
uniform vec4 uLDiff[8];
uniform vec4 uLSpec[8];
uniform vec4 uLPos[8];    // in eye space, w = 0: directional
uniform vec4 uLDir[8];    // spot direction in eye space
uniform vec4 uLAtt[8];    // x constant, y linear, z quadratic, w on
uniform vec4 uLSpot[8];   // x cos(cutoff), y exponent, z is a spot

out vec4 vColor;
out vec4 vTexCoord;

void main() {
	vec4 p = vec4(position, 1.0);
	gl_Position = uMVP * p;
	vec4 eye = uMV * p;
	vec4 c = uColor;
	if (uFlags.y > 0.5)
		c = color;
	if (uFlags.x > 0.5) {
		vec3 n = uConstNormal.xyz;
		if (uFlags2.x > 0.5)
			n = normal;
		n = mat3(uNormal) * n;
		vec3 sum = uMatEmis.rgb + uGlobAmb.rgb * uMatAmb.rgb;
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
						if (uMatShininess.x > 0.0)
							s = pow(nh, uMatShininess.x);
						t += s * uLSpec[i].rgb * uMatSpec.rgb;
					}
				}
				sum += att * t;
			}
		}
		c = vec4(clamp(sum, 0.0, 1.0), clamp(uMatDiff.a, 0.0, 1.0));
	}
	vColor = c;
	vec4 tc;
	if (uFlags.w > 0.5) {
		tc = uGen * eye;
	} else {
		tc = vec4(0.0, 0.0, 0.0, 1.0);
		if (uFlags.z > 0.5)
			tc.xy = texcoord;
	}
	tc = uTex * tc;
	if (uFlags2.y > 0.5)
		tc.y = tc.w - tc.y;
	vTexCoord = tc;
}
