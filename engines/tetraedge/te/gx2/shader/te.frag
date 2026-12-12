#version 450
// Texturumgebung von OpenGL 1.x (glTexEnv) und Alphatest fuer die
// Syberia-Engine. uTexSchalter.y: 0 MODULATE, 1 COMBINE (Materialart 0:
// Farbe moduliert, Alpha = Umgebungsfarbe), 2 BLEND, 3 REPLACE.
in vec4 Farbe;
in vec4 Tex;
out vec4 outColor;
layout(binding = 0) uniform sampler2D tex;   // bei Filmen: Y
layout(binding = 1) uniform sampler2D texU;
layout(binding = 2) uniform sampler2D texV;
uniform vec4 uTexSchalter;  // x Textur an (2: Film in YUV), y Art, z Alphatest, w Schwelle
uniform vec4 uEnvFarbe;

void main() {
	vec4 c = Farbe;
	if (uTexSchalter.x > 0.5) {
		vec2 st = Tex.xy / Tex.w;
		vec4 t;
		if (uTexSchalter.x > 1.5) {
			// Theora-Film: YUV 4:2:0 nach ITU-R BT.601 (begrenzter Bereich),
			// wie YUVToRGBManager::kScaleITU auf der CPU
			float y = (texture(tex, st).r - 16.0 / 255.0) * 1.164;
			float u = texture(texU, st).r - 0.5;
			float v = texture(texV, st).r - 0.5;
			t = vec4(clamp(vec3(y + 1.596 * v, y - 0.813 * v - 0.391 * u, y + 2.018 * u), 0.0, 1.0), 1.0);
		} else {
			t = texture(tex, st);
		}
		float art = uTexSchalter.y;
		if (art < 0.5)
			c = c * t;
		else if (art < 1.5)
			c = vec4(c.rgb * t.rgb, uEnvFarbe.a);
		else if (art < 2.5)
			c = vec4(mix(c.rgb, uEnvFarbe.rgb, t.rgb), c.a * t.a);
		else
			c = t;
	}
	if (uTexSchalter.z > 0.5 && c.a <= uTexSchalter.w)
		discard;
	outColor = c;
}
