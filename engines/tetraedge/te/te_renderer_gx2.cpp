/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */


#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "tetraedge/te/te_renderer_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "common/config-manager.h"
#include "common/system.h"
#include "engines/util.h"
#include "graphics/renderer.h"

#include "engines/grim/gx2/gx2_schicht.h"
#include "tetraedge/tetraedge.h"
#include "tetraedge/te/te_camera.h"
#include "tetraedge/te/te_material.h"
#include "tetraedge/te/te_3d_texture.h"
#include "tetraedge/te/te_light.h"
#include "tetraedge/te/gx2/gx2_te_shader.h"

#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <gx2/enum.h>
#include <math.h>

namespace Tetraedge {

using Grim::Gx2::g_schicht;
using Grim::Gx2::Merkmal;
using Grim::Gx2::Programm;

bool teGx2Aktiv() {
	Graphics::RendererType r = Graphics::Renderer::parseTypeCode(ConfMan.get("renderer"));
	return r != Graphics::kRendererTypeTinyGL;
}

static inline uint32 jetztUs() {
	return (uint32)OSTicksToMicroseconds(OSGetSystemTime());
}

static inline void farbe4(float *z, const TeColor &c) {
	z[0] = c.r() / 255.0f;
	z[1] = c.g() / 255.0f;
	z[2] = c.b() / 255.0f;
	z[3] = c.a() / 255.0f;
}

static TeRendererGX2 *s_renderer = nullptr;

TeRendererGX2::TeRendererGX2() : _prog(nullptr), _lichtAn(false), _texAn(false), _textur(nullptr),
		_texU(nullptr), _texV(nullptr),
		_texKopfueber(false), _envArt(kEnvModulate), _alphaTest(false), _texGen(false), _matGlanz(0.0f),
		_vx(0), _vy(0), _vw(0), _vh(0), _schatten(false), _uvFeld(false),
		_bilder(0), _bildUs(0), _zeichenUs(0), _zeigenUs(0), _zeichnungen(0), _bildStart(0) {
	for (int i = 0; i < 8; i++) {
		// Grundwerte von OpenGL; Licht 0 hat weisses diffuses und Glanzlicht
		Licht &l = _licht[i];
		memset(&l, 0, sizeof(l));
		l.amb[3] = 1.0f;
		float w = i == 0 ? 1.0f : 0.0f;
		l.diff[0] = l.diff[1] = l.diff[2] = w;
		l.diff[3] = 1.0f;
		l.spec[0] = l.spec[1] = l.spec[2] = w;
		l.spec[3] = 1.0f;
		l.pos[2] = 1.0f;
		l.dir[2] = -1.0f;
		l.att[0] = 1.0f;
		l.kegelGrad = 180.0f;
	}
	_globalAmb[0] = _globalAmb[1] = _globalAmb[2] = 0.2f;
	_globalAmb[3] = 1.0f;
	_envFarbe[0] = _envFarbe[1] = _envFarbe[2] = _envFarbe[3] = 0.0f;
	_farbe[0] = _farbe[1] = _farbe[2] = _farbe[3] = 1.0f;
	// Materialgrundwerte von OpenGL
	_matAmb[0] = _matAmb[1] = _matAmb[2] = 0.2f;
	_matAmb[3] = 1.0f;
	_matDiff[0] = _matDiff[1] = _matDiff[2] = 0.8f;
	_matDiff[3] = 1.0f;
	_matSpec[0] = _matSpec[1] = _matSpec[2] = 0.0f;
	_matSpec[3] = 1.0f;
	_matEmis[0] = _matEmis[1] = _matEmis[2] = 0.0f;
	_matEmis[3] = 1.0f;
	_klar[0] = _klar[1] = _klar[2] = 0.0f;
	_klar[3] = 1.0f;
	s_renderer = this;
}

TeRendererGX2::~TeRendererGX2() {
	s_renderer = nullptr;
	g_schicht.warten();
	delete _prog;
	g_schicht.beenden();
}

TeRendererGX2 *TeRendererGX2::gx2() {
	return s_renderer;
}

void TeRendererGX2::init(uint width, uint height) {
	// Das Bild entsteht auf dem Chip; SDL bekommt es nur fuer die
	// Bildschirmtastatur und das ScummVM-Menue (RGB565 wie das Backend).
	Graphics::PixelFormat f(2, 5, 6, 5, 0, 11, 5, 0, 0);
	initGraphics(width, height, &f);

	if (!g_schicht.starten(width, height))
		error("GX2-Renderer fuer Syberia laesst sich nicht starten");
	static const Merkmal merkmale[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "normal",   1, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "texcoord", 2, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		{ "color",    3, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32 },
	};
	_prog = Programm::laden("te", gx2_te_gsh, merkmale, 4);
	if (!_prog)
		error("GX2-Renderer fuer Syberia: Shader fehlt");

	Grim::Gx2::Zustand &z = g_schicht.z;
	z.kehren = false;
	z.vorneCW = false;
	z.tiefeTest = true;
	z.tiefeSchreiben = true;
	z.tiefeVergleich = GX2_COMPARE_FUNC_LEQUAL;
	z.mischen = true;
	z.mischart = Grim::Gx2::kMischenNormal;
	z.alphaWieGl = true;
	z.farbeSchreiben = true;
	g_schicht.zustandGeaendert();
	_lichtAn = false;
	_clearColor = TeColor(0, 0, 0, 255);
	glKlarfarbe(0, 0, 0, 1.0f);
	_currentColor = TeColor(255, 255, 255, 255);
	_farbe[0] = _farbe[1] = _farbe[2] = _farbe[3] = 1.0f;
	_scissorEnabled = false;
	_scissorX = _scissorY = _scissorWidth = _scissorHeight = 0;
	_vx = _vy = 0;
	_vw = width;
	_vh = height;
	sichtSetzen();
	OSReport("TEGX2: Renderer %ux%u bereit\n", width, height);
}

void TeRendererGX2::sichtSetzen() {
	// GL zaehlt y von unten, der Chip von oben
	int h = g_schicht.zielHoch();
	g_schicht.sicht(_vx, h - _vy - _vh, _vw, _vh);
}

void TeRendererGX2::schere(bool an) {
	int h = g_schicht.zielHoch();
	g_schicht.schere(an, _scissorX, h - _scissorY - _scissorHeight, _scissorWidth, _scissorHeight);
}

void TeRendererGX2::clearBuffer(TeRenderer::Buffer buf) {
	g_schicht.loeschFarbe(_klar[0], _klar[1], _klar[2], _klar[3]);
	g_schicht.loeschen(buf & ColorBuffer, buf & DepthBuffer, buf & StencilBuffer, 0);
}

void TeRendererGX2::glKlarfarbe(float r, float g, float b, float a) {
	_klar[0] = r;
	_klar[1] = g;
	_klar[2] = b;
	_klar[3] = a;
}

void TeRendererGX2::colorMask(bool r, bool g, bool b, bool a) {
	g_schicht.z.farbeSchreiben = r || g || b || a;
	g_schicht.zustandGeaendert();
}

void TeRendererGX2::disableAllLights() {
	_lichtAn = false;
}

void TeRendererGX2::enableAllLights() {
	_lichtAn = true;
}

void TeRendererGX2::disableTexture() {
	_texAn = false;
	_textureEnabled = false;
}

void TeRendererGX2::enableTexture() {
	_texAn = true;
	_textureEnabled = true;
}

void TeRendererGX2::disableWireFrame() {
}

void TeRendererGX2::enableWireFrame() {
}

void TeRendererGX2::disableZBuffer() {
	g_schicht.z.tiefeTest = false;
	g_schicht.z.tiefeSchreiben = false;
	g_schicht.zustandGeaendert();
}

void TeRendererGX2::enableZBuffer() {
	g_schicht.z.tiefeTest = true;
	g_schicht.z.tiefeSchreiben = true;
	g_schicht.zustandGeaendert();
}

void TeRendererGX2::drawLine(const TeVector3f32 &from, const TeVector3f32 &to) {
	// nur fuer Fehlersuche in der Engine; TinyGL kann es auch nicht
}

void TeRendererGX2::loadMatrixToGL(const TeMatrix4x4 &matrix) {
	_gl[_matrixMode] = matrix;
}

void TeRendererGX2::loadProjectionMatrix(const TeMatrix4x4 &matrix) {
	_matrixMode = MM_GL_PROJECTION;
	_matriciesStacks[_matrixMode].loadIdentity();
	_matriciesStacks[_matrixMode].loadMatrix(matrix);
	_matrixMode = MM_GL_MODELVIEW;
	_matriciesStacks[_matrixMode].loadIdentity();
}

Common::String TeRendererGX2::renderer() {
	return "GX2";
}

Common::String TeRendererGX2::vendor() {
	return "Wii U GX2";
}

void TeRendererGX2::bindeTextur(const Grim::Gx2::Textur *t, bool kopfueber) {
	_textur = t;
	_texU = _texV = nullptr;
	_texKopfueber = kopfueber;
}

void TeRendererGX2::bindeYuv(const Grim::Gx2::Textur *y, const Grim::Gx2::Textur *u, const Grim::Gx2::Textur *v) {
	_textur = y;
	_texU = u;
	_texV = v;
	_texKopfueber = false;
}

void TeRendererGX2::texGenEbenen(const TeMatrix4x4 &ebenen) {
	// GL bringt die Ebenen beim Setzen mit der Inversen der Modelview in den Augenraum
	TeMatrix4x4 inv = _gl[MM_GL_MODELVIEW];
	inv.inverse();
	_gen = ebenen * inv;
}

void TeRendererGX2::zielSchatten(bool an) {
	g_schicht.ziel(an);
	_schatten = an && g_schicht.imNebenziel();
	sichtSetzen();
	if (_scissorEnabled)
		schere(true);
}

TeRendererGX2::Felder TeRendererGX2::hochladen(const float *lage, const float *normalen, const float *uv,
                                               const TeColor *farben, uint ecken) {
	Felder f;
	memset(&f, 0, sizeof(f));
	if (!ecken || !lage || !g_schicht.vorne())
		return f;
	uint32 t0 = jetztUs();
	Grim::Gx2::Schicht &g = g_schicht;
	f.ecken = ecken;
	f.lage = g.ring(lage, ecken * 12);
	f.norm = normalen ? g.ring(normalen, ecken * 12) : nullptr;
	f.uv = uv ? g.ring(uv, ecken * 8) : nullptr;
	if (farben) {
		f.farbe = g.ring(nullptr, ecken * 16);
		if (f.farbe) {
			float *z = (float *)f.farbe;
			for (uint i = 0; i < ecken; i++, z += 4)
				farbe4(z, farben[i]);
			g.geschrieben(f.farbe, ecken * 16);
		}
	}
	_zeichenUs += jetztUs() - t0;
	return f;
}

void TeRendererGX2::zeichne(int art, const Felder &f, bool mitUv, bool mitFarbe, const uint16 *idx, uint anzahl) {
	if (!f.lage || !anzahl || !_prog || !g_schicht.vorne())
		return;
	uint32 t0 = jetztUs();
	Grim::Gx2::Schicht &g = g_schicht;
	void *pLage = f.lage;
	void *pNorm = f.norm;
	void *pUv = mitUv ? f.uv : nullptr;
	void *pFarbe = mitFarbe ? f.farbe : nullptr;
	uint ecken = f.ecken;
	void *pIdx = g.ring(idx, anzahl * 2);
	if (!pIdx)
		return;

	Programm *p = _prog;
	const TeMatrix4x4 &mv = _gl[MM_GL_MODELVIEW];
	TeMatrix4x4 mvp = _gl[MM_GL_PROJECTION] * mv;
	p->wert("uMVP", mvp.getData(), 16);
	p->wert("uMV", mv.getData(), 16);
	p->wert("uTex", _gl[MM_GL_TEXTURE].getData(), 16);
	bool licht = _lichtAn;
	p->wert4("uSchalter", licht ? 1.0f : 0.0f, pFarbe ? 1.0f : 0.0f, pUv ? 1.0f : 0.0f, _texGen ? 1.0f : 0.0f);
	p->wert4("uSchalter2", pNorm ? 1.0f : 0.0f, _texKopfueber ? 1.0f : 0.0f, 0.0f, 0.0f);
	p->wert("uFarbe", _farbe, 4);
	if (_texGen)
		p->wert("uGen", _gen.getData(), 16);
	if (licht) {
		TeMatrix4x4 n = mv;
		n.inverse();
		n = n.transpose();
		p->wert("uNormal", n.getData(), 16);
		p->wert4("uNormalFest", 0.0f, 0.0f, 1.0f, 0.0f);
		p->wert("uMatAmb", _matAmb, 4);
		p->wert("uMatDiff", _matDiff, 4);
		p->wert("uMatSpec", _matSpec, 4);
		p->wert("uMatEmis", _matEmis, 4);
		p->wert4("uMatGlanz", _matGlanz, 0.0f, 0.0f, 0.0f);
		p->wert("uGlobAmb", _globalAmb, 4);
		float amb[32], diff[32], spec[32], pos[32], dir[32], att[32], spot[32];
		for (int i = 0; i < 8; i++) {
			const Licht &l = _licht[i];
			memcpy(amb + i * 4, l.amb, 16);
			memcpy(diff + i * 4, l.diff, 16);
			memcpy(spec + i * 4, l.spec, 16);
			memcpy(pos + i * 4, l.pos, 16);
			memcpy(dir + i * 4, l.dir, 16);
			att[i * 4 + 0] = l.att[0];
			att[i * 4 + 1] = l.att[1];
			att[i * 4 + 2] = l.att[2];
			att[i * 4 + 3] = l.an ? 1.0f : 0.0f;
			bool istSpot = l.kegelGrad < 179.99f;
			spot[i * 4 + 0] = istSpot ? cosf(l.kegelGrad * (float)M_PI / 180.0f) : -1.0f;
			spot[i * 4 + 1] = l.exponent;
			spot[i * 4 + 2] = istSpot ? 1.0f : 0.0f;
			spot[i * 4 + 3] = 0.0f;
		}
		p->feld4("uLAmb", amb, 8);
		p->feld4("uLDiff", diff, 8);
		p->feld4("uLSpec", spec, 8);
		p->feld4("uLPos", pos, 8);
		p->feld4("uLDir", dir, 8);
		p->feld4("uLAtt", att, 8);
		p->feld4("uLSpot", spot, 8);
	}
	bool tex = _texAn && _textur;
	float env = 0.0f;
	if (_envArt == kEnvCombine)
		env = 1.0f;
	else if (_envArt == kEnvBlend)
		env = 2.0f;
	else if (_envArt == kEnvReplace)
		env = 3.0f;
	const bool yuv = tex && _texU && _texV;
	p->wert4("uTexSchalter", tex ? (yuv ? 2.0f : 1.0f) : 0.0f, env, _alphaTest ? 1.0f : 0.0f, 0.5f);
	p->wert("uEnvFarbe", _envFarbe, 4);

	g.programm(p);
	g.textur(tex ? _textur : nullptr);
	g.texturUV(yuv ? _texU : nullptr, yuv ? _texV : nullptr);
	g.puffer(0, pLage, ecken * 12, 12);
	g.puffer(1, pNorm ? pNorm : pLage, ecken * 12, 12);
	g.puffer(2, pUv ? pUv : pLage, ecken * (pUv ? 8 : 12), pUv ? 8 : 12);
	if (pFarbe)
		g.puffer(3, pFarbe, ecken * 16, 16);
	else
		g.puffer(3, pLage, ecken * 12, 12);
	g.zeichneIdx((GX2PrimitiveMode)art, anzahl, (const uint16 *)pIdx);
	_zeichnungen++;
	_zeichenUs += jetztUs() - t0;
}

void TeRendererGX2::renderTransparentMeshes() {
	if (!_numTransparentMeshes)
		return;

	g_schicht.z.tiefeSchreiben = false;
	g_schicht.zustandGeaendert();

	optimiseTransparentMeshProperties();

	TeMaterial lastMaterial;
	int vertsDrawn = 0;
	// Die Felder aller durchscheinenden Meshes einmal hochladen, wie GL sie
	// einmal mit glVertexPointer u. a. setzt
	const Felder felder = hochladen((const float *)_transparentMeshVertexes.data(),
	                                (const float *)_transparentMeshNormals.data(),
	                                (const float *)_transparentMeshCoords.data(),
	                                _transparentMeshColors.data(), _transparentMeshVertexes.size());
	bool uvFeld = true, farbFeld = true;
	for (uint i = 0; i < _transparentMeshProps.size(); i++) {
		const TransparentMeshProperties &meshProperties = _transparentMeshProps[i];
		if (!meshProperties._shouldDraw)
			continue;

		const TeMaterial &material = meshProperties._material;

		meshProperties._camera->applyProjection();
		_matrixMode = MM_GL_MODELVIEW;
		const TeMatrix4x4 altMV = _gl[MM_GL_MODELVIEW];
		_matriciesStacks[_matrixMode].pushMatrix();
		_matriciesStacks[_matrixMode].loadMatrix(meshProperties._matrix);
		loadCurrentMatrixToGL();
		if (material._texture) {
			_texAn = true;
			_textureEnabled = true;
		}
		if (material._isShadowTexture) {
			uvFeld = false;
			farbFeld = false;
		}

		if (material != lastMaterial) {
			applyMaterial(material);
			lastMaterial = material;
		}

		if (meshProperties._scissorEnabled) {
			int sx = _scissorX, sy = _scissorY, sw = _scissorWidth, sh = _scissorHeight;
			_scissorX = meshProperties._scissorX;
			_scissorY = meshProperties._scissorY;
			_scissorWidth = meshProperties._scissorWidth;
			_scissorHeight = meshProperties._scissorHeight;
			schere(true);
			_scissorX = sx;
			_scissorY = sy;
			_scissorWidth = sw;
			_scissorHeight = sh;
		}
		_envArt = meshProperties._glTexEnvMode;
		zeichne(GX2_PRIMITIVE_MODE_TRIANGLES, felder, uvFeld, farbFeld,
		        _transparentMeshVertexNums.data() + vertsDrawn, meshProperties._vertexCount);

		vertsDrawn += meshProperties._vertexCount;

		if (material._isShadowTexture) {
			uvFeld = true;
			farbFeld = true;
		}
		_envArt = kEnvModulate;
		if (meshProperties._scissorEnabled)
			g_schicht.schere(false, 0, 0, 0, 0);
		if (material._texture) {
			_texAn = false;
			_textureEnabled = false;
		}
		_gl[MM_GL_MODELVIEW] = altMV;
		_matriciesStacks[_matrixMode].popMatrix();
		TeCamera::restore();
	}
	_numTransparentMeshes = 0;
	_pendingTransparentMeshProperties = 0;
	g_schicht.z.tiefeSchreiben = g_schicht.z.tiefeTest;
	g_schicht.zustandGeaendert();
	_transparentMeshProps.clear();
}

void TeRendererGX2::reset() {
	clearBuffer(AllBuffers);
	_matrixMode = MM_GL_PROJECTION;
	_matriciesStacks[MM_GL_PROJECTION].loadIdentity();
	_matrixMode = MM_GL_MODELVIEW;
	_matriciesStacks[MM_GL_MODELVIEW].loadIdentity();
}

void TeRendererGX2::setClearColor(const TeColor &col) {
	_clearColor = col;
	glKlarfarbe(col.r() / 255.0f, col.g() / 255.0f, col.b() / 255.0f, col.a() / 255.0f);
}

void TeRendererGX2::setCurrentColor(const TeColor &col) {
	if (col == _currentColor)
		return;
	farbe4(_farbe, col);
	_currentColor = col;
}

void TeRendererGX2::setMatrixMode(enum MatrixMode mode) {
	_matrixMode = mode;
}

void TeRendererGX2::setViewport(int x, int y, int w, int h) {
	_vx = x;
	_vy = y;
	_vw = w;
	_vh = h;
	sichtSetzen();
}

void TeRendererGX2::shadowMode(enum ShadowMode mode) {
	_shadowMode = mode;
	Grim::Gx2::Zustand &z = g_schicht.z;
	if (mode == ShadowModeNone) {
		z.kehren = false;
		g_schicht.zustandGeaendert();
		return;
	}
	z.kehren = mode == ShadowModeCreating;
	z.mischen = true;
	z.mischart = Grim::Gx2::kMischenNormal;
	g_schicht.zustandGeaendert();
	_lichtAn = false;
}

void TeRendererGX2::applyMaterial(const TeMaterial &m) {
	if (_shadowMode == TeRenderer::ShadowModeNone) {
		_lichtAn = m._enableLights;

		if (m._texture) {
			enableTexture();
			_uvFeld = true;
			m._texture->bind();
		}

		_alphaTest = false;
		if (m._mode == TeMaterial::MaterialMode0) {
			_envFarbe[0] = _envFarbe[1] = _envFarbe[2] = _envFarbe[3] = 1.0f;
			_envArt = kEnvCombine;
		} else {
			_envArt = kEnvModulate;
			if (m._mode != TeMaterial::MaterialMode1)
				_alphaTest = true;
		}
		farbe4(_matAmb, m._ambientColor);
		farbe4(_matSpec, m._specularColor);
		farbe4(_matEmis, m._emissionColor);
		_matGlanz = m._shininess;
		farbe4(_matDiff, m._diffuseColor);
		setCurrentColor(m._diffuseColor);
	} else if (_shadowMode == TeRenderer::ShadowModeCreating) {
		_lichtAn = false;
		_alphaTest = false;
		_envArt = kEnvModulate;
		for (int i = 0; i < 4; i++)
			_matAmb[i] = _matDiff[i] = _matSpec[i] = _matEmis[i] = 1.0f;
	}

	if (!m._isShadowTexture) {
		_texGen = false;
	} else {
		_envArt = kEnvModulate;
		_texGen = true;
		_lichtAn = false;
		_alphaTest = false;
		enableTexture();
		farbe4(_matAmb, m._diffuseColor);
		farbe4(_matDiff, m._diffuseColor);
		farbe4(_matSpec, m._diffuseColor);
		farbe4(_matEmis, m._diffuseColor);
	}
}

void TeRendererGX2::updateGlobalLight() {
	farbe4(_globalAmb, TeLight::globalAmbient());
	_globalAmb[3] = 1.0f;
}

void TeRendererGX2::updateScreen() {
	if (_schatten)
		zielSchatten(false);
	uint32 t0 = jetztUs();
	g_schicht.bildFertig();
	uint32 t1 = jetztUs();
	_zeigenUs += t1 - t0;
	if (_bildStart)
		_bildUs += t1 - _bildStart;
	_bildStart = t1;
	if (++_bilder == 90) {
		OSReport("TEGX2 %.1f Bilder/s, je Bild: zeichnen %.2f ms (%u mal), zeigen %.2f ms\n",
		         _bilder * 1000000.0 / (_bildUs ? _bildUs : 1), _zeichenUs / 1000.0 / _bilder,
		         (unsigned)(_zeichnungen / _bilder), _zeigenUs / 1000.0 / _bilder);
		_bilder = _bildUs = _zeichenUs = _zeigenUs = _zeichnungen = 0;
	}
}

} // end namespace Tetraedge

#endif
