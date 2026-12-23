#version 450
// OpenGL 1.x texture environment (glTexEnv) and alpha test for the Tetraedge
// engine. uTexFlags.y: 0 MODULATE, 1 COMBINE (material mode 0: color modulated,
// alpha = environment color), 2 BLEND, 3 REPLACE.
in vec4 vColor;
in vec4 vTexCoord;
out vec4 outColor;
layout(binding = 0) uniform sampler2D tex;   // Y for movies
layout(binding = 1) uniform sampler2D texU;
layout(binding = 2) uniform sampler2D texV;
uniform vec4 uTexFlags;  // x texture on (2: YUV movie), y environment mode, z alpha test, w threshold
uniform vec4 uEnvColor;

void main() {
	vec4 c = vColor;
	if (uTexFlags.x > 0.5) {
		vec2 st = vTexCoord.xy / vTexCoord.w;
		vec4 t;
		if (uTexFlags.x > 1.5) {
			// Theora movie: YUV 4:2:0, ITU-R BT.601 limited range, like
			// YUVToRGBManager::kScaleITU on the CPU
			float y = (texture(tex, st).r - 16.0 / 255.0) * 1.164;
			float u = texture(texU, st).r - 0.5;
			float v = texture(texV, st).r - 0.5;
			t = vec4(clamp(vec3(y + 1.596 * v, y - 0.813 * v - 0.391 * u, y + 2.018 * u), 0.0, 1.0), 1.0);
		} else {
			t = texture(tex, st);
		}
		float env = uTexFlags.y;
		if (env < 0.5)
			c = c * t;
		else if (env < 1.5)
			c = vec4(c.rgb * t.rgb, uEnvColor.a);
		else if (env < 2.5)
			c = vec4(mix(c.rgb, uEnvColor.rgb, t.rgb), c.a * t.a);
		else
			c = t;
	}
	if (uTexFlags.z > 0.5 && c.a <= uTexFlags.w)
		discard;
	outColor = c;
}
