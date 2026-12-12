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

#ifndef TETRAEDGE_TE_TE_RENDERER_GX2_H
#define TETRAEDGE_TE_TE_RENDERER_GX2_H

#include "tetraedge/te/te_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "tetraedge/te/te_renderer.h"

namespace Grim {
namespace Gx2 {
class Programm;
struct Textur;
}
}

namespace Tetraedge {

/**
 * Die Engine spricht OpenGL 1.x mit Festfunktion. Dieser Renderer fuehrt den
 * GL-Zustand selbst (Matrizen, Licht, Material, Texturumgebung) und gibt ihn
 * beim Zeichnen einem Shader mit, der die Festfunktion nachrechnet
 * (te/gx2/shader). Die Aufrufe bleiben so in derselben Reihenfolge wie in
 * TeRendererOpenGL - wer dort etwas aendert, sollte hier nachsehen.
 */
class TeRendererGX2 : public TeRenderer {
public:
	// Werte wie die GL-Konstanten, weil TeMesh::getTexEnvMode sie weitergibt
	enum { kEnvModulate = 0x2100, kEnvBlend = 0x0BE2, kEnvReplace = 0x1E01, kEnvCombine = 0x8570 };

	TeRendererGX2();
	~TeRendererGX2() override;

	void clearBuffer(Buffer buf) override;
	void colorMask(bool r, bool g, bool b, bool a) override;
	void disableAllLights() override;
	void disableTexture() override;
	void disableWireFrame() override;
	void disableZBuffer() override;
	void drawLine(const TeVector3f32 &from, const TeVector3f32 &to) override;
	void enableAllLights() override;
	void enableTexture() override;
	void enableWireFrame() override;
	void enableZBuffer() override;
	void init(uint width, uint height) override;
	void loadProjectionMatrix(const TeMatrix4x4 &matrix) override;
	Common::String renderer() override;
	void renderTransparentMeshes() override;
	void reset() override;
	void setClearColor(const TeColor &col) override;
	void setCurrentColor(const TeColor &col) override;
	void setMatrixMode(enum MatrixMode mode) override;
	void setViewport(int x, int y, int w, int h) override;
	void shadowMode(enum ShadowMode mode) override;
	using TeRenderer::shadowMode;
	void applyMaterial(const TeMaterial &m) override;
	void updateGlobalLight() override;
	void updateScreen() override;
	Common::String vendor() override;

	/** der laufende Renderer; nullptr, wenn keiner (mehr) da ist */
	static TeRendererGX2 *gx2();

	// ---- GL-Zustand fuer Mesh, Textur, Licht und Schatten
	struct Licht {
		bool an;
		float amb[4], diff[4], spec[4];
		float pos[4];    // im Augenraum
		float dir[4];    // Spotrichtung im Augenraum
		float att[3];
		float kegelGrad; // GL_SPOT_CUTOFF in Grad, 180 = kein Spot
		float exponent;
	};
	Licht _licht[8];
	float _globalAmb[4];
	bool _lichtAn;

	/** glBindTexture: kopfueber = vom Chip gezeichnet (Zeile 0 oben) */
	void bindeTextur(const Grim::Gx2::Textur *t, bool kopfueber);
	/** ein Filmbild in drei Ebenen binden (Y, U, V); der Shader rechnet die Farben */
	void bindeYuv(const Grim::Gx2::Textur *y, const Grim::Gx2::Textur *u, const Grim::Gx2::Textur *v);
	/** eine Textur wird freigegeben: nicht mehr gebunden lassen */
	void vergiss(const Grim::Gx2::Textur *t) {
		if (_textur == t || _texU == t || _texV == t)
			_textur = _texU = _texV = nullptr;
	}
	void texEnv(uint32 art) { _envArt = art; }
	void alphaTest(bool an) { _alphaTest = an; }
	void texGen(bool an) { _texGen = an; }
	/** glTexGenfv(GL_EYE_PLANE) fuer s, t, r, q: Zeilen von ebenen, mit der jetzigen Modelview */
	void texGenEbenen(const TeMatrix4x4 &ebenen);
	void glKlarfarbe(float r, float g, float b, float a);
	void zielSchatten(bool an);
	const TeMatrix4x4 &glMatrix(MatrixMode m) const { return _gl[m]; }
	void setzeGlMatrix(MatrixMode m, const TeMatrix4x4 &mat) { _gl[m] = mat; }
	void schere(bool an);

	/** Eckenfelder eines Meshes im Ring des Bildes (glVertexPointer u. a.) */
	struct Felder {
		void *lage, *norm, *uv, *farbe;
		uint ecken;
	};
	/** Felder hochladen; fehlt eines (nullptr), gilt der feste Wert wie bei GL */
	Felder hochladen(const float *lage, const float *normalen, const float *uv, const TeColor *farben, uint ecken);
	/** glDrawElements; art ist ein GX2PrimitiveMode, mitUv/mitFarbe wie die eingeschalteten Felder */
	void zeichne(int art, const Felder &f, bool mitUv, bool mitFarbe, const uint16 *idx, uint anzahl);
	/** wie GL_TEXTURE_COORD_ARRAY: nur dann zaehlen die Texturkoordinaten des Meshes */
	bool _uvFeld;

protected:
	void loadMatrixToGL(const TeMatrix4x4 &matrix) override;

private:
	void sichtSetzen();

	Grim::Gx2::Programm *_prog;
	TeMatrix4x4 _gl[3];
	bool _texAn;
	const Grim::Gx2::Textur *_textur;
	const Grim::Gx2::Textur *_texU;   // nur bei Filmbildern in YUV
	const Grim::Gx2::Textur *_texV;
	bool _texKopfueber;
	uint32 _envArt;
	float _envFarbe[4];
	bool _alphaTest;
	bool _texGen;
	TeMatrix4x4 _gen;
	float _farbe[4];
	float _matAmb[4], _matDiff[4], _matSpec[4], _matEmis[4];
	float _matGlanz;
	float _klar[4];
	int _vx, _vy, _vw, _vh;
	bool _schatten;
	uint32 _bilder, _bildUs, _zeichenUs, _zeigenUs, _zeichnungen;
	uint32 _bildStart;
};

} // end namespace Tetraedge

#endif

#endif
