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

// GX2-Renderer der Grim-Engine (Wii U, 11.12.2026) - Zeile fuer Zeile nach
// GfxOpenGLS. Wo hier etwas anders ist als dort, steht der Grund daneben.

#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "engines/grim/gfx_gx2.h"

#if defined(__WIIU__)

#include "common/config-manager.h"
#include "common/system.h"
#include "graphics/cursorman.h"
#include "graphics/surface.h"

#include "engines/grim/actor.h"
#include "engines/grim/bitmap.h"
#include "engines/grim/colormap.h"
#include "engines/grim/emi/modelemi.h"
#include "engines/grim/font.h"
#include "engines/grim/grim.h"
#include "engines/grim/material.h"
#include "engines/grim/model.h"
#include "engines/grim/primitives.h"
#include "engines/grim/set.h"
#include "engines/grim/sprite.h"
#include "engines/grim/textobject.h"
#include "engines/grim/remastered/overlay.h"
#include "engines/grim/gx2/gx2_shader.h"

#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <SDL.h>

namespace Grim {

using Gx2::Merkmal;
using Gx2::Programm;
using Gx2::Textur;

static uint32 jetztUs() { return (uint32)OSTicksToMicroseconds(OSGetSystemTime()); }

// Feinere Messung fuer Grim (11.12.2026): wo bleiben die Millisekunden?
static uint32 s_messMesh, s_messZ, s_zahlZ, s_messAnlegen, s_zahlAnlegen, s_messFigur, s_messText;
struct MessUhr {
	uint32 &summe;
	uint32 t0;
	MessUhr(uint32 &z, uint32 *zahl = nullptr) : summe(z), t0(jetztUs()) { if (zahl) (*zahl)++; }
	~MessUhr() { summe += jetztUs() - t0; }
};

template<class T>
static T nextHigher2(T k) {
	if (k == 0)
		return 1;
	--k;
	for (uint i = 1; i < sizeof(T) * 8; i <<= 1)
		k = k | k >> i;
	return k + 1;
}

static const float textured_quad[] = {
//	X   , Y   , S   , T
	0.0f, 0.0f, 0.0f, 0.0f,
	1.0f, 0.0f, 1.0f, 0.0f,
	1.0f, 1.0f, 1.0f, 1.0f,
	0.0f, 1.0f, 0.0f, 1.0f,
};

static void setzeMatrix(Programm *p, const char *name, const Math::Matrix4 &m) {
	// wie glUniformMatrix4fv(..., GL_FALSE, m.getData()): roh durchreichen
	p->wert(name, m.getData(), 16);
}

struct GX2TextUserData {
	float *daten;
	uint32 characters;
	Color color;
	Textur *texture;
	// TTF-Schrift (Remastered): je Zeile ein fertiges Bild und ein Viereck
	Textur **zeilen;
	float *zeilenEcken;
	int zahlZeilen;
};

// Grim-Mesh: alle Flaechen als Dreiecke (Lage 3, Textur 2, Normale 3)
struct GX2ModelUserData {
	float *daten;
	uint32 groesse;
};

struct GX2FontUserData {
	int size;
	Textur *texture;
};

struct GX2EMIModelUserData {
	float *verts;     // 3 je Ecke, je Bild neu (updateEMIModel)
	float *normals;   // 3 je Ecke, je Bild neu
	float *tex;       // 2 je Ecke
	float *colors;    // 4 je Ecke als Kommazahl: die Bytes der Farbe haetten
	                  // bei GX2 eine eigene Byteordnung, Kommazahlen kennen wir
	uint32 anzahl;
	uint32 benutzt;
};

struct GX2ShadowUserData {
	float *verts;
	uint16 *idx;
	uint32 numVerts;
	uint32 numTriangles;
};

struct GX2BitmapUserData {
	float *texc;
	uint32 groesse;
};

// Matrix-Helfer wie in gfx_opengl_shaders.cpp (dort ohne static, hier eigene)
static Math::Matrix4 gx2LookMatrix(const Math::Vector3d &pos, const Math::Vector3d &interest, const Math::Vector3d &up) {
	Math::Vector3d f = (interest - pos).getNormalized();
	Math::Vector3d u = up.getNormalized();
	Math::Vector3d s = Math::Vector3d::crossProduct(f, u).getNormalized();
	u = Math::Vector3d::crossProduct(s, f);

	Math::Matrix4 look;
	look(0, 0) = s.x();
	look(1, 0) = s.y();
	look(2, 0) = s.z();
	look(0, 1) = u.x();
	look(1, 1) = u.y();
	look(2, 1) = u.z();
	look(0, 2) = -f.x();
	look(1, 2) = -f.y();
	look(2, 2) = -f.z();
	look(3, 0) = -Math::Vector3d::dotProduct(s, pos);
	look(3, 1) = -Math::Vector3d::dotProduct(u, pos);
	look(3, 2) =  Math::Vector3d::dotProduct(f, pos);
	look.transpose();
	return look;
}

static Math::Matrix4 gx2RotationMatrix(const Math::Angle &angle, Math::Vector3d axis) {
	float c = angle.getCosine();
	float s = angle.getSine();
	axis.normalize();
	Math::Vector3d temp = (1.f - c) * axis;
	Math::Matrix4 rotate;
	rotate(0, 0) = c + temp.x() * axis.x();
	rotate(0, 1) = 0 + temp.x() * axis.y() + s * axis.z();
	rotate(0, 2) = 0 + temp.x() * axis.z() - s * axis.y();
	rotate(0, 3) = 0;
	rotate(1, 0) = 0 + temp.y() * axis.x() - s * axis.z();
	rotate(1, 1) = c + temp.y() * axis.y();
	rotate(1, 2) = 0 + temp.y() * axis.z() + s * axis.x();
	rotate(1, 3) = 0;
	rotate(2, 0) = 0 + temp.z() * axis.x() + s * axis.y();
	rotate(2, 1) = 0 + temp.z() * axis.y() - s * axis.x();
	rotate(2, 2) = c + temp.z() * axis.z();
	rotate(2, 3) = 0;
	rotate(3, 0) = 0;
	rotate(3, 1) = 0;
	rotate(3, 2) = 0;
	rotate(3, 3) = 1;
	return rotate;
}

static Math::Matrix4 gx2FrustumMatrix(double left, double right, double bottom, double top, double nclip, double fclip) {
	Math::Matrix4 proj;
	proj(0, 0) = (2.0f * nclip) / (right - left);
	proj(1, 1) = (2.0f * nclip) / (top - bottom);
	proj(2, 0) = (right + left) / (right - left);
	proj(2, 1) = (top + bottom) / (top - bottom);
	proj(2, 2) = -(fclip + nclip) / (fclip - nclip);
	proj(2, 3) = -1.0f;
	proj(3, 2) = -(2.0f * fclip * nclip) / (fclip - nclip);
	proj(3, 3) = 0.0f;
	return proj;
}

GfxBase *CreateGfxGX2() {
	return new GfxGX2();
}

GfxGX2::GfxGX2() : _g(Gx2::g_schicht) {
	type = Graphics::kRendererTypeDefault;
	_matrixStack.push(Math::Matrix4());
	_fov = -1.0;
	_nclip = -1;
	_fclip = -1;
	_selectedTexture = nullptr;
	_currentActor = nullptr;
	_emergTexture = nullptr;
	_smushTexture = nullptr;
	_smushWidth = _smushHeight = 0;
	_storedDisplay = nullptr;
	_maxLights = 8;
	_lights = new GX2Light[_maxLights];
	_lightsEnabled = false;
	_hasAmbientLight = false;
	_backgroundProgram = _smushProgram = _textProgram = _emergProgram = nullptr;
	_actorProgram = _actorLightsProgram = _spriteProgram = nullptr;
	_primitiveProgram = _shadowPlaneProgram = _dimPlaneProgram = _dimProgram = nullptr;
	_zBufTex = nullptr;
	_zPuffer = nullptr;
	_zGleich = true;
	_zDreckig = false;
	_zBufBreit = _zBufHoch = 0;
	_zKipp = 0.0f;
	_texturedQuad = nullptr;
	_quadEBO = nullptr;
	_messHolen = _messBilder = _messWarten = _messZeigen = _messFilm = 0;

	float div = 6.0f;
	_overworldProjMatrix = gx2FrustumMatrix(-1.f / div, 1.f / div, -0.75f / div, 0.75f / div, 1.0f / div, 3276.8f);
}

GfxGX2::~GfxGX2() {
	releaseMovieFrame();
	for (unsigned int i = 0; i < _numSpecialtyTextures; i++)
		destroyTexture(&_specialtyTextures[i]);
	delete[] _lights;
	_g.texturWeg(_emergTexture);
	_g.texturWeg(_storedDisplay);
	_storedSurface.free();
	_g.warten();
	delete _backgroundProgram;
	delete _smushProgram;
	delete _textProgram;
	delete _emergProgram;
	delete _actorProgram;
	delete _actorLightsProgram;
	delete _spriteProgram;
	delete _primitiveProgram;
	delete _shadowPlaneProgram;
	delete _dimPlaneProgram;
	delete _dimProgram;
	_g.texturWeg(_zBufTex);
	delete[] _zPuffer;
	_g.dauerWeg(_texturedQuad);
	_g.dauerWeg(_quadEBO);
	_g.beenden();
}

void GfxGX2::setupScreen(int screenW, int screenH) {
	_screenWidth = screenW;
	_screenHeight = screenH;
	_scaleW = _screenWidth / (float)_gameWidth;
	_scaleH = _screenHeight / (float)_gameHeight;

	CursorMan.showMouse(false);

	if (!_g.starten(screenW, screenH))
		error("GX2-Renderer laesst sich nicht starten");

	static const Merkmal ecken2[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		{ "texcoord", 0, 8, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
	};
	static const Merkmal nurLage2[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
	};
	static const Merkmal nurLage3[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
	};
	static const Merkmal figur[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "texcoord", 1, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		{ "color",    2, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32 },
	};
	static const Merkmal figurLicht[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "texcoord", 1, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		{ "color",    2, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32 },
		{ "normal",   3, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
	};
	static const Merkmal sprite[] = {
		{ "position", 0, 0,  GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "texcoord", 0, 12, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
	};
	_backgroundProgram = Programm::laden("hinter", gx2_hinter_gsh, ecken2, 2);
	_smushProgram = Programm::laden("smush", gx2_smush_gsh, ecken2, 2);
	_textProgram = Programm::laden("text", gx2_text_gsh, ecken2, 2);
	_emergProgram = Programm::laden("emerg", gx2_emerg_gsh, ecken2, 2);
	if (g_grim->getGameType() == GType_GRIM) {
		// Grim: Ecken als GrimVertex (Lage 3, Textur 2, Normale 3), die Farbe
		// je Ecke ist bei GL immer weiss und faellt weg. Sprites benutzen das
		// Figurenprogramm (Lage 3, Textur 2 in Schritten zu 20 Byte).
		static const Merkmal gFigur[] = {
			{ "position", 0, 0,  GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
			{ "texcoord", 0, 12, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		};
		static const Merkmal gFigurLicht[] = {
			{ "position", 0, 0,  GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
			{ "texcoord", 0, 12, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
			{ "normal",   0, 20, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		};
		_actorProgram = Programm::laden("gfigur", gx2_gfigur_gsh, gFigur, 2);
		_actorLightsProgram = Programm::laden("gfigurlicht", gx2_gfigurlicht_gsh, gFigurLicht, 3);
		_spriteProgram = Programm::laden("gsprite", gx2_gfigur_gsh, gFigur, 2);
		_dimProgram = Programm::laden("gdim", gx2_gdim_gsh, ecken2, 2);
	} else {
		_actorProgram = Programm::laden("actor", gx2_actor_gsh, figur, 3);
		_actorLightsProgram = Programm::laden("actorlicht", gx2_actorlicht_gsh, figurLicht, 4);
		_spriteProgram = Programm::laden("sprite", gx2_sprite_gsh, sprite, 2);
	}
	_primitiveProgram = Programm::laden("prim", gx2_prim_gsh, nurLage2, 1);
	_shadowPlaneProgram = Programm::laden("schatten", gx2_schatten_gsh, nurLage3, 1);
	_dimPlaneProgram = Programm::laden("dimplane", gx2_dimplane_gsh, nurLage2, 1);
	if (!_backgroundProgram || !_smushProgram || !_textProgram || !_emergProgram || !_actorProgram ||
	    !_actorLightsProgram || !_spriteProgram || !_primitiveProgram || !_shadowPlaneProgram || !_dimPlaneProgram)
		error("GX2-Renderer: Shader fehlen");

	_texturedQuad = (float *)_g.dauer(textured_quad, sizeof(textured_quad));
	uint16 idx[6 * 1000];
	uint16 start = 0;
	for (uint16 *p = idx; p < &idx[6 * 1000]; p += 6) {
		p[0] = p[3] = start++;
		p[1] = start++;
		p[2] = p[4] = start++;
		p[5] = start++;
	}
	_quadEBO = (uint16 *)_g.dauer(idx, sizeof(idx));

	_g.z.mischart = Gx2::kMischenNormal;
	if (g_grim->getGameType() == GType_MONKEY4) {
		// GL_LEQUAL, damit mehrere Flaechen auf denselben Ecken (erst
		// Farbkarte, dann Textur) nicht am Tiefentest scheitern
		_g.z.tiefeVergleich = GX2_COMPARE_FUNC_LEQUAL;
	}
	if (g_grim->getGameType() == GType_GRIM) {
		// wie setupZBuffer: Zweierpotenz, oben links das Spielbild 640x480.
		// Punktweise lesen statt GL_LINEAR: zwischen zwei Tiefen gemittelte
		// Bytes ergeben ohnehin keine sinnvolle Tiefe.
		_zBufBreit = nextHigher2(_gameWidth);
		_zBufHoch = nextHigher2(_gameHeight);
		_zPuffer = new uint8[_zBufBreit * _zBufHoch * 4];
		memset(_zPuffer, 0xff, _zBufBreit * _zBufHoch * 4);
		_zBufTex = _g.texturLinear(_zBufBreit, _zBufHoch, 4);
		_g.texturSchreiben(_zBufTex, _zPuffer, _zBufBreit, _zBufHoch, _zBufBreit * 4);
		zHochladen();
		_g.texturZ(_zBufTex);
		// Wie zaehlt gl_FragCoord.y auf dem Chip? Schalter zum Pruefen.
		_zKipp = (ConfMan.hasKey("gx2_zkipp") && ConfMan.getBool("gx2_zkipp")) ? 1.0f : 0.0f;
		Programm *figuren[] = { _actorProgram, _actorLightsProgram, _spriteProgram };
		for (int i = 0; i < 3; i++) {
			figuren[i]->wert2("texcropZBuf", _gameWidth / (float)_zBufBreit, _gameHeight / (float)_zBufHoch);
			figuren[i]->wert2("screenSize", (float)_screenWidth, (float)_screenHeight);
			figuren[i]->wert1("zKipp", _zKipp);
		}
	}

	_g.z.tiefeTest = false;
	_g.zustandGeaendert();
	OSReport("GX2: Renderer bereit (%dx%d)\n", screenW, screenH);
}

void GfxGX2::setupCameraFrustum(float fov, float nclip, float fclip) {
	if (_fov == fov && _nclip == nclip && _fclip == fclip)
		return;
	_fov = fov; _nclip = nclip; _fclip = fclip;
	float right = nclip * tan(fov / 2 * ((float)M_PI / 180));
	float top = right * 0.75;
	_projMatrix = gx2FrustumMatrix(-right, right, -top, top, nclip, fclip);
}

void GfxGX2::positionCamera(const Math::Vector3d &pos, const Math::Vector3d &interest, float roll) {
	Math::Matrix4 viewMatrix = gx2RotationMatrix(Math::Angle(roll), Math::Vector3d(0, 0, 1));
	Math::Vector3d up_vec(0, 0, 1);
	if (pos.x() == interest.x() && pos.y() == interest.y())
		up_vec = Math::Vector3d(0, 1, 0);
	Math::Matrix4 lookMatrix = gx2LookMatrix(pos, interest, up_vec);
	_viewMatrix = viewMatrix * lookMatrix;
	_viewMatrix.transpose();
}

void GfxGX2::positionCamera(const Math::Vector3d &pos, const Math::Matrix4 &rot) {
	Math::Matrix4 projMatrix = _projMatrix;
	projMatrix.transpose();

	_currentPos = pos;
	_currentRot = rot;

	Math::Matrix4 invertZ;
	invertZ(2, 2) = -1.0f;

	Math::Matrix4 viewMatrix = _currentRot;
	viewMatrix.transpose();

	Math::Matrix4 camPos;
	camPos(0, 3) = -_currentPos.x();
	camPos(1, 3) = -_currentPos.y();
	camPos(2, 3) = -_currentPos.z();

	_viewMatrix = invertZ * viewMatrix * camPos;
	_mvpMatrix = projMatrix * _viewMatrix;
	_viewMatrix.transpose();
}

Math::Matrix4 GfxGX2::getModelView() {
	if (g_grim->getGameType() == GType_MONKEY4) {
		Math::Matrix4 invertZ;
		invertZ(2, 2) = -1.0f;
		Math::Matrix4 viewMatrix = _currentRot;
		viewMatrix.transpose();
		Math::Matrix4 camPos;
		camPos(0, 3) = -_currentPos.x();
		camPos(1, 3) = -_currentPos.y();
		camPos(2, 3) = -_currentPos.z();
		return invertZ * viewMatrix * camPos;
	}
	return _mvpMatrix;
}

Math::Matrix4 GfxGX2::getProjection() {
	Math::Matrix4 proj = _projMatrix;
	proj.transpose();
	return proj;
}

void GfxGX2::clearScreen() {
	_g.loeschen(true, true, false);
}

void GfxGX2::clearDepthBuffer() {
	_g.loeschen(false, true, false);
}

// Das Bild direkt zeigen, ohne den Umweg ueber SDL (gx2_direkt, Standard an).
// Der Umweg kostete je Bild 34 ms: Chip warten, RGBA->565 auf der CPU, dann im
// Backend drei Kopien zu je 600 KB und SDL_UpdateTexture. Direkt kopiert der
// Chip seinen Farbpuffer selbst in die Bildschirmpuffer, wie SDL es beim
// Present tut. Fuer das ScummVM-Menue (Pause) geht das Bild einmal den alten
// Weg, damit dessen Hintergrund stimmt (gx2BildNachSdl aus pauseEngineIntern).
static bool direkt() {
	return !ConfMan.hasKey("gx2_direkt") || ConfMan.getBool("gx2_direkt");
}

void gx2BildNachSdl(GfxBase *gfx) {
	if (gfx && !strcmp(gfx->getVideoDeviceName(), "GX2 Renderer") && direkt())
		static_cast<GfxGX2 *>(gfx)->bildUeberSdl();
}

void GfxGX2::bildUeberSdl() {
	bildZeigen(false);
}

void GfxGX2::flipBuffer(bool opportunistic) {
	if (!opportunistic) {
		if (_zGleich && _zJetzt.size() != _zLetzt.size()) {
			// weniger Tiefenbilder als zuvor: Folge wie GL neu auftragen
			for (uint i = 0; i < _zJetzt.size(); i++)
				zSchreiben(_zJetzt[i]);
		}
		_zLetzt = _zJetzt;
		_zJetzt.clear();
		_zGleich = true;
	}
	if (opportunistic && direkt() && !tastaturOffen()) {
		// SDL hat nichts Neues zu zeigen; sein updateScreen wuerde nur ein
		// altes Bild ueber unseres legen.
		return;
	}
	if (opportunistic) {
		// Wie TinyGL: nur Zeiger und Menue auffrischen, das Bild bleibt
		g_system->updateScreen();
		_g.loslassen();
		return;
	}
	bildZeigen(direkt() && !tastaturOffen());
}

// Die Bildschirmtastatur der Wii U (Taste -, "Display keyboard") zeichnet SDL
// nur in seinem eigenen Present. Am direkten Weg vorbei blieb sie unsichtbar,
// fing aber alle Eingaben ab - das Spiel schien zu haengen (12.12.2026).
// Solange sie offen ist, geht das Bild deshalb ueber SDL.
bool GfxGX2::tastaturOffen() {
	SDL_Window *w = SDL_GetWindowFromID(1);
	return w && SDL_IsScreenKeyboardShown(w);
}

void GfxGX2::bildZeigen(bool ohneSdl) {
	if (!_g.vorne()) {
		// im Hintergrund nichts an den Chip, auch nicht ueber SDL
		_g.loslassen();
		return;
	}
	if (ohneSdl) {
		uint32 t0 = jetztUs();
		SDL_Window *w = SDL_GetWindowFromID(1);
		uint32 flags = w ? SDL_GetWindowFlags(w) : 0;
		_g.zeigen(!(flags & SDL_WINDOW_WIIU_GAMEPAD_ONLY), !(flags & SDL_WINDOW_WIIU_TV_ONLY));
		_messWarten += jetztUs() - t0;
		if (++_messBilder == 90) {
			OSReport("GX2BILD direkt: zeigen+warten %.2f ms je Bild, Film %.2f ms, %u Zeichnungen je Bild\n",
			         _messWarten / 1000.0 / _messBilder, _messFilm / 1000.0 / _messBilder,
			         (unsigned)(_g._zeichnungen / _messBilder));
			OSReport("GX2TEIL je Bild: Meshes %.2f ms, Figurstart %.2f ms, Text %.2f ms, Tiefenbild %.2f ms (%u mal), anlegen %.2f ms (%u mal)\n",
			         s_messMesh / 1000.0 / _messBilder, s_messFigur / 1000.0 / _messBilder, s_messText / 1000.0 / _messBilder,
			         s_messZ / 1000.0 / _messBilder, (unsigned)s_zahlZ,
			         s_messAnlegen / 1000.0 / _messBilder, (unsigned)s_zahlAnlegen);
			s_messMesh = s_messZ = s_zahlZ = s_messAnlegen = s_zahlAnlegen = s_messFigur = s_messText = 0;
			_messHolen = _messBilder = _messWarten = _messZeigen = _messFilm = 0;
			_g._zeichnungen = 0;
		}
		return;
	}
	uint32 t0 = jetztUs();
	uint32 pitch = 0;
	const uint8 *bild = _g.bildHolen(pitch);
	uint32 t1 = jetztUs();
	_messWarten += t1 - t0;
	Graphics::Surface *s = bild ? g_system->lockScreen() : nullptr;
	if (s) {
		int b = MIN<int>(s->w, _screenWidth), h = MIN<int>(s->h, _screenHeight);
		const Graphics::PixelFormat &f = s->format;
		if (f.bytesPerPixel == 2 && f.rShift == 11 && f.gShift == 5 && f.bShift == 0 && f.rLoss == 3 && f.gLoss == 2) {
			// RGB565 - der Normalfall des Wii-U-Backends
			for (int y = 0; y < h; y++) {
				const uint32 *q = (const uint32 *)(bild + (size_t)y * pitch * 4);
				uint16 *z = (uint16 *)s->getBasePtr(0, y);
				for (int x = 0; x < b; x++) {
					uint32 p = q[x];  // 0xRRGGBBAA (Bytes R,G,B,A, grosse Endianness)
					z[x] = (uint16)(((p >> 16) & 0xF800) | ((p >> 13) & 0x07E0) | ((p >> 11) & 0x001F));
				}
			}
		} else {
			for (int y = 0; y < h; y++) {
				const uint8 *q = bild + (size_t)y * pitch * 4;
				for (int x = 0; x < b; x++, q += 4) {
					uint32 c = f.RGBToColor(q[0], q[1], q[2]);
					if (f.bytesPerPixel == 2)
						*(uint16 *)s->getBasePtr(x, y) = (uint16)c;
					else if (f.bytesPerPixel == 4)
						*(uint32 *)s->getBasePtr(x, y) = c;
				}
			}
		}
		g_system->unlockScreen();
	}
	uint32 t2 = jetztUs();
	_messHolen += t2 - t1;
	g_system->updateScreen();
	_messZeigen += jetztUs() - t2;
	_g.loslassen();
	if (++_messBilder == 90) {
		OSReport("GX2BILD warten %.2f, umrechnen %.2f, updateScreen %.2f, Film %.2f ms je Bild, %u Zeichnungen je Bild\n",
		         _messWarten / 1000.0 / _messBilder, _messHolen / 1000.0 / _messBilder,
		         _messZeigen / 1000.0 / _messBilder, _messFilm / 1000.0 / _messBilder,
		         (unsigned)(_g._zeichnungen / _messBilder));
		_messHolen = _messBilder = _messWarten = _messZeigen = _messFilm = 0;
		_g._zeichnungen = 0;
	}
}

void GfxGX2::getScreenBoundingBox(const Mesh *model, int *x1, int *y1, int *x2, int *y2) {
	if (_currentShadowArray) {
		*x1 = *y1 = *x2 = *y2 = -1;
		return;
	}

	Math::Matrix4 modelMatrix = _currentActor->getFinalMatrix();
	Math::Matrix4 mvpMatrix = _mvpMatrix * modelMatrix;

	double top = 1000;
	double right = -1000;
	double left = 1000;
	double bottom = -1000;

	for (int i = 0; i < model->_numFaces; i++) {
		for (int j = 0; j < model->_faces[i].getNumVertices(); j++) {
			const float *pVertices = model->_vertices + 3 * model->_faces[i].getVertex(j);
			Math::Vector4d v = Math::Vector4d(pVertices[0], pVertices[1], pVertices[2], 1.0f);
			v = mvpMatrix * v;
			v /= v.w();

			double winX = (1 + v.x()) / 2.0f * _gameWidth;
			double winY = (1 + v.y()) / 2.0f * _gameHeight;

			if (winX > right)
				right = winX;
			if (winX < left)
				left = winX;
			if (winY < top)
				top = winY;
			if (winY > bottom)
				bottom = winY;
		}
	}

	double t = bottom;
	bottom = _gameHeight - top;
	top = _gameHeight - t;

	if (left < 0)
		left = 0;
	if (right >= _gameWidth)
		right = _gameWidth - 1;
	if (top < 0)
		top = 0;
	if (bottom >= _gameHeight)
		bottom = _gameHeight - 1;

	if (top >= _gameHeight || left >= _gameWidth || bottom < 0 || right < 0) {
		*x1 = *y1 = *x2 = *y2 = -1;
		return;
	}

	*x1 = (int)left;
	*y1 = (int)(_gameHeight - bottom);
	*x2 = (int)right;
	*y2 = (int)(_gameHeight - top);
}

void GfxGX2::getScreenBoundingBox(const EMIModel *model, int *x1, int *y1, int *x2, int *y2) {
	if (_currentShadowArray) {
		*x1 = *y1 = *x2 = *y2 = -1;
		return;
	}

	Math::Matrix4 modelMatrix = _currentActor->getFinalMatrix();
	Math::Matrix4 mvpMatrix = _mvpMatrix * modelMatrix;

	double top = 1000;
	double right = -1000;
	double left = 1000;
	double bottom = -1000;

	for (uint i = 0; i < model->_numFaces; i++) {
		uint16 *indices = (uint16 *)model->_faces[i]._indexes;
		for (uint j = 0; j < model->_faces[i]._faceLength * 3; j++) {
			uint16 index = indices[j];
			const Math::Vector3d &dv = model->_drawVertices[index];
			Math::Vector4d v = Math::Vector4d(dv.x(), dv.y(), dv.z(), 1.0f);
			v = mvpMatrix * v;
			v /= v.w();
			double winX = (1 + v.x()) / 2.0f * _gameWidth;
			double winY = (1 + v.y()) / 2.0f * _gameHeight;
			if (winX > right)
				right = winX;
			if (winX < left)
				left = winX;
			if (winY < top)
				top = winY;
			if (winY > bottom)
				bottom = winY;
		}
	}

	double t = bottom;
	bottom = _gameHeight - top;
	top = _gameHeight - t;

	if (left < 0)
		left = 0;
	if (right >= _gameWidth)
		right = _gameWidth - 1;
	if (top < 0)
		top = 0;
	if (bottom >= _gameHeight)
		bottom = _gameHeight - 1;

	if (top >= _gameHeight || left >= _gameWidth || bottom < 0 || right < 0) {
		*x1 = *y1 = *x2 = *y2 = -1;
		return;
	}

	*x1 = (int)left;
	*y1 = (int)(_gameHeight - bottom);
	*x2 = (int)right;
	*y2 = (int)(_gameHeight - top);
}

void GfxGX2::getActorScreenBBox(const Actor *actor, Common::Point &p1, Common::Point &p2) {
	Math::Vector3d bboxPos, bboxSize;
	actor->getBBoxInfo(bboxPos, bboxSize);

	Math::Matrix4 m = actor->getFinalMatrix();
	bboxPos = bboxPos + actor->getWorldPos();

	Math::Matrix4 modelView = _currentRot;
	Math::Matrix4 zScale;
	zScale.setValue(2, 2, -1.0);
	modelView = modelView * zScale;
	modelView.transpose();
	modelView.translate(-_currentPos);
	modelView.transpose();

	p1.x = 1000;
	p1.y = 1000;
	p2.x = -1000;
	p2.y = -1000;

	Math::Vector3d p, projected;
	for (int x = 0; x < 2; x++) {
		for (int y = 0; y < 2; y++) {
			for (int z = 0; z < 2; z++) {
				Math::Vector3d added(bboxSize.x() * 0.5f * (x * 2 - 1), bboxSize.y() * 0.5f * (y * 2 - 1), bboxSize.z() * 0.5f * (z * 2 - 1));
				m.transform(&added, false);
				p = bboxPos + added;

				Math::Vector4d v = Math::Vector4d(p.x(), p.y(), p.z(), 1.0f);
				v = _projMatrix.transform(modelView.transform(v));
				if (v.w() == 0.0)
					return;
				v /= v.w();

				double winX = (1 + v.x()) / 2.0f * _gameWidth;
				double winY = (1 + v.y()) / 2.0f * _gameHeight;

				if (winX < p1.x)
					p1.x = winX;
				if (winY < p1.y)
					p1.y = winY;
				if (winX > p2.x)
					p2.x = winX;
				if (winY > p2.y)
					p2.y = winY;
			}
		}
	}

	int16 tmp = p1.y;
	p1.y = 480 - p2.y;
	p2.y = 480 - tmp;
}

void GfxGX2::startActorDraw(const Actor *actor) {
	MessUhr messUhr(s_messFigur);
	_currentActor = actor;
	_g.z.tiefeTest = true;

	Math::Matrix4 viewMatrix = _viewMatrix;
	viewMatrix.transpose();

	Programm *shaders[] = { _spriteProgram, _actorProgram, _actorLightsProgram };

	if (g_grim->getGameType() == GType_MONKEY4) {
		_g.z.kehren = true;
		_g.z.vorneCW = true;

		if (actor->isInOverworld())
			viewMatrix = Math::Matrix4();

		const Math::Matrix4 &viewRot = _currentRot;
		Math::Matrix4 modelMatrix = actor->getFinalMatrix();

		Math::Matrix4 normalMatrix = viewMatrix * modelMatrix;
		normalMatrix.invertAffineOrthonormal();
		modelMatrix.transpose();

		for (int i = 0; i < 3; i++) {
			setzeMatrix(shaders[i], "modelMatrix", modelMatrix);
			if (actor->isInOverworld()) {
				setzeMatrix(shaders[i], "viewMatrix", viewMatrix);
				setzeMatrix(shaders[i], "projMatrix", _overworldProjMatrix);
				shaders[i]->wert3("cameraPos", 0.0f, 0.0f, 0.0f);
			} else {
				setzeMatrix(shaders[i], "viewMatrix", viewRot);
				setzeMatrix(shaders[i], "projMatrix", _projMatrix);
				shaders[i]->wert3("cameraPos", _currentPos.x(), _currentPos.y(), _currentPos.z());
			}
			setzeMatrix(shaders[i], "normalMatrix", normalMatrix);
			shaders[i]->wert1("useVertexAlpha", 0.0f);
			shaders[i]->wert4("uniformColor", 1.0f, 1.0f, 1.0f, actor->getEffectiveAlpha());
			shaders[i]->wert1("alphaRef", 0.0f);
			shaders[i]->wert1("meshAlpha", 1.0f);
		}
	} else {
		const Math::Vector3d &pos = actor->getWorldPos();
		const Math::Quaternion &quat = actor->getRotationQuat();
		Math::Matrix4 modelMatrix = quat.toMatrix();
		bool hasZBuffer = g_grim->getCurrSet()->getCurrSetup()->_bkgndZBm;
		Math::Matrix4 extraMatrix;
		_matrixStack.top() = extraMatrix;

		modelMatrix.transpose();
		modelMatrix.setPosition(pos);
		modelMatrix.transpose();

		for (int i = 0; i < 3; i++) {
			setzeMatrix(shaders[i], "modelMatrix", modelMatrix);
			setzeMatrix(shaders[i], "viewMatrix", _viewMatrix);
			setzeMatrix(shaders[i], "projMatrix", _projMatrix);
			setzeMatrix(shaders[i], "extraMatrix", extraMatrix);
			shaders[i]->wert1("hasZBuffer", hasZBuffer ? 1.0f : 0.0f);
			shaders[i]->wert1("alphaRef", 0.5f);
		}
		zHochladen();
		_g.texturZ(_zBufTex);
	}

	if (_currentShadowArray) {
		const Sector *shadowSector = _currentShadowArray->planeList.front().sector;
		Math::Vector3d color;
		if (g_grim->getGameType() == GType_GRIM)
			color = Math::Vector3d(_shadowColorR, _shadowColorG, _shadowColorB) / 255.f;
		else
			color = Math::Vector3d(_currentShadowArray->color.getRed(), _currentShadowArray->color.getGreen(), _currentShadowArray->color.getBlue()) / 255.f;
		Math::Vector3d normal = shadowSector->getNormal();
		if (!_currentShadowArray->dontNegate)
			normal = -normal;
		const Math::Vector3d &licht = _currentShadowArray->pos;
		const Math::Vector3d &punkt = shadowSector->getVertices()[0];

		for (int i = 0; i < 3; i++) {
			shaders[i]->wert1("shadowActive", 1.0f);
			shaders[i]->wert3("shadowColor", color.x(), color.y(), color.z());
			shaders[i]->wert3("shadowLight", licht.x(), licht.y(), licht.z());
			shaders[i]->wert3("shadowPoint", punkt.x(), punkt.y(), punkt.z());
			shaders[i]->wert3("shadowNormal", normal.x(), normal.y(), normal.z());
		}

		_g.z.tiefeSchreiben = false;
		_g.z.mischen = false;
		// GfxOpenGLS schaltet hier GL_POLYGON_OFFSET_FILL ein, setzt aber nie
		// glPolygonOffset - es bleibt bei 0, also ohne Wirkung.
	} else {
		for (int i = 0; i < 3; i++)
			shaders[i]->wert1("shadowActive", 0.0f);
	}
	_g.zustandGeaendert();

	_actorLightsProgram->wert1("hasAmbient", _hasAmbientLight ? 1.0f : 0.0f);
	if (_lightsEnabled) {
		float daten[4][8 * 4];
		for (int i = 0; i < _maxLights; ++i) {
			const GX2Light &l = _lights[i];

			Math::Vector4d tmp = viewMatrix * l._position;
			daten[0][4 * i + 0] = tmp.x();
			daten[0][4 * i + 1] = tmp.y();
			daten[0][4 * i + 2] = tmp.z();
			daten[0][4 * i + 3] = tmp.w();

			Math::Vector4d direction = l._direction;
			direction.w() = 0.0;
			viewMatrix.transformVector(&direction);
			direction.w() = l._direction.w();
			daten[1][4 * i + 0] = direction.x();
			daten[1][4 * i + 1] = direction.y();
			daten[1][4 * i + 2] = direction.z();
			daten[1][4 * i + 3] = direction.w();

			daten[2][4 * i + 0] = l._color.x();
			daten[2][4 * i + 1] = l._color.y();
			daten[2][4 * i + 2] = l._color.z();
			daten[2][4 * i + 3] = l._color.w();

			daten[3][4 * i + 0] = l._params.x();
			daten[3][4 * i + 1] = l._params.y();
			daten[3][4 * i + 2] = l._params.z();
			daten[3][4 * i + 3] = l._params.w();
		}
		_actorLightsProgram->feld4("lightsPosition", daten[0], _maxLights);
		_actorLightsProgram->feld4("lightsDirection", daten[1], _maxLights);
		_actorLightsProgram->feld4("lightsColor", daten[2], _maxLights);
		_actorLightsProgram->feld4("lightsParams", daten[3], _maxLights);
	}
}

void GfxGX2::finishActorDraw() {
	_currentActor = nullptr;
	if (g_grim->getGameType() == GType_MONKEY4) {
		_g.z.kehren = false;
		_g.zustandGeaendert();
	}
}

void GfxGX2::setShadow(Shadow *shadow) {
	_currentShadowArray = shadow;
}

void GfxGX2::drawShadowPlanes() {
	_g.z.farbeSchreiben = false;
	_g.z.tiefeSchreiben = false;
	_g.loeschen(false, false, true, 0xff);

	_g.z.stencilTest = true;
	_g.z.stencilVergleich = GX2_COMPARE_FUNC_ALWAYS;
	_g.z.stencilRef = 1;
	_g.z.stencilBestanden = GX2_STENCIL_FUNCTION_REPLACE;
	_g.zustandGeaendert();

	if (!_currentShadowArray->userData) {
		uint32 numVertices = 0;
		uint32 numTriangles = 0;
		for (SectorListType::iterator i = _currentShadowArray->planeList.begin(); i != _currentShadowArray->planeList.end(); ++i) {
			numVertices += i->sector->getNumVertices();
			numTriangles += i->sector->getNumVertices() - 2;
		}

		float *vertBuf = new float[3 * numVertices];
		uint16 *idxBuf = new uint16[3 * numTriangles];
		float *vert = vertBuf;
		uint16 *idx = idxBuf;

		for (SectorListType::iterator i = _currentShadowArray->planeList.begin(); i != _currentShadowArray->planeList.end(); ++i) {
			Sector *shadowSector = i->sector;
			memcpy(vert, shadowSector->getVertices(), 3 * shadowSector->getNumVertices() * sizeof(float));
			uint16 first = (vert - vertBuf) / 3;
			for (uint16 j = 2; j < shadowSector->getNumVertices(); ++j) {
				*idx++ = first;
				*idx++ = first + j - 1;
				*idx++ = first + j;
			}
			vert += 3 * shadowSector->getNumVertices();
		}

		GX2ShadowUserData *sud = new GX2ShadowUserData;
		_currentShadowArray->userData = sud;
		sud->numVerts = numVertices;
		sud->numTriangles = numTriangles;
		sud->verts = (float *)_g.dauer(vertBuf, 3 * numVertices * sizeof(float));
		sud->idx = (uint16 *)_g.dauer(idxBuf, 3 * numTriangles * sizeof(uint16));
		delete[] vertBuf;
		delete[] idxBuf;
	}

	const GX2ShadowUserData *sud = (GX2ShadowUserData *)_currentShadowArray->userData;
	setzeMatrix(_shadowPlaneProgram, "projMatrix", _projMatrix);
	setzeMatrix(_shadowPlaneProgram, "viewMatrix", _viewMatrix);
	_g.programm(_shadowPlaneProgram);
	_g.puffer(0, sud->verts, sud->numVerts * 12, 12);
	_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 3 * sud->numTriangles, sud->idx);

	_g.z.farbeSchreiben = true;
	_g.z.stencilVergleich = GX2_COMPARE_FUNC_EQUAL;
	_g.z.stencilBestanden = GX2_STENCIL_FUNCTION_KEEP;
	_g.zustandGeaendert();
}

void GfxGX2::setShadowMode() {
	GfxBase::setShadowMode();
}

void GfxGX2::clearShadowMode() {
	GfxBase::clearShadowMode();
	_g.z.stencilTest = false;
	_g.z.tiefeSchreiben = true;
	_g.zustandGeaendert();
}

void GfxGX2::setShadowColor(byte r, byte g, byte b) {
	_shadowColorR = r;
	_shadowColorG = g;
	_shadowColorB = b;
}

void GfxGX2::getShadowColor(byte *r, byte *g, byte *b) {
	*r = _shadowColorR;
	*g = _shadowColorG;
	*b = _shadowColorB;
}

void GfxGX2::destroyShadow(Shadow *shadow) {
	GX2ShadowUserData *sud = static_cast<GX2ShadowUserData *>(shadow->userData);
	if (sud) {
		_g.dauerWeg(sud->verts);
		_g.dauerWeg(sud->idx);
		delete sud;
	}
	shadow->userData = nullptr;
}

void GfxGX2::translateViewpointStart() {
	_matrixStack.push(_matrixStack.top());
}

void GfxGX2::translateViewpoint(const Math::Vector3d &vec) {
	Math::Matrix4 temp;
	temp.setPosition(vec);
	temp.transpose();
	_matrixStack.top() = temp * _matrixStack.top();
}

void GfxGX2::rotateViewpoint(const Math::Angle &angle, const Math::Vector3d &axis_) {
	Math::Matrix4 temp = gx2RotationMatrix(angle, axis_) * _matrixStack.top();
	_matrixStack.top() = temp;
}

void GfxGX2::rotateViewpoint(const Math::Matrix4 &rot) {
	Math::Matrix4 temp = rot * _matrixStack.top();
	_matrixStack.top() = temp;
}

void GfxGX2::translateViewpointFinish() {
	_matrixStack.pop();
}

void GfxGX2::updateEMIModel(const EMIModel *model) {
	GX2EMIModelUserData *mud = (GX2EMIModelUserData *)model->_userData;
	if (!mud)
		return;
	// Wurde das Modell in diesem Bild schon gezeichnet, liest der Chip die
	// alten Ecken vielleicht noch: dann erst warten (GL tut das im Treiber).
	_g.freigeben(mud->benutzt);
	memcpy(mud->verts, model->_drawVertices, mud->anzahl * 3 * sizeof(float));
	memcpy(mud->normals, model->_drawNormals, mud->anzahl * 3 * sizeof(float));
	_g.geschrieben(mud->verts, mud->anzahl * 3 * sizeof(float));
	_g.geschrieben(mud->normals, mud->anzahl * 3 * sizeof(float));
}

void GfxGX2::drawEMIModelFace(const EMIModel *model, const EMIMeshFace *face) {
	if (face->_flags & EMIMeshFace::kAlphaBlend || face->_flags & EMIMeshFace::kUnknownBlend) {
		_g.z.mischen = true;
		_g.zustandGeaendert();
	}
	GX2EMIModelUserData *mud = (GX2EMIModelUserData *)model->_userData;
	if (!mud || !face->_indicesEBO)
		return;
	Programm *actorShader;
	if ((face->_flags & EMIMeshFace::kNoLighting || isShadowModeActive()) ? false : _lightsEnabled)
		actorShader = _actorLightsProgram;
	else
		actorShader = _actorProgram;
	bool textured = face->_hasTexture && !_currentShadowArray;
	actorShader->wert1("textured", textured ? 1.0f : 0.0f);
	actorShader->wert1("useVertexAlpha", (_selectedTexture && _selectedTexture->_hasAlpha) ? 1.0f : 0.0f);
	actorShader->wert1("meshAlpha", (model->_meshAlphaMode == Actor::AlphaReplace) ? model->_meshAlpha : 1.0f);

	_g.programm(actorShader);
	_g.puffer(0, mud->verts, mud->anzahl * 12, 12);
	_g.puffer(1, mud->tex, mud->anzahl * 8, 8);
	_g.puffer(2, mud->colors, mud->anzahl * 16, 16);
	_g.puffer(3, mud->normals, mud->anzahl * 12, 12);
	_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 3 * face->_faceLength, (const uint16 *)(uintptr)face->_indicesEBO);
	mud->benutzt = _g.wartezaehler();
}

void GfxGX2::drawDimPlane() {
	if (_dimLevel == 0.0f)
		return;

	_g.z.tiefeTest = false;
	_g.z.tiefeSchreiben = false;
	_g.z.mischen = true;
	_g.z.mischart = Gx2::kMischenNormal;
	_g.zustandGeaendert();

	_dimPlaneProgram->wert1("dim", _dimLevel);
	_g.programm(_dimPlaneProgram);
	_g.puffer(0, _texturedQuad, sizeof(textured_quad), 16);
	_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);

	_g.z.tiefeTest = true;
	_g.z.tiefeSchreiben = true;
	_g.zustandGeaendert();
}

void GfxGX2::drawSprite(const Sprite *sprite) {
	if (g_grim->getGameType() == GType_MONKEY4)
		_g.z.tiefeSchreiben = true;
	else
		_g.z.tiefeSchreiben = false;

	_g.z.mischart = (sprite->_flags1 & Sprite::BlendAdditive) ? Gx2::kMischenAddiert : Gx2::kMischenNormal;
	_g.z.tiefeTest = (sprite->_flags2 & Sprite::DepthTest) || _currentActor->isInOverworld();
	_g.zustandGeaendert();

	Math::Matrix4 rotateMatrix;
	rotateMatrix.buildAroundZ(_currentActor->getYaw());

	Math::Matrix4 extraMatrix;
	extraMatrix.setPosition(sprite->_pos);
	extraMatrix(0, 0) = sprite->_width;
	extraMatrix(1, 1) = sprite->_height;

	extraMatrix = rotateMatrix * extraMatrix;
	extraMatrix.transpose();
	setzeMatrix(_spriteProgram, "extraMatrix", extraMatrix);
	_spriteProgram->wert1("textured", 1.0f);
	if (g_grim->getGameType() == GType_GRIM)
		_spriteProgram->wert1("alphaRef", 0.5f);
	else if (sprite->_flags2 & Sprite::AlphaTest)
		_spriteProgram->wert1("alphaRef", 0.1f);
	else
		_spriteProgram->wert1("alphaRef", 0.0f);

	_spriteProgram->wert4("spriteColor", sprite->_red[0] / 255.0f, sprite->_green[0] / 255.0f,
	                      sprite->_blue[0] / 255.0f, sprite->_alpha[0] / 255.0f);
	if (g_grim->getGameType() == GType_GRIM) {
		// grim_actor rechnet Texcoord = (0,1) + tc / texScale; GL laesst hier den
		// Wert des letzten Meshes stehen. (1,1) trifft bei wiederholender
		// Textur genau die Sprite-Koordinaten.
		_spriteProgram->wert2("texScale", 1.0f, 1.0f);
		zHochladen();
		_g.texturZ(_zBufTex);
	}

	float sprite_textured_quad[] = {
	//	 X   ,  Y   , Z   , S   , T
		-0.5f, +0.5f, 0.0f, sprite->_texCoordX[0], sprite->_texCoordY[0],
		+0.5f, +0.5f, 0.0f, sprite->_texCoordX[1], sprite->_texCoordY[1],
		+0.5f, -0.5f, 0.0f, sprite->_texCoordX[2], sprite->_texCoordY[2],
		-0.5f, -0.5f, 0.0f, sprite->_texCoordX[3], sprite->_texCoordY[3],
	};
	void *ecken = _g.ring(sprite_textured_quad, sizeof(sprite_textured_quad));
	if (ecken) {
		_g.programm(_spriteProgram);
		_g.puffer(0, ecken, sizeof(sprite_textured_quad), 20);
		_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
	}

	_g.z.tiefeTest = true;
	_g.z.tiefeSchreiben = true;
	_g.z.mischart = Gx2::kMischenNormal;
	_g.zustandGeaendert();
}

void GfxGX2::setupLight(Grim::Light *light, int lightId) {
	_lightsEnabled = true;

	if (lightId >= _maxLights)
		return;

	if (lightId == 0) {
		_hasAmbientLight = false;
		for (int id = 0; id < _maxLights; ++id)
			_lights[id]._color.w() = 0.0;
	}

	Math::Vector4d &lightColor  = _lights[lightId]._color;
	Math::Vector4d &lightPos    = _lights[lightId]._position;
	Math::Vector4d &lightDir    = _lights[lightId]._direction;
	Math::Vector4d &lightParams = _lights[lightId]._params;

	lightColor.x() = (float)light->_color.getRed();
	lightColor.y() = (float)light->_color.getGreen();
	lightColor.z() = (float)light->_color.getBlue();
	lightColor.w() = light->_scaledintensity;

	if (light->_type == Grim::Light::Omni) {
		lightPos = Math::Vector4d(light->_pos.x(), light->_pos.y(), light->_pos.z(), 1.0f);
		lightDir = Math::Vector4d(0.0f, 0.0f, 0.0f, -1.0f);
		lightParams = Math::Vector4d(light->_falloffNear, light->_falloffFar, 0.0f, 0.0f);
	} else if (light->_type == Grim::Light::Direct) {
		lightPos = Math::Vector4d(-light->_dir.x(), -light->_dir.y(), -light->_dir.z(), 0.0f);
		lightDir = Math::Vector4d(0.0f, 0.0f, 0.0f, -1.0f);
	} else if (light->_type == Grim::Light::Spot) {
		lightPos = Math::Vector4d(light->_pos.x(), light->_pos.y(), light->_pos.z(), 1.0f);
		lightDir = Math::Vector4d(light->_dir.x(), light->_dir.y(), light->_dir.z(), 1.0f);
		lightParams = Math::Vector4d(light->_falloffNear, light->_falloffFar, light->_cospenumbraangle, light->_cosumbraangle);
	} else if (light->_type == Grim::Light::Ambient) {
		lightPos = Math::Vector4d(0.0f, 0.0f, 0.0f, -1.0f);
		lightDir = Math::Vector4d(0.0f, 0.0f, 0.0f, -1.0f);
		_hasAmbientLight = true;
	}
}

void GfxGX2::turnOffLight(int lightId) {
	if (lightId >= _maxLights)
		return;
	_lights[lightId]._color = Math::Vector4d(0.0f, 0.0f, 0.0f, 0.0f);
	_lights[lightId]._position = Math::Vector4d(0.0f, 0.0f, 0.0f, 0.0f);
	_lights[lightId]._direction = Math::Vector4d(0.0f, 0.0f, 0.0f, 0.0f);
}

void GfxGX2::createTexture(Texture *texture, const uint8 *data, const CMap *cmap, bool clamp) {
	MessUhr messUhr(s_messAnlegen, &s_zahlAnlegen);
	// Grim hat keine 24-Bit-Texturen bei GX2: alles als RGBA
	int n = texture->_width * texture->_height;
	uint8 *rgba = new uint8[MAX(n, 1) * 4];
	if (cmap != nullptr) {
		uint8 *p = rgba;
		for (int i = 0; i < n; i++, p += 4) {
			uint8 col = data[i];
			if (col == 0) {
				p[0] = p[1] = p[2] = 0;
				p[3] = texture->_hasAlpha ? 0 : 0xff;
			} else {
				memcpy(p, cmap->_colors + 3 * col, 3);
				p[3] = 0xff;
			}
		}
	} else if (texture->_bpp == 4) {
		memcpy(rgba, data, n * 4);
	} else {
		const uint8 *q = data;
		uint8 *p = rgba;
		for (int i = 0; i < n; i++, p += 4, q += 3) {
			p[0] = q[0];
			p[1] = q[1];
			p[2] = q[2];
			p[3] = 0xff;
		}
	}
	// "Remove darkened lines in EMI intro": dort Rand festhalten statt wiederholen
	bool wiederholen = !(g_grim->getGameType() == GType_MONKEY4 && clamp);
	texture->_texture = _g.texturRGBA(rgba, texture->_width, texture->_height, wiederholen, true);
	delete[] rgba;
}

void GfxGX2::selectTexture(const Texture *texture) {
	_g.textur((const Textur *)texture->_texture);
	if (texture->_hasAlpha && g_grim->getGameType() == GType_MONKEY4) {
		_g.z.mischen = true;
		_g.zustandGeaendert();
	}
	_selectedTexture = const_cast<Texture *>(texture);
}

void GfxGX2::destroyTexture(Texture *texture) {
	if (texture->_texture) {
		_g.texturWeg((Textur *)texture->_texture);
		texture->_texture = nullptr;
	}
}

void GfxGX2::createBitmap(BitmapData *bitmap) {
	MessUhr messUhr(s_messAnlegen, &s_zahlAnlegen);
	if (bitmap->_format != 1) {
		// Z-Puffer-Bilder (nur Grim): wie bei GL umrechnen, aber nicht zeichnen
		for (int pic = 0; pic < bitmap->_numImages; pic++) {
			uint16 *zbufPtr = reinterpret_cast<uint16 *>(const_cast<void *>(bitmap->getImageData(pic).getPixels()));
			for (int i = 0; i < (bitmap->_width * bitmap->_height); i++) {
				uint16 val = zbufPtr[i];
				if (val == 0xf81f)
					val = 0;
				zbufPtr[i] = TO_LE_16(0xffff - ((uint32)val) * 0x10000 / 100 / (0x10000 - val));
			}
		}
	}

	bitmap->_hasTransparency = false;
	if (bitmap->_format == 1) {
		bitmap->_numTex = 1;
		Textur **textures = new Textur *[bitmap->_numTex * bitmap->_numImages];
		bitmap->_texIds = textures;

		const Graphics::PixelFormat format_16bpp(2, 5, 6, 5, 0, 11, 5, 0, 0);
		const Graphics::PixelFormat format_32bpp = Graphics::PixelFormat::createFormatRGBA32();

		// Wie GL: Textur in der naechsten Zweierpotenz, Bild links oben - die
		// Kachelkoordinaten in _texc rechnen damit.
		int actualWidth = nextHigher2(bitmap->_width);
		int actualHeight = nextHigher2(bitmap->_height);
		uint8 *voll = new uint8[actualWidth * actualHeight * 4];

		for (int pic = 0; pic < bitmap->_numImages; pic++) {
			const Graphics::Surface &imageData = bitmap->getImageData(pic);
			memset(voll, 0, actualWidth * actualHeight * 4);
			if (imageData.format == format_16bpp) {
				for (int y = 0; y < bitmap->_height; y++) {
					const uint16 *q = (const uint16 *)imageData.getBasePtr(0, y);
					uint8 *p = voll + y * actualWidth * 4;
					for (int x = 0; x < bitmap->_width; x++, p += 4) {
						uint16 pixel = q[x];
						int r = pixel >> 11;
						p[0] = (r << 3) | (r >> 2);
						int g = (pixel >> 5) & 0x3f;
						p[1] = (g << 2) | (g >> 4);
						int b = pixel & 0x1f;
						p[2] = (b << 3) | (b >> 2);
						if (pixel == 0xf81f) {
							p[3] = 0;
							bitmap->_hasTransparency = true;
						} else {
							p[3] = 255;
						}
					}
				}
			} else {
				if (imageData.format != format_32bpp)
					bitmap->convertToColorFormat(pic, format_32bpp);
				const Graphics::Surface &bild = bitmap->getImageData(pic);
				for (int y = 0; y < bitmap->_height; y++)
					memcpy(voll + y * actualWidth * 4, bild.getBasePtr(0, y), bitmap->_width * 4);
			}
			textures[bitmap->_numTex * pic] = _g.texturRGBA(voll, actualWidth, actualHeight, false, false);
		}
		delete[] voll;
		bitmap->freeData();

		GX2BitmapUserData *bud = new GX2BitmapUserData;
		bud->texc = nullptr;
		bud->groesse = 0;
		if (g_grim->getGameType() == GType_MONKEY4 && bitmap->_texc) {
			bud->groesse = bitmap->_numCoords * 4 * sizeof(float);
			bud->texc = (float *)_g.dauer(bitmap->_texc, bud->groesse);
		}
		bitmap->_userData = bud;
	} else {
		bitmap->_numTex = 0;
		bitmap->_texIds = nullptr;
		bitmap->_userData = nullptr;
	}
}

void GfxGX2::drawBitmap(const Bitmap *bitmap, int dx, int dy, uint32 layer) {
	if (g_grim->getGameType() == GType_MONKEY4 && bitmap->_data && bitmap->_data->_texc) {
		BitmapData *data = bitmap->_data;
		GX2BitmapUserData *bud = (GX2BitmapUserData *)data->_userData;
		Textur **textures = (Textur **)bitmap->getTexIds();
		if (!bud || !bud->texc || !textures)
			return;

		_g.z.tiefeTest = false;
		_g.z.mischen = true;
		_g.z.mischart = Gx2::kMischenNormal;
		_g.zustandGeaendert();

		_g.programm(_backgroundProgram);
		_g.puffer(0, bud->texc, bud->groesse, 16);
		assert(layer < data->_numLayers);
		uint32 offset = data->_layers[layer]._offset;
		for (uint32 i = offset; i < offset + data->_layers[layer]._numImages; ++i) {
			_g.textur(textures[data->_verts[i]._texid]);
			uint32 startVertex = data->_verts[i]._pos / 4 * 6;
			uint32 numVertices = data->_verts[i]._verts / 4 * 6;
			_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, numVertices, _quadEBO + startVertex);
		}
		return;
	}

	int format = bitmap->getFormat();
	if ((format == 1 && !_renderBitmaps) || (format == 5 && !_renderZBitmaps))
		return;
	if (format != 1) {
		// Tiefenbild (nur Grim)
		if (bitmap->getActiveImage() - 1 < bitmap->getNumImages())
			drawDepthBitmap(bitmap->getId(), dx, dy, bitmap->getWidth(), bitmap->getHeight(),
			                (const char *)bitmap->getData(bitmap->getActiveImage() - 1).getPixels());
		else
			warning("zbuffer image has index out of bounds! %d/%d", bitmap->getActiveImage(), bitmap->getNumImages());
		return;
	}
	Textur **textures = (Textur **)bitmap->getTexIds();
	if (!textures)
		return;

	// 2D-Bild ohne Kacheln: als Viereck mit dem Textprogramm (Bildschirm-
	// koordinaten 0..1, Ursprung oben links, Farbe weiss) - das Hintergrund-
	// programm von EMI hat die Werte offsetXY/sizeWH von Grim nicht.
	_g.z.mischen = bitmap->getHasTransparency();
	_g.z.mischart = Gx2::kMischenNormal;
	_g.z.tiefeTest = false;
	_g.z.tiefeSchreiben = false;
	_g.zustandGeaendert();

	int cur_tex_idx = bitmap->getNumTex() * (bitmap->getActiveImage() - 1);
	const Textur *t = textures[cur_tex_idx];
	float width = bitmap->getWidth();
	float height = bitmap->getHeight();
	float x0 = float(dx) / _gameWidth, y0 = float(dy) / _gameHeight;
	float x1 = x0 + width / _gameWidth, y1 = y0 + height / _gameHeight;
	float s1 = width / nextHigher2((int)width), t1 = height / nextHigher2((int)height);
	float ecken[] = {
		x0, y0, 0.0f, 0.0f,
		x1, y0, s1, 0.0f,
		x1, y1, s1, t1,
		x0, y1, 0.0f, t1,
	};
	void *p = _g.ring(ecken, sizeof(ecken));
	if (p) {
		_textProgram->wert3("color", 1.0f, 1.0f, 1.0f);
		_g.programm(_textProgram);
		_g.textur(t);
		_g.puffer(0, p, sizeof(ecken), 16);
		_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
	}

	_g.z.mischen = false;
	_g.z.tiefeSchreiben = true;
	_g.z.tiefeTest = true;
	_g.zustandGeaendert();
}

void GfxGX2::drawDepthBitmap(int bitmapId, int x, int y, int w, int h, const char *data) {
	if (!_zPuffer || !data)
		return;
	// Wie bei GL bleibt der Tiefenpuffer ueber Bilder hinweg stehen, und
	// jedes Tiefenbild ueberschreibt sein Rechteck. Solange ein Bild dieselbe
	// Folge zeichnet wie das davor, ergibt sich derselbe Inhalt: nichts tun.
	ZEintrag e = { bitmapId, x, y, w, h, data };
	uint k = _zJetzt.size();
	_zJetzt.push_back(e);
	if (_zGleich && k < _zLetzt.size() && _zLetzt[k] == e)
		return;
	if (_zGleich) {
		_zGleich = false;
		for (uint i = 0; i < k; i++)
			zSchreiben(_zJetzt[i]);
	}
	zSchreiben(e);
}

void GfxGX2::zSchreiben(const ZEintrag &e) {
	uint32 tz = jetztUs();
	// Je Bildpunkt zwei Bytes, niedriges zuerst (createBitmap: TO_LE_16).
	// GL liest sie als LUMINANCE_ALPHA; hier r = niedrig, g = hoch.
	const uint8 *q = (const uint8 *)e.data;
	for (int j = 0; j < e.h; j++) {
		int zy = e.y + j;
		if (zy < 0 || zy >= _zBufHoch)
			continue;
		int i0 = MAX(0, -e.x), i1 = MIN(e.w, _zBufBreit - e.x);
		const uint8 *p = q + 2 * (j * e.w + i0);
		uint8 *z = _zPuffer + 4 * (zy * _zBufBreit + e.x + i0);
		for (int i = i0; i < i1; i++, p += 2, z += 4) {
			z[0] = p[0];
			z[1] = p[1];
		}
	}
	_zDreckig = true;
	s_messZ += jetztUs() - tz;
}

void GfxGX2::zHochladen() {
	if (!_zDreckig || !_zBufTex)
		return;
	uint32 tz = jetztUs();
	_g.texturSchreiben(_zBufTex, _zPuffer, _zBufBreit, _zBufHoch, _zBufBreit * 4);
	_zDreckig = false;
	s_messZ += jetztUs() - tz;
	s_zahlZ++;
}

void GfxGX2::destroyBitmap(BitmapData *bitmap) {
	Textur **textures = (Textur **)bitmap->_texIds;
	if (textures) {
		for (int i = 0; i < bitmap->_numTex * bitmap->_numImages; i++)
			_g.texturWeg(textures[i]);
		delete[] textures;
		bitmap->_texIds = nullptr;
	}
	GX2BitmapUserData *bud = (GX2BitmapUserData *)bitmap->_userData;
	if (bud) {
		_g.dauerWeg(bud->texc);
		delete bud;
		bitmap->_userData = nullptr;
	}
	if (bitmap->_format != 1)
		bitmap->freeData();
}

void GfxGX2::createFont(Font *f) {
	if (!f->is8Bit())
		return;  // TTF (Remastered): Zeilen werden je Textobjekt gerendert
	BitmapFont *font = static_cast<BitmapFont *>(f);
	const byte *bitmapData = font->getFontData();
	uint dataSize = font->getDataSize();

	uint8 bpp = 4;
	uint8 charsWide = 16;
	uint8 charsHigh = 16;

	byte *texDataPtr = new byte[dataSize * bpp];
	byte *data = texDataPtr;

	for (uint i = 0; i < dataSize; i++, texDataPtr += bpp, bitmapData++) {
		byte pixel = *bitmapData;
		if (pixel == 0x00) {
			texDataPtr[0] = texDataPtr[1] = texDataPtr[2] = texDataPtr[3] = 0;
		} else if (pixel == 0x80) {
			texDataPtr[0] = texDataPtr[1] = texDataPtr[2] = 0;
			texDataPtr[3] = 255;
		} else if (pixel == 0xFF) {
			texDataPtr[0] = texDataPtr[1] = texDataPtr[2] = texDataPtr[3] = 255;
		}
	}
	int size = 0;
	for (int i = 0; i < 256; ++i) {
		int width = font->getCharBitmapWidth(i), height = font->getCharBitmapHeight(i);
		int m = MAX(width, height);
		if (m > size)
			size = m;
	}
	assert(size < 64);
	if (size < 8)
		size = 8;
	if (size < 16)
		size = 16;
	else if (size < 32)
		size = 32;
	else if (size < 64)
		size = 64;

	uint arraySize = size * size * bpp * charsWide * charsHigh;
	byte *temp = new byte[arraySize]();

	GX2FontUserData *userData = new GX2FontUserData;
	font->setUserData(userData);
	userData->size = size;

	for (int i = 0, row = 0; i < 256; ++i) {
		int width = font->getCharBitmapWidth(i), height = font->getCharBitmapHeight(i);
		int32 d = font->getCharOffset(i);
		for (int x = 0; x < height; ++x) {
			uint a = row * size * size * bpp * charsHigh;
			uint b = x * size * charsWide * bpp;
			uint c = 0;
			if (i != 0)
				c = ((i - 1) % 16) * size * bpp;
			uint pos = a + b + c;
			uint pos2 = d * bpp + x * width * bpp;
			assert(pos + width * bpp <= arraySize);
			assert(pos2 + width * bpp <= dataSize * bpp);
			memcpy(temp + pos, data + pos2, width * bpp);
		}
		if (i != 0 && i % charsWide == 0)
			++row;
	}

	userData->texture = _g.texturRGBA(temp, size * charsWide, size * charsHigh, false, false);

	delete[] data;
	delete[] temp;
}

void GfxGX2::destroyFont(Font *font) {
	if (font->is8Bit()) {
		const GX2FontUserData *data = static_cast<const GX2FontUserData *>(static_cast<const BitmapFont *>(font)->getUserData());
		if (data) {
			_g.texturWeg(data->texture);
			delete data;
		}
	}
}

void GfxGX2::createTextObject(TextObject *text) {
	MessUhr messUhr(s_messAnlegen, &s_zahlAnlegen);
	const Color &color = text->getFGColor();
	const Font *f = text->getFont();
	if (!f->is8Bit()) {
		// Wie GfxOpenGL (der alte Renderer, GLS kann es nicht): jede Zeile
		// weiss auf durchsichtig rendern, gefaerbt wird beim Zeichnen.
		// Lage und Groesse: Koordinaten 1 und 2 im 1920x1080-Raum, 0 im
		// Spielraum, sonst Bildpunkte des Schirms.
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		const uint32 blackColor = format.RGBToColor(0, 0, 0);
		const uint32 whiteColor = format.RGBToColor(0xff, 0xff, 0xff);
		int numLines = text->getNumLines();
		GX2TextUserData *td = new GX2TextUserData;
		td->daten = nullptr;
		td->characters = 0;
		td->texture = nullptr;
		td->color = color;
		td->zahlZeilen = numLines;
		td->zeilen = new Textur *[MAX(numLines, 1)];
		for (int i = 0; i < numLines; i++) {
			Graphics::Surface surface;
			f->render(surface, text->getLines()[i], format, blackColor, whiteColor, 0);
			td->zeilen[i] = surface.w > 0 ? _g.texturRGBA((const uint8 *)surface.getPixels(), surface.w, surface.h, false, false) : nullptr;
			surface.free();
		}
		// Die Lage rechnet erst drawTextObject aus, wie GfxOpenGL: das Spiel
		// verschiebt Texte nach dem Anlegen (Knopfhinweise im Inventar der
		// Remastered-Fassung lagen sonst alle auf einem Fleck, 11.12.2026).
		td->zeilenEcken = nullptr;
		text->setUserData(td);
		return;
	}
	const BitmapFont *font = static_cast<const BitmapFont *>(f);

	const GX2FontUserData *userData = (const GX2FontUserData *)font->getUserData();
	if (!userData)
		error("Could not get font userdata");

	float sizeW = float(userData->size) / _gameWidth;
	float sizeH = float(userData->size) / _gameHeight;
	const Common::String *lines = text->getLines();
	int numLines = text->getNumLines();

	int numCharacters = 0;
	for (int j = 0; j < numLines; ++j)
		numCharacters += lines[j].size();

	float *bufData = new float[MAX(numCharacters, 1) * 16];
	float *cur = bufData;

	for (int j = 0; j < numLines; ++j) {
		const Common::String &line = lines[j];
		int x = text->getLineX(j);
		int y = text->getLineY(j);
		for (uint i = 0; i < line.size(); ++i) {
			uint8 character = line[i];
			float w = y + font->getCharStartingLine(character);
			if (g_grim->getGameType() == GType_GRIM)
				w += font->getBaseOffsetY();
			float z = x + font->getCharStartingCol(character);
			z /= _gameWidth;
			w /= _gameHeight;
			float width = 1 / 16.f;
			float cx = ((character - 1) % 16) / 16.0f;
			float cy = ((character - 1) / 16) / 16.0f;

			float charData[] = {
				z, w, cx, cy,
				z + sizeW, w, cx + width, cy,
				z + sizeW, w + sizeH, cx + width, cy + width,
				z, w + sizeH, cx, cy + width
			};
			memcpy(cur, charData, 16 * sizeof(float));
			cur += 16;

			x += font->getCharKernedWidth(character);
		}
	}

	GX2TextUserData *td = new GX2TextUserData;
	td->zeilen = nullptr;
	td->zeilenEcken = nullptr;
	td->zahlZeilen = 0;
	td->characters = MIN(numCharacters, 1000);
	td->daten = numCharacters ? (float *)_g.dauer(bufData, numCharacters * 16 * sizeof(float)) : nullptr;
	td->color = color;
	td->texture = userData->texture;
	text->setUserData(td);
	delete[] bufData;
}

void GfxGX2::drawTextObject(const TextObject *text) {
	MessUhr messUhr(s_messText);
	const GX2TextUserData *td = (const GX2TextUserData *)text->getUserData();
	assert(td);
	if (td->zeilen) {
		_g.z.mischen = true;
		_g.z.mischart = Gx2::kMischenNormal;
		_g.z.tiefeTest = false;
		_g.zustandGeaendert();
		_textProgram->wert3("color", td->color.getRed() / 255.0f, td->color.getGreen() / 255.0f, td->color.getBlue() / 255.0f);
		_g.programm(_textProgram);
		const Font *f = text->getFont();
		float sw, sh;
		if (text->getCoords() == 2 || text->getCoords() == 1) {
			sw = 1920.0f; sh = 1080.0f;
		} else if (text->getCoords() == 0) {
			sw = (float)_gameWidth; sh = (float)_gameHeight;
		} else {
			sw = (float)_screenWidth; sh = (float)_screenHeight;
		}
		for (int i = 0; i < td->zahlZeilen && i < text->getNumLines(); i++) {
			if (!td->zeilen[i])
				continue;
			float width = f->getKernedStringLength(text->getLines()[i]);
			float height = f->getKernedHeight();
			float x = text->getLineX(i);
			float y = text->getLineY(i);
			float x0 = x / sw, y0 = y / sh, x1 = (x + width) / sw, y1 = (y + height) / sh;
			float viereck[] = {
				x0, y0, 0.0f, 0.0f,
				x1, y0, 1.0f, 0.0f,
				x1, y1, 1.0f, 1.0f,
				x0, y1, 0.0f, 1.0f,
			};
			void *p = _g.ring(viereck, sizeof(viereck));
			if (!p)
				continue;
			_g.textur(td->zeilen[i]);
			_g.puffer(0, p, sizeof(viereck), 16);
			_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
		}
		_g.z.tiefeTest = true;
		_g.zustandGeaendert();
		return;
	}
	if (!td->daten)
		return;
	_g.z.mischen = true;
	_g.z.tiefeTest = false;
	_g.zustandGeaendert();

	_textProgram->wert3("color", td->color.getRed() / 255.0f, td->color.getGreen() / 255.0f, td->color.getBlue() / 255.0f);
	_g.programm(_textProgram);
	_g.textur(td->texture);
	_g.puffer(0, td->daten, td->characters * 64, 16);
	_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, td->characters * 6, _quadEBO);

	_g.z.tiefeTest = true;
	_g.zustandGeaendert();
}

void GfxGX2::destroyTextObject(TextObject *text) {
	GX2TextUserData *td = (GX2TextUserData *)text->getUserData();
	if (!td)
		return;
	_g.dauerWeg(td->daten);
	if (td->zeilen) {
		for (int i = 0; i < td->zahlZeilen; i++)
			_g.texturWeg(td->zeilen[i]);
		delete[] td->zeilen;
	}
	text->setUserData(nullptr);
	delete td;
}

void GfxGX2::storeDisplay() {
	// Bei EMI liest nur getScreenshot(useStored) das gemerkte Bild (der
	// Rueckweg copyStoredToDisplay ist bei GL fuer EMI leer). Also gleich als
	// Bild im Hauptspeicher merken, ohne Textur.
	uint32 pitch = 0;
	const uint8 *bild = _g.bildHolen(pitch);
	if (!_storedSurface.getPixels())
		_storedSurface.create(_screenWidth, _screenHeight, Graphics::PixelFormat::createFormatRGBA32());
	for (int y = 0; y < _screenHeight; y++) {
		if (bild)
			memcpy(_storedSurface.getBasePtr(0, y), bild + (size_t)y * pitch * 4, _screenWidth * 4);
		else
			memset(_storedSurface.getBasePtr(0, y), 0, _screenWidth * 4);
	}
	if (g_grim->getGameType() == GType_GRIM) {
		// Grim zeigt das gemerkte Bild im Menue wieder (copyStoredToDisplay)
		_g.texturWeg(_storedDisplay);
		_storedDisplay = _g.bildAlsTextur();
	}
}

Bitmap *GfxGX2::getScreenshot(int w, int h, bool useStored) {
	Graphics::Surface src;
	src.create(_screenWidth, _screenHeight, Graphics::PixelFormat::createFormatRGBA32());
	if (useStored && _storedSurface.getPixels()) {
		src.copyFrom(_storedSurface);
	} else {
		uint32 pitch = 0;
		const uint8 *bild = _g.bildHolen(pitch);
		for (int y = 0; y < _screenHeight; y++) {
			if (bild)
				memcpy(src.getBasePtr(0, y), bild + (size_t)y * pitch * 4, _screenWidth * 4);
			else
				memset(src.getBasePtr(0, y), 0, _screenWidth * 4);
		}
	}
	// wie GL: dort liefert readPixels die Zeilen oben zuerst, und es wird gedreht
	Bitmap *bmp = createScreenshotBitmap(&src, w, h, true);
	src.free();
	return bmp;
}

void GfxGX2::createMesh(Mesh *mesh) {
	static const float zeroTex[] = { 0.0f, 0.0f };
	Common::Array<float> daten;
	daten.reserve(mesh->_numVertices * 5 * 8);
	for (int i = 0; i < mesh->_numFaces; ++i) {
		MeshFace *face = &mesh->_faces[i];
		face->_userData = new uint32;
		*(uint32 *)face->_userData = daten.size() / 8;

		if (face->getNumVertices() < 3)
			continue;

		for (int j = 2; j < face->getNumVertices(); ++j) {
			int ecke[3] = { 0, j - 1, j };
			for (int k = 0; k < 3; k++) {
				const float *v = &mesh->_vertices[3 * face->getVertex(ecke[k])];
				const float *t = face->hasTexture() ? &mesh->_textureVerts[2 * face->getTextureVertex(ecke[k])] : zeroTex;
				const float *n = &mesh->_vertNormals[3 * face->getVertex(ecke[k])];
				daten.push_back(v[0]); daten.push_back(v[1]); daten.push_back(v[2]);
				daten.push_back(t[0]); daten.push_back(t[1]);
				daten.push_back(n[0]); daten.push_back(n[1]); daten.push_back(n[2]);
			}
		}
	}

	if (daten.empty()) {
		mesh->_userData = nullptr;
		return;
	}
	GX2ModelUserData *mud = new GX2ModelUserData;
	mud->groesse = daten.size() * sizeof(float);
	mud->daten = (float *)_g.dauer(&daten[0], mud->groesse);
	mesh->_userData = mud;
}

void GfxGX2::destroyMesh(const Mesh *mesh) {
	for (int i = 0; i < mesh->_numFaces; ++i) {
		MeshFace *face = &mesh->_faces[i];
		if (face->_userData) {
			delete static_cast<uint32 *>(face->_userData);
			face->_userData = nullptr;
		}
	}
	GX2ModelUserData *mud = static_cast<GX2ModelUserData *>(mesh->_userData);
	if (!mud)
		return;
	_g.dauerWeg(mud->daten);
	delete mud;
}

void GfxGX2::drawMesh(const Mesh *mesh) {
	const GX2ModelUserData *mud = (const GX2ModelUserData *)mesh->_userData;
	if (!mud || !mud->daten)
		return;
	uint32 tm = jetztUs();
	Programm *actorShader = (_lightsEnabled && !isShadowModeActive()) ? _actorLightsProgram : _actorProgram;
	setzeMatrix(actorShader, "extraMatrix", _matrixStack.top());
	_g.programm(actorShader);
	zHochladen();
		_g.texturZ(_zBufTex);
	_g.puffer(0, mud->daten, mud->groesse, 32);

	const Material *curMaterial = nullptr;
	for (int i = 0; i < mesh->_numFaces;) {
		const MeshFace *face = &mesh->_faces[i];
		curMaterial = face->getMaterial();
		curMaterial->select();

		int faces = 0;
		for (; i < mesh->_numFaces; ++i) {
			if (mesh->_faces[i].getMaterial() != curMaterial)
				break;
			if (mesh->_faces[i].getNumVertices() >= 3)
				faces += 3 * (mesh->_faces[i].getNumVertices() - 2);
		}

		bool textured = face->hasTexture() && !_currentShadowArray;
		actorShader->wert1("textured", textured ? 1.0f : 0.0f);
		if (_selectedTexture)
			actorShader->wert2("texScale", (float)_selectedTexture->_width, (float)_selectedTexture->_height);
		_g.zeichne(GX2_PRIMITIVE_MODE_TRIANGLES, faces, *(uint32 *)face->_userData);
	}
	s_messMesh += jetztUs() - tm;
}

// Ein Viereck in Schirmanteilen 0..1 (oben links) mit Textur
void GfxGX2::bildschirmViereck(Programm *prog, const Textur *t, float x0, float y0, float x1, float y1,
                               float s0, float t0, float s1, float t1) {
	float ecken[] = {
		x0, y0, s0, t0,
		x1, y0, s1, t0,
		x1, y1, s1, t1,
		x0, y1, s0, t1,
	};
	void *p = _g.ring(ecken, sizeof(ecken));
	if (!p)
		return;
	_g.programm(prog);
	_g.textur(t);
	_g.puffer(0, p, sizeof(ecken), 16);
	_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
}

void GfxGX2::copyStoredToDisplay() {
	// Grim (Menue): das gemerkte Bild grau abgedunkelt zeigen, wie GL mit
	// grim_dim. EMI hat kein _dimProgram - dort ist es bei GL leer.
	if (!_dimProgram || !_storedDisplay)
		return;
	_g.z.tiefeTest = false;
	_g.z.tiefeSchreiben = false;
	_g.z.mischen = false;
	_g.zustandGeaendert();
	_dimProgram->wert2("scaleWH", 1.0f, 1.0f);
	bildschirmViereck(_dimProgram, _storedDisplay, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
	_g.z.tiefeTest = true;
	_g.z.tiefeSchreiben = true;
	_g.zustandGeaendert();
}

void GfxGX2::dimRegion(int xin, int yReal, int w, int h, float level) {
	if (!_dimProgram)
		return;
	xin = (int)(xin * _scaleW);
	yReal = (int)(yReal * _scaleH);
	w = (int)(w * _scaleW);
	h = (int)(h * _scaleH);
	// GL kopiert den Ausschnitt aus dem Bildpuffer; hier das ganze Bild und
	// davon den Ausschnitt lesen (der Chip hat Zeile 0 oben).
	Textur *bild = _g.bildAlsTextur();
	if (!bild)
		return;
	_g.z.tiefeTest = false;
	_g.z.tiefeSchreiben = false;
	_g.z.mischen = false;
	_g.zustandGeaendert();
	float sw = (float)_screenWidth, sh = (float)_screenHeight;
	_dimProgram->wert2("scaleWH", 1.0f, 1.0f);
	bildschirmViereck(_dimProgram, bild, xin / sw, yReal / sh, (xin + w) / sw, (yReal + h) / sh,
	                  xin / sw, yReal / sh, (xin + w) / sw, (yReal + h) / sh);
	_g.texturWeg(bild);
	_g.z.tiefeTest = true;
	_g.z.tiefeSchreiben = true;
	_g.zustandGeaendert();
}

void GfxGX2::irisAroundRegion(int x1, int y1, int x2, int y2) {
	float fx1 = x1, fx2 = x2, fy1 = y1, fy2 = y2;
	float width = _gameWidth;
	float height = _gameHeight;
	float points[20] = {
		0.0f, 0.0f,
		0.0f, fy1,
		width, 0.0f,
		fx2, fy1,
		width, height,
		fx2, fy2,
		0.0f, height,
		fx1, fy2,
		0.0f, fy1,
		fx1, fy1
	};
	void *p = _g.ring(points, sizeof(points));
	if (!p)
		return;
	_g.z.tiefeTest = false;
	_g.z.tiefeSchreiben = false;
	_g.z.mischen = false;
	_g.zustandGeaendert();
	// GL nimmt fuer die Aussenkante das Schirmmass, teilt aber durch das
	// Spielmass - bei 640x480 dasselbe. Hier alles im Spielmass.
	_primitiveProgram->wert3("color", 0.0f, 0.0f, 0.0f);
	_primitiveProgram->wert2("scaleWH", 1.f / _gameWidth, 1.f / _gameHeight);
	_g.programm(_primitiveProgram);
	_g.puffer(0, p, sizeof(points), 8);
	_g.zeichne(GX2_PRIMITIVE_MODE_TRIANGLE_STRIP, 10);
	_g.z.tiefeTest = true;
	_g.z.tiefeSchreiben = true;
	_g.zustandGeaendert();
}

void GfxGX2::drawOverlay(const Overlay *overlay) {
	// Remastered: Bedienelemente im 1920x1080-Raum; die Textur hat
	// Overlay::draw schon mit _material->select() gewaehlt.
	_g.z.tiefeTest = false;
	_g.z.tiefeSchreiben = false;
	_g.z.mischen = true;
	_g.z.mischart = Gx2::kMischenNormal;
	_g.zustandGeaendert();
	float x = overlay->_x / 1920.0f, y = overlay->_y / 1080.0f;
	float w = overlay->getWidth() / 1920.0f, h = overlay->getHeight() / 1080.0f;
	float ecken[] = {
		x, y, 0.0f, 0.0f,
		x + w, y, 1.0f, 0.0f,
		x + w, y + h, 1.0f, 1.0f,
		x, y + h, 0.0f, 1.0f,
	};
	void *p = _g.ring(ecken, sizeof(ecken));
	if (p) {
		_textProgram->wert3("color", 1.0f, 1.0f, 1.0f);
		_g.programm(_textProgram);
		_g.puffer(0, p, sizeof(ecken), 16);
		_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
	}
	_g.z.mischen = false;
	_g.z.tiefeTest = true;
	_g.z.tiefeSchreiben = true;
	_g.zustandGeaendert();
}

void GfxGX2::createSpecialtyTextureFromScreen(uint id, uint8 *data, int x, int y, int width, int height) {
	uint32 pitch = 0;
	const uint8 *bild = _g.bildHolen(pitch);
	for (int i = 0; i < height; i++) {
		uint8 *ziel = data + (size_t)i * width * 4;
		if (bild && y + i < _screenHeight)
			memcpy(ziel, bild + ((size_t)(y + i) * pitch + x) * 4, MIN(width, _screenWidth - x) * 4);
		else
			memset(ziel, 0, width * 4);
	}
	createSpecialtyTexture(id, data, width, height);
}

void GfxGX2::drawEmergString(int x, int y, const char *text, const Color &fgColor) {
	if (!*text || !_emergTexture)
		return;

	_g.z.mischen = true;
	_g.z.tiefeTest = false;
	_g.zustandGeaendert();
	_g.textur(_emergTexture);
	_emergProgram->wert3("color", fgColor.getRed() / 255.0f, fgColor.getGreen() / 255.0f, fgColor.getBlue() / 255.0f);
	_emergProgram->wert2("sizeWH", float(8) / _gameWidth, float(16) / _gameHeight);
	_emergProgram->wert2("texScale", float(8) / 128, float(16) / 128);

	for (; *text; ++text, x += 10) {
		int blockcol = *text & 0xf;
		int blockrow = *text / 16;
		_emergProgram->wert2("offsetXY", float(x) / _gameWidth, float(y) / _gameHeight);
		_emergProgram->wert2("texOffsetXY", float(blockcol * 8) / 128, float(blockrow * 16) / 128);
		_g.programm(_emergProgram);
		_g.puffer(0, _texturedQuad, sizeof(textured_quad), 16);
		_g.zeichne(GX2_PRIMITIVE_MODE_TRIANGLE_FAN, 4);
	}
}

void GfxGX2::loadEmergFont() {
	uint8 *atlas = new uint8[128 * 128 * 4]();
	for (int c = 32; c < 128; ++c) {
		int blockrow = c / 16;
		int blockcol = c & 0xf;
		for (int row = 0; row < 13; ++row) {
			int base = 128 * (16 * blockrow + row) + 8 * blockcol;
			uint8 val = BitmapFont::emerFont[c - 32][row];
			for (int b = 0; b < 8; b++)
				atlas[(base + b) * 4 + 3] = (val & (0x80 >> b)) ? 255 : 0;
		}
	}
	_emergTexture = _g.texturRGBA(atlas, 128, 128, false, true);
	delete[] atlas;
}

void GfxGX2::drawGenericPrimitive(const float *vertices, uint32 numVertices, const PrimitiveObject *primitive) {
	const Color color(primitive->getColor());
	void *p = _g.ring(vertices, numVertices * sizeof(float));
	if (!p)
		return;

	_g.z.tiefeTest = false;
	_g.z.tiefeSchreiben = false;
	_g.zustandGeaendert();

	_primitiveProgram->wert3("color", color.getRed() / 255.f, color.getGreen() / 255.f, color.getBlue() / 255.f);
	// Die Ecken sind schon mit _scaleW/_scaleH auf den Schirm gerechnet; GL
	// teilt durch das Spielmass, was nur bei 640x480 dasselbe ist. Fuer die
	// Remastered-Fassung (1600x900) durch das Schirmmass.
	_primitiveProgram->wert2("scaleWH", 1.f / _screenWidth, 1.f / _screenHeight);
	_g.programm(_primitiveProgram);
	_g.puffer(0, p, numVertices * sizeof(float), 8);

	switch (primitive->getType()) {
	case PrimitiveObject::RectangleType:
		_g.zeichne(GX2_PRIMITIVE_MODE_TRIANGLE_STRIP, 4);
		break;
	case PrimitiveObject::LineType:
		_g.zeichne(GX2_PRIMITIVE_MODE_LINES, 2);
		break;
	case PrimitiveObject::PolygonType:
		_g.zeichne(GX2_PRIMITIVE_MODE_LINES, 4);
		break;
	default:
		break;
	}

	_g.z.tiefeSchreiben = true;
	_g.z.tiefeTest = true;
	_g.zustandGeaendert();
}

void GfxGX2::drawRectangle(const PrimitiveObject *primitive) {
	float x1 = primitive->getP1().x * _scaleW;
	float y1 = primitive->getP1().y * _scaleH;
	float x2 = primitive->getP2().x * _scaleW;
	float y2 = primitive->getP2().y * _scaleH;

	if (primitive->isFilled()) {
		float data[] = { x1, y1, x2 + 1, y1, x1, y2 + 1, x2 + 1, y2 + 1 };
		drawGenericPrimitive(data, 8, primitive);
	} else {
		float top[] =    { x1, y1, x2 + 1, y1, x1, y1 + 1, x2 + 1, y1 + 1 };
		float right[] =  { x2, y1, x2 + 1, y1, x2, y2 + 1, x2 + 1, y2 + 1 };
		float bottom[] = { x1, y2, x2 + 1, y2, x1, y2 + 1, x2 + 1, y2 + 1 };
		float left[] =   { x1, y1, x1 + 1, y1, x1, y2 + 1, x1 + 1, y2 + 1 };
		drawGenericPrimitive(top, 8, primitive);
		drawGenericPrimitive(right, 8, primitive);
		drawGenericPrimitive(bottom, 8, primitive);
		drawGenericPrimitive(left, 8, primitive);
	}
}

void GfxGX2::drawLine(const PrimitiveObject *primitive) {
	float x1 = primitive->getP1().x * _scaleW;
	float y1 = primitive->getP1().y * _scaleH;
	float x2 = primitive->getP2().x * _scaleW;
	float y2 = primitive->getP2().y * _scaleH;
	float data[] = { x1, y1, x2, y2 };
	drawGenericPrimitive(data, 4, primitive);
}

void GfxGX2::drawPolygon(const PrimitiveObject *primitive) {
	float x1 = primitive->getP1().x * _scaleW;
	float y1 = primitive->getP1().y * _scaleH;
	float x2 = primitive->getP2().x * _scaleW;
	float y2 = primitive->getP2().y * _scaleH;
	float x3 = primitive->getP3().x * _scaleW;
	float y3 = primitive->getP3().y * _scaleH;
	float x4 = primitive->getP4().x * _scaleW;
	float y4 = primitive->getP4().y * _scaleH;
	const float data[] = { x1, y1, x2 + 1, y2 + 1, x3, y3 + 1, x4 + 1, y4 };
	drawGenericPrimitive(data, 8, primitive);
}

// Filme wie bei TinyGL im Format des Schirms (RGB565): Bink rechnet dann nur
// halb so viele Bytes, und die Textur ist halb so gross. Mit RGBA32 lief die
// Nahaufnahme im Vorspann mit 16 statt 36 Bildern/s. gx2_film32=true schaltet
// zum Vergleich auf 32 Bit zurueck.
static bool film565() {
	const Graphics::PixelFormat f = g_system->getScreenFormat();
	return f == Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0) &&
	       !(ConfMan.hasKey("gx2_film32") && ConfMan.getBool("gx2_film32"));
}

const Graphics::PixelFormat GfxGX2::getMovieFormat() const {
	if (film565())
		return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
	return Graphics::PixelFormat::createFormatRGBA32();
}

void GfxGX2::prepareMovieFrame(Graphics::Surface *frame) {
	uint32 tf = jetztUs();
	prepareMovieFrameInnen(frame);
	_messFilm += jetztUs() - tf;
}

void GfxGX2::prepareMovieFrameInnen(Graphics::Surface *frame) {
	int width = frame->w;
	int height = frame->h;
	if (frame->format != getMovieFormat()) {
		// sonst bleibt das Bild stehen, statt falsche Farben zu zeigen
		warning("GX2: Filmbild im Format %s wird nicht gezeigt", frame->format.toString().c_str());
		return;
	}
	int bpp = frame->format.bytesPerPixel;
	if (!_smushTexture || _smushWidth != width || _smushHeight != height || _smushTexture->bpp != bpp) {
		_g.texturWeg(_smushTexture);
		_smushTexture = _g.texturLinear(width, height, bpp);
	}
	_g.texturSchreiben(_smushTexture, (const uint8 *)frame->getPixels(), width, height, frame->pitch);
	_smushWidth = width;
	_smushHeight = height;
}

void GfxGX2::drawMovieFrame(int offsetX, int offsetY) {
	if (!_smushTexture)
		return;
	_g.z.tiefeTest = false;
	_g.zustandGeaendert();

	_smushProgram->wert2("texcrop", 1.0f, 1.0f);
	if (g_grim->isRemastered() && _smushWidth * 9 == _smushHeight * 16) {
		// HD-Film der Remastered-Fassung (16:9, in jeder Groesse - fuer die
		// Wii U auf 640x360 verkleinert): ueber den ganzen Schirm, wie
		// GfxOpenGL es fuer 1920x1080 auf 1920x1080 tut.
		_smushProgram->wert2("scale", 1.0f, 1.0f);
		_smushProgram->wert2("offset", 0.0f, 0.0f);
	} else {
		_smushProgram->wert2("scale", float(_smushWidth) / float(_gameWidth), float(_smushHeight) / float(_gameHeight));
		_smushProgram->wert2("offset", float(offsetX) / float(_gameWidth), float(offsetY) / float(_gameHeight));
	}
	_g.programm(_smushProgram);
	_g.textur(_smushTexture);
	_g.puffer(0, _texturedQuad, sizeof(textured_quad), 16);
	_g.zeichneIdx(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);

	_g.z.tiefeTest = true;
	_g.zustandGeaendert();
}

void GfxGX2::releaseMovieFrame() {
	if (_smushTexture) {
		_g.texturWeg(_smushTexture);
		_smushTexture = nullptr;
	}
}

void GfxGX2::createEMIModel(EMIModel *model) {
	GX2EMIModelUserData *mud = new GX2EMIModelUserData;
	model->_userData = mud;
	uint32 n = model->_numVertices;
	mud->anzahl = n;
	mud->benutzt = 0;
	mud->verts = (float *)_g.dauer(model->_vertices, n * 3 * sizeof(float));
	mud->normals = (float *)_g.dauer(model->_normals, n * 3 * sizeof(float));
	mud->tex = (float *)_g.dauer(model->_texVerts, n * 2 * sizeof(float));
	float *farben = new float[MAX<uint32>(n, 1) * 4];
	for (uint32 i = 0; i < n; i++) {
		farben[4 * i + 0] = model->_colorMap[i].r / 255.0f;
		farben[4 * i + 1] = model->_colorMap[i].g / 255.0f;
		farben[4 * i + 2] = model->_colorMap[i].b / 255.0f;
		farben[4 * i + 3] = model->_colorMap[i].a / 255.0f;
	}
	mud->colors = (float *)_g.dauer(farben, n * 4 * sizeof(float));
	delete[] farben;

	for (uint32 i = 0; i < model->_numFaces; ++i) {
		EMIMeshFace *face = &model->_faces[i];
		void *idx = _g.dauer(face->_indexes, face->_faceLength * 3 * sizeof(uint16));
		face->_indicesEBO = (uint32)(uintptr)idx;  // 32-Bit-Zeiger auf der Wii U
	}
}

void GfxGX2::destroyEMIModel(EMIModel *model) {
	for (uint32 i = 0; i < model->_numFaces; ++i) {
		EMIMeshFace *face = &model->_faces[i];
		_g.dauerWeg((void *)(uintptr)face->_indicesEBO);
		face->_indicesEBO = 0;
	}
	GX2EMIModelUserData *mud = static_cast<GX2EMIModelUserData *>(model->_userData);
	if (mud) {
		_g.dauerWeg(mud->verts);
		_g.dauerWeg(mud->normals);
		_g.dauerWeg(mud->tex);
		_g.dauerWeg(mud->colors);
		delete mud;
	}
	model->_userData = nullptr;
}

void GfxGX2::setBlendMode(bool additive) {
	_g.z.mischart = additive ? Gx2::kMischenAddiert : Gx2::kMischenNormal;
	_g.zustandGeaendert();
}

} // End of namespace Grim

#endif
