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

// Die GX2-Schicht des Grim-Renderers fuer die Wii U - Begruendungen in
// gx2_schicht.h. Wer hier etwas aendert: ein Fehler am Grafikchip kostet
// einen Neustart der Konsole von Hand.

#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "engines/grim/gx2/gx2_schicht.h"

#if defined(__WIIU__)

#include "common/config-manager.h"
#include "common/debug.h"
#include "common/textconsole.h"
#include "common/system.h"
#include "graphics/surface.h"

#include <SDL.h>
#include <coreinit/cache.h>
#include <coreinit/debug.h>
#include <gx2/clear.h>
#include <gx2/draw.h>
#include <gx2/event.h>
#include <gx2/mem.h>
#include <gx2/registers.h>
#include <gx2/state.h>
#include <gx2/utils.h>
#include <gx2/swap.h>
#include <gx2/display.h>
#include <whb/gfx.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>

namespace Grim {
namespace Gx2 {

Schicht g_schicht;

// Vordergrund: SDL meldet den Wechsel ins HOME-Menue, BEVOR es den
// Vordergrund abgibt (die Meldung kommt in einem PumpEvents, abgegeben wird
// im naechsten). Der Beobachter laeuft im selben Faden, mitten in SDL_PushEvent.
static volatile bool s_vorne = true;
static bool s_kontextDa = false;

static int vordergrundBeobachter(void *, SDL_Event *e) {
	if (e->type == SDL_APP_WILLENTERBACKGROUND) {
		if (s_vorne && s_kontextDa)
			GX2DrawDone();
		s_vorne = false;
		OSReport("GX2: Hintergrund - der Renderer zeichnet nicht mehr\n");
	} else if (e->type == SDL_APP_DIDENTERFOREGROUND) {
		s_vorne = true;
		g_schicht.loslassen();
		g_schicht.zustandGeaendert();
		OSReport("GX2: wieder vorn\n");
	}
	return 1;
}

bool Schicht::vorne() const {
	return s_vorne;
}

// ---------------------------------------------------------------- Programme

Programm *Programm::laden(const char *name, const uint8 *gsh, const Merkmal *merkmale, int anzahl) {
	WHBGfxShaderGroup *g = (WHBGfxShaderGroup *)memalign(64, sizeof(WHBGfxShaderGroup));
	if (!g)
		return nullptr;
	memset(g, 0, sizeof(*g));
	if (!WHBGfxLoadGFDShaderGroup(g, 0, gsh)) {
		OSReport("GX2: Shader %s laesst sich nicht laden\n", name);
		free(g);
		return nullptr;
	}
	for (int i = 0; i < anzahl; i++) {
		if (!WHBGfxInitShaderAttribute(g, merkmale[i].name, merkmale[i].puffer, merkmale[i].abstand, merkmale[i].art))
			OSReport("GX2: Shader %s hat kein Merkmal %s\n", name, merkmale[i].name);
	}
	WHBGfxInitFetchShader(g);

	Programm *p = new Programm();
	p->_name = name;
	p->_gruppe = g;
	p->_texOrt = -1;
	p->_zOrt = -1;
	p->_uOrt = -1;
	p->_vOrt = -1;
	p->_anzahlFehlt = 0;
	p->_geaendert = true;
	p->_eckenMax = p->_punkteMax = 0;
	int n = g->vertexShader->uniformVarCount + g->pixelShader->uniformVarCount;
	p->_werte = new Wert[n > 0 ? n : 1];
	p->_anzahlWerte = 0;
	for (int stufe = 0; stufe < 2; stufe++) {
		uint32 zahl = stufe ? g->pixelShader->uniformVarCount : g->vertexShader->uniformVarCount;
		GX2UniformVar *v = stufe ? g->pixelShader->uniformVars : g->vertexShader->uniformVars;
		for (uint32 i = 0; i < zahl; i++) {
			uint32 groesse = 4;
			switch (v[i].type) {
			case GX2_SHADER_VAR_TYPE_FLOAT: case GX2_SHADER_VAR_TYPE_BOOL:
			case GX2_SHADER_VAR_TYPE_INT: case GX2_SHADER_VAR_TYPE_UINT: groesse = 1; break;
			case GX2_SHADER_VAR_TYPE_FLOAT2: groesse = 2; break;
			case GX2_SHADER_VAR_TYPE_FLOAT3: groesse = 3; break;
			case GX2_SHADER_VAR_TYPE_FLOAT4X4: groesse = 16; break;
			default: break;
			}
			Wert &w = p->_werte[p->_anzahlWerte++];
			w.name = v[i].name;
			w.zeiger = nullptr;
			w.ort = v[i].offset;
			w.groesse = groesse;
			w.pixel = stufe == 1;
			uint32 ende = v[i].offset + (v[i].count > 1 ? v[i].count * 4 : groesse);
			if (stufe)
				p->_punkteMax = MAX(p->_punkteMax, ende);
			else
				p->_eckenMax = MAX(p->_eckenMax, ende);
		}
	}
	for (uint32 i = 0; i < g->pixelShader->samplerVarCount; i++)
		if (!strcmp(g->pixelShader->samplerVars[i].name, "tex"))
			p->_texOrt = (int)g->pixelShader->samplerVars[i].location;
		else if (!strcmp(g->pixelShader->samplerVars[i].name, "texZBuf"))
			p->_zOrt = (int)g->pixelShader->samplerVars[i].location;
		else if (!strcmp(g->pixelShader->samplerVars[i].name, "texU"))
			p->_uOrt = (int)g->pixelShader->samplerVars[i].location;
		else if (!strcmp(g->pixelShader->samplerVars[i].name, "texV"))
			p->_vOrt = (int)g->pixelShader->samplerVars[i].location;
	p->_ecken = new float[p->_eckenMax + 4]();
	p->_punkte = new float[p->_punkteMax + 4]();
	return p;
}

Programm::~Programm() {
	WHBGfxShaderGroup *g = (WHBGfxShaderGroup *)_gruppe;
	if (g) {
		WHBGfxFreeShaderGroup(g);
		free(g);
	}
	delete[] _werte;
	delete[] _ecken;
	delete[] _punkte;
}

int Programm::suchen(const char *name) {
	for (int i = 0; i < _anzahlWerte; i++)
		if (_werte[i].zeiger == name)
			return i;
	for (int i = 0; i < _anzahlFehlt; i++)
		if (_fehlt[i] == name)
			return -1;
	for (int i = 0; i < _anzahlWerte; i++)
		if (!strcmp(_werte[i].name, name)) {
			_werte[i].zeiger = name;
			return i;
		}
	if (_anzahlFehlt < 16)
		_fehlt[_anzahlFehlt++] = name;
	return -1;
}

void Programm::wert(const char *name, const float *w, int zahl) {
	// Derselbe Name kann in beiden Stufen stehen ("textured"): beide setzen.
	bool gefunden = false;
	for (int i = 0; i < _anzahlWerte; i++) {
		Wert &v = _werte[i];
		if (v.zeiger != name) {
			if (v.zeiger || strcmp(v.name, name))
				continue;
			v.zeiger = name;
		}
		gefunden = true;
		uint32 n = MIN((uint32)zahl, v.groesse);
		float *ziel = (v.pixel ? _punkte : _ecken) + v.ort;
		if (memcmp(ziel, w, n * 4)) {
			memcpy(ziel, w, n * 4);
			_geaendert = true;
		}
	}
	(void)gefunden;
}

void Programm::feld4(const char *name, const float *w, int glieder) {
	// Ganzes Feld unter einem Namen (count > 1) oder Glied fuer Glied "name[i]"
	for (int i = 0; i < _anzahlWerte; i++) {
		Wert &v = _werte[i];
		if (!strcmp(v.name, name)) {
			float *ziel = (v.pixel ? _punkte : _ecken) + v.ort;
			memcpy(ziel, w, glieder * 16);
			_geaendert = true;
			return;
		}
	}
	char buf[64];
	for (int k = 0; k < glieder; k++) {
		snprintf(buf, sizeof(buf), "%s[%d]", name, k);
		for (int i = 0; i < _anzahlWerte; i++) {
			Wert &v = _werte[i];
			if (!strcmp(v.name, buf)) {
				float *ziel = (v.pixel ? _punkte : _ecken) + v.ort;
				memcpy(ziel, w + 4 * k, 16);
				_geaendert = true;
			}
		}
	}
}

// ---------------------------------------------------------------- Rahmen

bool Schicht::starten(int breit, int hoch) {
	_breit = breit;
	_hoch = hoch;
	_prog = _progGeladen = nullptr;
	_textur = nullptr;
	_texturZ = nullptr;
	_texturU = _texturV = nullptr;
	_wartezaehler = 1;
	_zeichnungen = 0;
	_anzahlNachholen = 0;
	_alleNachholen = false;
	_maxFrei = 1024;
	_frei = new Frei[_maxFrei];
	_anzahlFrei = _freiBytes = 0;

	memset(&z, 0, sizeof(z));
	z.tiefeTest = false;
	z.tiefeSchreiben = true;
	z.tiefeVergleich = GX2_COMPARE_FUNC_LESS;
	z.mischart = kMischenNormal;
	z.stencilVergleich = GX2_COMPARE_FUNC_ALWAYS;
	z.stencilBestanden = GX2_STENCIL_FUNCTION_KEEP;
	z.farbeSchreiben = true;
	_zustandAlt = true;
	_nebenFarbe = _nebenTiefe = nullptr;
	_nebenTextur = nullptr;
	_neben = false;
	_sx = _sy = 0;
	_sw = breit;
	_sh = hoch;
	_schereAn = false;
	_scx = _scy = _scw = _sch = 0;
	_lf[0] = _lf[1] = _lf[2] = _lf[3] = 0.0f;

	// 4 MB Ring: Sprites, Text, Grundformen und die je Bild neu gerechneten
	// Ecken der Figuren. Laeuft er ueber, wird gewartet und neu begonnen.
	_ringGroesse = 4 * 1024 * 1024;
	_ringStand = 0;
	_ring = (uint8 *)memalign(256, _ringGroesse);

	_kontext = (GX2ContextState *)memalign(GX2_CONTEXT_STATE_ALIGNMENT, sizeof(GX2ContextState));

	GX2ColorBuffer *cb = new GX2ColorBuffer;
	memset(cb, 0, sizeof(*cb));
	cb->surface.use = (GX2SurfaceUse)(GX2_SURFACE_USE_TEXTURE | GX2_SURFACE_USE_COLOR_BUFFER);
	cb->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	cb->surface.width = breit;
	cb->surface.height = hoch;
	cb->surface.depth = 1;
	cb->surface.mipLevels = 1;
	cb->surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
	cb->surface.aa = GX2_AA_MODE1X;
	cb->surface.tileMode = GX2_TILE_MODE_DEFAULT;
	cb->viewNumSlices = 1;
	GX2CalcSurfaceSizeAndAlignment(&cb->surface);
	GX2InitColorBufferRegs(cb);
	cb->surface.image = memalign(cb->surface.alignment, cb->surface.imageSize);
	_farbe = cb;

	GX2DepthBuffer *db = new GX2DepthBuffer;
	memset(db, 0, sizeof(*db));
	db->surface.use = GX2_SURFACE_USE_DEPTH_BUFFER;
	db->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	db->surface.width = breit;
	db->surface.height = hoch;
	db->surface.depth = 1;
	db->surface.mipLevels = 1;
	db->surface.format = GX2_SURFACE_FORMAT_FLOAT_D24_S8;
	db->surface.aa = GX2_AA_MODE1X;
	db->surface.tileMode = GX2_TILE_MODE_DEFAULT;
	db->viewNumSlices = 1;
	db->depthClear = 1.0f;
	db->stencilClear = 0xff;
	GX2CalcSurfaceSizeAndAlignment(&db->surface);
	GX2InitDepthBufferRegs(db);
	db->surface.image = memalign(db->surface.alignment, db->surface.imageSize);
	_tiefe = db;

	GX2Surface *lin = new GX2Surface;
	memset(lin, 0, sizeof(*lin));
	lin->dim = GX2_SURFACE_DIM_TEXTURE_2D;
	lin->width = breit;
	lin->height = hoch;
	lin->depth = 1;
	lin->mipLevels = 1;
	lin->format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
	lin->aa = GX2_AA_MODE1X;
	lin->use = GX2_SURFACE_USE_TEXTURE;
	lin->tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
	GX2CalcSurfaceSizeAndAlignment(lin);
	lin->image = memalign(lin->alignment, lin->imageSize);
	_linear = lin;

	if (!_ring || !_kontext || !cb->surface.image || !db->surface.image || !lin->image) {
		warning("GX2: kein Speicher fuer den Renderer");
		return false;
	}
	OSReport("GX2: Renderer %dx%d, Farbe %u Bytes, Tiefe %u Bytes, Ring %u Bytes\n", breit, hoch,
	         (unsigned)cb->surface.imageSize, (unsigned)db->surface.imageSize, (unsigned)_ringGroesse);

	SDL_AddEventWatch(vordergrundBeobachter, nullptr);
	if (!s_vorne)
		return false;

	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, cb->surface.image, cb->surface.imageSize);
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, db->surface.image, db->surface.imageSize);
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, lin->image, lin->imageSize);
	GX2SetupContextStateEx(_kontext, TRUE);
	GX2SetContextState(_kontext);
	s_kontextDa = true;
	_gefasst = false;
	fassen();
	loeschen(true, true, true);
	return true;
}

void Schicht::beenden() {
	nebenzielWeg();
	SDL_DelEventWatch(vordergrundBeobachter, nullptr);
	if (s_vorne && s_kontextDa)
		GX2DrawDone();
	s_kontextDa = false;
	for (uint32 i = 0; i < _anzahlFrei; i++)
		free(_frei[i].p);
	_anzahlFrei = 0;
	delete[] _frei;
	GX2ColorBuffer *cb = (GX2ColorBuffer *)_farbe;
	GX2DepthBuffer *db = (GX2DepthBuffer *)_tiefe;
	GX2Surface *lin = (GX2Surface *)_linear;
	if (cb) { free(cb->surface.image); delete cb; }
	if (db) { free(db->surface.image); delete db; }
	if (lin) { free(lin->image); delete lin; }
	free(_ring);
	free(_kontext);
	_farbe = _tiefe = _linear = nullptr;
	_ring = nullptr;
	_kontext = nullptr;
}

bool Schicht::fassen() {
	if (!s_vorne || !s_kontextDa)
		return false;
	if (_gefasst)
		return true;
	GX2SetContextState(_kontext);
	GX2SetColorBuffer((GX2ColorBuffer *)(_neben ? _nebenFarbe : _farbe), GX2_RENDER_TARGET_0);
	GX2SetDepthBuffer((GX2DepthBuffer *)(_neben ? _nebenTiefe : _tiefe));
	sichtSetzen();
	GX2SetShaderMode(GX2_SHADER_MODE_UNIFORM_REGISTER);
	GX2SetLineWidth(1.0f);
	_gefasst = true;
	_zustandAlt = true;
	_progGeladen = nullptr;
	// was im Hintergrund geschrieben wurde, jetzt auch dem Chip bekanntgeben
	for (uint32 i = 0; i < _anzahlNachholen; i++)
		GX2Invalidate(_nachholen[i].art, _nachholen[i].p, _nachholen[i].groesse);
	_anzahlNachholen = 0;
	if (_alleNachholen) {
		// mehr als 64 Stuecke: den Ring und alle Texturen sicherheitshalber
		GX2Invalidate(GX2_INVALIDATE_MODE_ATTRIBUTE_BUFFER, _ring, _ringGroesse);
		_alleNachholen = false;
	}
	return true;
}

void Schicht::cache(void *p, uint32 groesse, GX2InvalidateMode art) {
	if (!p || !groesse)
		return;
	if (s_vorne && s_kontextDa) {
		GX2Invalidate((GX2InvalidateMode)(art | GX2_INVALIDATE_MODE_CPU), p, groesse);
		return;
	}
	DCFlushRange(p, groesse);
	if (_anzahlNachholen < ARRAYSIZE(_nachholen)) {
		_nachholen[_anzahlNachholen].p = p;
		_nachholen[_anzahlNachholen].groesse = groesse;
		_nachholen[_anzahlNachholen].art = art;
		_anzahlNachholen++;
	} else {
		_alleNachholen = true;
	}
}

// ---------------------------------------------------------------- Zustand

void Schicht::zustandSetzen() {
	GX2SetDepthStencilControl(z.tiefeTest, z.tiefeTest && z.tiefeSchreiben, z.tiefeVergleich,
	                          z.stencilTest, z.stencilTest,
	                          z.stencilVergleich, z.stencilBestanden, z.stencilBestanden, z.stencilBestanden,
	                          z.stencilVergleich, z.stencilBestanden, z.stencilBestanden, z.stencilBestanden);
	GX2SetStencilMask(0xff, 0xff, z.stencilRef, 0xff, 0xff, z.stencilRef);
	GX2SetCullOnlyControl(z.vorneCW ? GX2_FRONT_FACE_CW : GX2_FRONT_FACE_CCW, FALSE, z.kehren);
	GX2SetBlendControl(GX2_RENDER_TARGET_0, GX2_BLEND_MODE_SRC_ALPHA,
	                   z.mischart == kMischenAddiert ? GX2_BLEND_MODE_ONE : GX2_BLEND_MODE_INV_SRC_ALPHA,
	                   GX2_BLEND_COMBINE_MODE_ADD, z.alphaWieGl ? TRUE : FALSE,
	                   GX2_BLEND_MODE_ONE, z.alphaWieGl ? GX2_BLEND_MODE_INV_SRC_ALPHA : GX2_BLEND_MODE_ZERO,
	                   GX2_BLEND_COMBINE_MODE_ADD);
	GX2SetColorControl(GX2_LOGIC_OP_COPY, z.mischen ? 1 : 0, FALSE, z.farbeSchreiben ? TRUE : FALSE);
	_zustandAlt = false;
}

void Schicht::ladeWerte() {
	Programm *p = _prog;
	WHBGfxShaderGroup *g = (WHBGfxShaderGroup *)p->_gruppe;
	if (_progGeladen != p) {
		GX2SetFetchShader(&g->fetchShader);
		GX2SetVertexShader(g->vertexShader);
		GX2SetPixelShader(g->pixelShader);
		p->_geaendert = true;
	}
	if (p->_geaendert) {
		if (p->_eckenMax)
			GX2SetVertexUniformReg(0, p->_eckenMax, p->_ecken);
		if (p->_punkteMax)
			GX2SetPixelUniformReg(0, p->_punkteMax, p->_punkte);
		p->_geaendert = false;
	}
	_progGeladen = p;
}

// ---------------------------------------------------------------- Zeichnen

void Schicht::puffer(uint32 nr, const void *daten, uint32 groesse, uint32 schritt) {
	if (!fassen())
		return;
	GX2SetAttribBuffer(nr, groesse, schritt, daten);
}

void Schicht::texturenBinden() {
	if (_textur && _prog->_texOrt >= 0) {
		GX2SetPixelTexture(&_textur->tex, _prog->_texOrt);
		GX2SetPixelSampler(&_textur->sampler, _prog->_texOrt);
		const_cast<Textur *>(_textur)->benutzt = _wartezaehler;
	}
	if (_texturZ && _prog->_zOrt >= 0) {
		GX2SetPixelTexture(&_texturZ->tex, _prog->_zOrt);
		GX2SetPixelSampler(&_texturZ->sampler, _prog->_zOrt);
		const_cast<Textur *>(_texturZ)->benutzt = _wartezaehler;
	}
	if (_texturU && _prog->_uOrt >= 0) {
		GX2SetPixelTexture(&_texturU->tex, _prog->_uOrt);
		GX2SetPixelSampler(&_texturU->sampler, _prog->_uOrt);
		const_cast<Textur *>(_texturU)->benutzt = _wartezaehler;
	}
	if (_texturV && _prog->_vOrt >= 0) {
		GX2SetPixelTexture(&_texturV->tex, _prog->_vOrt);
		GX2SetPixelSampler(&_texturV->sampler, _prog->_vOrt);
		const_cast<Textur *>(_texturV)->benutzt = _wartezaehler;
	}
}

void Schicht::zeichne(GX2PrimitiveMode art, uint32 zahl, uint32 erste) {
	if (!_prog || !zahl || !fassen())
		return;
	if (_zustandAlt)
		zustandSetzen();
	ladeWerte();
	texturenBinden();
	GX2DrawEx(art, zahl, erste, 1);
	_zeichnungen++;
}

void Schicht::zeichneIdx(GX2PrimitiveMode art, uint32 zahl, const uint16 *idx) {
	if (!_prog || !zahl || !fassen())
		return;
	if (_zustandAlt)
		zustandSetzen();
	ladeWerte();
	texturenBinden();
	GX2DrawIndexedEx(art, zahl, GX2_INDEX_TYPE_U16, idx, 0, 1);
	_zeichnungen++;
}

void Schicht::loeschen(bool farbe, bool tiefe, bool stencil, uint8 stencilWert) {
	if (!fassen())
		return;
	GX2DepthBuffer *db = (GX2DepthBuffer *)(_neben ? _nebenTiefe : _tiefe);
	if (farbe)
		GX2ClearColor((GX2ColorBuffer *)(_neben ? _nebenFarbe : _farbe), _lf[0], _lf[1], _lf[2], _lf[3]);
	if (tiefe || stencil) {
		int art = (tiefe ? GX2_CLEAR_FLAGS_DEPTH : 0) | (stencil ? GX2_CLEAR_FLAGS_STENCIL : 0);
		db->stencilClear = stencilWert;
		GX2ClearDepthStencilEx(db, 1.0f, stencilWert, (GX2ClearFlags)art);
	}
	// Loeschen verstellt den Zustand: eigenen Kontext neu einschalten
	_gefasst = false;
	fassen();
}

// ---------------------------------------------------------------- Speicher

void *Schicht::ring(const void *daten, uint32 groesse) {
	uint32 g = (groesse + 63) & ~63u;
	if (g > _ringGroesse)
		return nullptr;
	if (_ringStand + g > _ringGroesse) {
		// voll: alles fertigzeichnen lassen, dann von vorn
		warten();
	}
	uint8 *p = _ring + _ringStand;
	_ringStand += g;
	if (daten)
		memcpy(p, daten, groesse);
	cache(p, groesse, GX2_INVALIDATE_MODE_ATTRIBUTE_BUFFER);
	return p;
}

void *Schicht::dauer(const void *daten, uint32 groesse) {
	void *p = memalign(64, (groesse + 63) & ~63u);
	if (!p)
		return nullptr;
	if (daten)
		memcpy(p, daten, groesse);
	cache(p, groesse, GX2_INVALIDATE_MODE_ATTRIBUTE_BUFFER);
	return p;
}

void Schicht::geschrieben(void *p, uint32 groesse) {
	cache(p, groesse, GX2_INVALIDATE_MODE_ATTRIBUTE_BUFFER);
}

void Schicht::dauerWeg(void *p) {
	if (p)
		spaeterFrei(p, 0);
}

void Schicht::spaeterFrei(void *p, uint32 groesse) {
	// Der Chip koennte noch daraus lesen: erst nach dem naechsten Warten frei
	if (!s_kontextDa) {
		free(p);
		return;
	}
	if (_anzahlFrei == _maxFrei || _freiBytes > 16 * 1024 * 1024)
		warten();
	_frei[_anzahlFrei].p = p;
	_frei[_anzahlFrei].groesse = groesse;
	_anzahlFrei++;
	_freiBytes += groesse;
}

void Schicht::freigeben(uint32 benutzt) {
	if (benutzt == _wartezaehler)
		warten();
}

void Schicht::warten() {
	if (s_vorne && s_kontextDa)
		GX2DrawDone();
	_wartezaehler++;
	_ringStand = 0;
	for (uint32 i = 0; i < _anzahlFrei; i++)
		free(_frei[i].p);
	_anzahlFrei = 0;
	_freiBytes = 0;
}

// ---------------------------------------------------------------- Texturen

static void samplerSetzen(Textur *t, bool wiederholen, bool glatt) {
	GX2InitSampler(&t->sampler, wiederholen ? GX2_TEX_CLAMP_MODE_WRAP : GX2_TEX_CLAMP_MODE_CLAMP,
	               glatt ? GX2_TEX_XY_FILTER_MODE_LINEAR : GX2_TEX_XY_FILTER_MODE_POINT);
	GX2InitSamplerZMFilter(&t->sampler, GX2_TEX_Z_FILTER_MODE_NONE, GX2_TEX_MIP_FILTER_MODE_NONE);
	GX2InitSamplerLOD(&t->sampler, 0.0f, 0.0f, 0.0f);
}

static void flaecheVorbereiten(GX2Surface &s, int breit, int hoch, GX2TileMode ablage,
                              GX2SurfaceFormat format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8) {
	memset(&s, 0, sizeof(s));
	s.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	s.width = breit;
	s.height = hoch;
	s.depth = 1;
	s.mipLevels = 1;
	s.format = format;
	s.aa = GX2_AA_MODE1X;
	s.use = GX2_SURFACE_USE_TEXTURE;
	s.tileMode = ablage;
	GX2CalcSurfaceSizeAndAlignment(&s);
}

Textur *Schicht::texturRGBA(const uint8 *rgba, int breit, int hoch, bool wiederholen, bool glatt) {
	Textur *t = new Textur;
	memset(t, 0, sizeof(*t));
	if (breit <= 0 || hoch <= 0) {
		breit = hoch = 1;
		rgba = nullptr;
	}
	// Gekachelt nur im Vordergrund (GX2CopySurface ist ein Zeichenbefehl) und
	// wenn nicht abgeschaltet (gx2_kacheln=false zum Vergleichen).
	bool kacheln = s_vorne && s_kontextDa && breit >= 32 && hoch >= 32 &&
	               (!ConfMan.hasKey("gx2_kacheln") || ConfMan.getBool("gx2_kacheln"));
	GX2Surface &s = t->tex.surface;
	flaecheVorbereiten(s, breit, hoch, kacheln ? GX2_TILE_MODE_DEFAULT : GX2_TILE_MODE_LINEAR_ALIGNED);
	t->tex.viewNumSlices = 1;
	t->tex.viewNumMips = 1;
	t->tex.compMap = 0x00010203;
	t->bpp = 4;
	s.image = memalign(s.alignment, s.imageSize);
	if (!s.image) {
		warning("GX2: kein Speicher fuer eine Textur %dx%d", breit, hoch);
		delete t;
		return nullptr;
	}
	if (kacheln) {
		GX2Surface q;
		flaecheVorbereiten(q, breit, hoch, GX2_TILE_MODE_LINEAR_SPECIAL);
		q.image = memalign(q.alignment, q.imageSize);
		if (!q.image) {
			kacheln = false;
		} else {
			for (int y = 0; y < hoch; y++) {
				if (rgba)
					memcpy((uint8 *)q.image + (size_t)y * q.pitch * 4, rgba + (size_t)y * breit * 4, breit * 4);
				else
					memset((uint8 *)q.image + (size_t)y * q.pitch * 4, 0, breit * 4);
			}
			fassen();
			GX2Invalidate(GX2_INVALIDATE_MODE_CPU, q.image, q.imageSize);
			GX2Invalidate(GX2_INVALIDATE_MODE_CPU, s.image, s.imageSize);
			GX2CopySurface(&q, 0, 0, &s, 0, 0);
			GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, s.image, s.imageSize);
			// GX2CopySurface dreht am Zustand: neu fassen
			_gefasst = false;
			fassen();
			spaeterFrei(q.image, q.imageSize);
		}
	}
	if (!kacheln) {
		if (s.tileMode != GX2_TILE_MODE_LINEAR_ALIGNED) {
			free(s.image);
			flaecheVorbereiten(s, breit, hoch, GX2_TILE_MODE_LINEAR_ALIGNED);
			s.image = memalign(s.alignment, s.imageSize);
			if (!s.image) {
				delete t;
				return nullptr;
			}
		}
		for (int y = 0; y < hoch; y++) {
			if (rgba)
				memcpy((uint8 *)s.image + (size_t)y * s.pitch * 4, rgba + (size_t)y * breit * 4, breit * 4);
			else
				memset((uint8 *)s.image + (size_t)y * s.pitch * 4, 0, breit * 4);
		}
		cache(s.image, s.imageSize, GX2_INVALIDATE_MODE_TEXTURE);
	}
	GX2InitTextureRegs(&t->tex);
	samplerSetzen(t, wiederholen, glatt);
	return t;
}

Textur *Schicht::texturLinear(int breit, int hoch, int bpp, bool glatt) {
	Textur *t = new Textur;
	memset(t, 0, sizeof(*t));
	GX2Surface &s = t->tex.surface;
	// RGB565 als UNORM_R5_G6_B5. Gemessen am 11.12.2026: der Chip will die
	// 16-Bit-Werte byteweise gedreht (texturSchreiben) und hat Rot dann unten.
	flaecheVorbereiten(s, breit, hoch, GX2_TILE_MODE_LINEAR_ALIGNED,
	                   bpp == 1 ? GX2_SURFACE_FORMAT_UNORM_R8 :
	                   bpp == 2 ? GX2_SURFACE_FORMAT_UNORM_R5_G6_B5 : GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8);
	t->tex.viewNumSlices = 1;
	t->tex.viewNumMips = 1;
	// Nach dem Byte-Tausch in texturSchreiben liest der Chip Rot aus den
	// unteren Bits: Rot und Blau vertauscht zuordnen (gesehen: blaues Gesicht).
	// Eine Ebene (bpp 1) in allen vier Kanaelen
	t->tex.compMap = bpp == 1 ? 0x00000000 : bpp == 2 ? 0x02010003 : 0x00010203;
	t->linear = true;
	t->bpp = bpp;
	s.image = memalign(s.alignment, s.imageSize);
	if (!s.image) {
		delete t;
		return nullptr;
	}
	memset(s.image, 0, s.imageSize);
	cache(s.image, s.imageSize, GX2_INVALIDATE_MODE_TEXTURE);
	GX2InitTextureRegs(&t->tex);
	samplerSetzen(t, false, glatt);
	return t;
}

void Schicht::texturSchreiben(Textur *t, const uint8 *rgba, int breit, int hoch, int pitchBytes) {
	if (!t || !t->linear)
		return;
	freigeben(t->benutzt);
	GX2Surface &s = t->tex.surface;
	breit = MIN(breit, (int)s.width);
	hoch = MIN(hoch, (int)s.height);
	int bpp = t->bpp ? t->bpp : 4;
	if (bpp == 2) {
		// Der Chip liest 16-Bit-Texturen in der anderen Byteordnung als die
		// CPU sie schreibt (gesehen: Filmbilder in Regenbogenfarben). Beim
		// Kopieren je zwei Bildpunkte auf einmal umdrehen.
		for (int y = 0; y < hoch; y++) {
			const uint32 *q = (const uint32 *)(rgba + (size_t)y * pitchBytes);
			uint32 *z = (uint32 *)((uint8 *)s.image + (size_t)y * s.pitch * 2);
			int n = breit / 2;
			for (int x = 0; x < n; x++) {
				uint32 w = q[x];
				z[x] = ((w & 0x00FF00FFu) << 8) | ((w >> 8) & 0x00FF00FFu);
			}
			if (breit & 1) {
				uint16 w = ((const uint16 *)q)[breit - 1];
				((uint16 *)z)[breit - 1] = (uint16)((w << 8) | (w >> 8));
			}
		}
	} else {
		for (int y = 0; y < hoch; y++)
			memcpy((uint8 *)s.image + (size_t)y * s.pitch * bpp, rgba + (size_t)y * pitchBytes, breit * bpp);
	}
	cache(s.image, s.pitch * bpp * hoch, GX2_INVALIDATE_MODE_TEXTURE);
}

void Schicht::texturWeg(Textur *t) {
	if (!t)
		return;
	if (_textur == t)
		_textur = nullptr;
	if (_texturZ == t)
		_texturZ = nullptr;
	if (_texturU == t)
		_texturU = nullptr;
	if (_texturV == t)
		_texturV = nullptr;
	spaeterFrei(t->tex.surface.image, t->tex.surface.imageSize);
	delete t;
}

// ---------------------------------------------------------------- Bild zeigen

bool Schicht::zeigen(bool tv, bool drc) {
	if (!fassen())
		return false;
	// Wie SDL in WIIU_SDL_RenderPresent: Farbpuffer (skaliert) in die
	// Bildschirmpuffer, tauschen. Das Bild verlaesst den Grafikchip nicht.
	GX2ColorBuffer *cb = (GX2ColorBuffer *)_farbe;
	if (tv)
		GX2CopyColorBufferToScanBuffer(cb, GX2_SCAN_TARGET_TV);
	if (drc)
		GX2CopyColorBufferToScanBuffer(cb, GX2_SCAN_TARGET_DRC);
	GX2SwapScanBuffers();
	GX2Flush();
	_gefasst = false;
	warten();
	return true;
}

// ---------------------------------------------------------------- Bild zurueck

const uint8 *Schicht::bildHolen(uint32 &pitchPunkte) {
	GX2Surface *lin = (GX2Surface *)_linear;
	pitchPunkte = lin->pitch;
	if (!fassen())
		return nullptr;
	GX2CopySurface(&((GX2ColorBuffer *)_farbe)->surface, 0, 0, lin, 0, 0);
	_gefasst = false;
	warten();
	DCInvalidateRange(lin->image, lin->imageSize);
	return (const uint8 *)lin->image;
}

Textur *Schicht::bildAlsTextur() {
	if (!fassen())
		return nullptr;
	Textur *t = new Textur;
	memset(t, 0, sizeof(*t));
	GX2Surface &s = t->tex.surface;
	flaecheVorbereiten(s, _breit, _hoch, GX2_TILE_MODE_DEFAULT);
	t->tex.viewNumSlices = 1;
	t->tex.viewNumMips = 1;
	t->tex.compMap = 0x00010203;
	s.image = memalign(s.alignment, s.imageSize);
	if (!s.image) {
		delete t;
		return nullptr;
	}
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, s.image, s.imageSize);
	GX2CopySurface(&((GX2ColorBuffer *)_farbe)->surface, 0, 0, &s, 0, 0);
	GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, s.image, s.imageSize);
	_gefasst = false;
	fassen();
	GX2InitTextureRegs(&t->tex);
	samplerSetzen(t, false, true);
	return t;
}

// ---------------------------------------------------------------- fuer Syberia (tetraedge)

void Schicht::loeschFarbe(float r, float g, float b, float a) {
	_lf[0] = r;
	_lf[1] = g;
	_lf[2] = b;
	_lf[3] = a;
}

int Schicht::zielBreit() const {
	if (_neben && _nebenFarbe)
		return ((GX2ColorBuffer *)_nebenFarbe)->surface.width;
	return _breit;
}

int Schicht::zielHoch() const {
	if (_neben && _nebenFarbe)
		return ((GX2ColorBuffer *)_nebenFarbe)->surface.height;
	return _hoch;
}

void Schicht::sichtSetzen() {
	int zb = zielBreit(), zh = zielHoch();
	GX2SetViewport((float)_sx, (float)_sy, (float)_sw, (float)_sh, 0.0f, 1.0f);
	int x0 = 0, y0 = 0, x1 = zb, y1 = zh;
	if (_schereAn) {
		x0 = MAX(0, _scx);
		y0 = MAX(0, _scy);
		x1 = MIN(zb, _scx + _scw);
		y1 = MIN(zh, _scy + _sch);
		if (x1 < x0) x1 = x0;
		if (y1 < y0) y1 = y0;
	}
	// Die Schere schneidet immer auch am Sichtfenster ab: GL zeichnet nie
	// ausserhalb des Ziels, GX2 schuetzt Bildpunkte jenseits davon nicht.
	GX2SetScissor(x0, y0, x1 - x0, y1 - y0);
}

void Schicht::sicht(int x, int y, int w, int h) {
	if (x == _sx && y == _sy && w == _sw && h == _sh)
		return;
	_sx = x;
	_sy = y;
	_sw = w;
	_sh = h;
	if (_gefasst)
		sichtSetzen();
}

void Schicht::schere(bool an, int x, int y, int w, int h) {
	if (an == _schereAn && (!an || (x == _scx && y == _scy && w == _scw && h == _sch)))
		return;
	_schereAn = an;
	_scx = x;
	_scy = y;
	_scw = w;
	_sch = h;
	if (_gefasst)
		sichtSetzen();
}

Textur *Schicht::nebenzielAnlegen(int breit, int hoch, uint32 compMap) {
	nebenzielWeg();
	GX2ColorBuffer *cb = new GX2ColorBuffer;
	memset(cb, 0, sizeof(*cb));
	cb->surface.use = (GX2SurfaceUse)(GX2_SURFACE_USE_TEXTURE | GX2_SURFACE_USE_COLOR_BUFFER);
	cb->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	cb->surface.width = breit;
	cb->surface.height = hoch;
	cb->surface.depth = 1;
	cb->surface.mipLevels = 1;
	cb->surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
	cb->surface.aa = GX2_AA_MODE1X;
	cb->surface.tileMode = GX2_TILE_MODE_DEFAULT;
	cb->viewNumSlices = 1;
	GX2CalcSurfaceSizeAndAlignment(&cb->surface);
	GX2InitColorBufferRegs(cb);
	cb->surface.image = memalign(cb->surface.alignment, cb->surface.imageSize);

	GX2DepthBuffer *db = new GX2DepthBuffer;
	memset(db, 0, sizeof(*db));
	db->surface.use = GX2_SURFACE_USE_DEPTH_BUFFER;
	db->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	db->surface.width = breit;
	db->surface.height = hoch;
	db->surface.depth = 1;
	db->surface.mipLevels = 1;
	db->surface.format = GX2_SURFACE_FORMAT_FLOAT_D24_S8;
	db->surface.aa = GX2_AA_MODE1X;
	db->surface.tileMode = GX2_TILE_MODE_DEFAULT;
	db->viewNumSlices = 1;
	db->depthClear = 1.0f;
	db->stencilClear = 0xff;
	GX2CalcSurfaceSizeAndAlignment(&db->surface);
	GX2InitDepthBufferRegs(db);
	db->surface.image = memalign(db->surface.alignment, db->surface.imageSize);
	if (!cb->surface.image || !db->surface.image) {
		free(cb->surface.image);
		free(db->surface.image);
		delete cb;
		delete db;
		warning("GX2: kein Speicher fuer ein Nebenziel %dx%d", breit, hoch);
		return nullptr;
	}
	memset(cb->surface.image, 0, cb->surface.imageSize);
	DCFlushRange(cb->surface.image, cb->surface.imageSize);
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, cb->surface.image, cb->surface.imageSize);
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, db->surface.image, db->surface.imageSize);
	_nebenFarbe = cb;
	_nebenTiefe = db;

	Textur *t = new Textur;
	memset(t, 0, sizeof(*t));
	t->tex.surface = cb->surface;
	t->tex.viewNumSlices = 1;
	t->tex.viewNumMips = 1;
	t->tex.compMap = compMap;
	t->bpp = 4;
	GX2InitTextureRegs(&t->tex);
	samplerSetzen(t, false, true);
	_nebenTextur = t;
	OSReport("GX2: Nebenziel %dx%d angelegt\n", breit, hoch);
	return t;
}

void Schicht::nebenzielWeg() {
	if (_neben)
		ziel(false);
	if (!_nebenFarbe)
		return;
	GX2ColorBuffer *cb = (GX2ColorBuffer *)_nebenFarbe;
	GX2DepthBuffer *db = (GX2DepthBuffer *)_nebenTiefe;
	if (_textur == _nebenTextur)
		_textur = nullptr;
	// Bilder sofort frei, die Hueller erst mit ihnen: der Chip liest bis zum Warten
	spaeterFrei(cb->surface.image, cb->surface.imageSize);
	spaeterFrei(db->surface.image, db->surface.imageSize);
	delete cb;
	delete db;
	delete _nebenTextur;
	_nebenFarbe = _nebenTiefe = nullptr;
	_nebenTextur = nullptr;
}

void Schicht::ziel(bool neben) {
	if (neben && !_nebenFarbe)
		return;
	if (neben == _neben)
		return;
	if (_neben && fassen()) {
		// fertig gezeichnet: Farbpuffer aus dem Zwischenspeicher, als Textur lesbar
		GX2ColorBuffer *cb = (GX2ColorBuffer *)_nebenFarbe;
		GX2Invalidate(GX2_INVALIDATE_MODE_COLOR_BUFFER, cb->surface.image, cb->surface.imageSize);
		GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, cb->surface.image, cb->surface.imageSize);
	}
	_neben = neben;
	_gefasst = false;
	fassen();
}

void Schicht::kopiere(Textur *t, int x, int y, int w, int h) {
	if (!t || !fassen())
		return;
	GX2Surface *q = &((GX2ColorBuffer *)(_neben ? _nebenFarbe : _farbe))->surface;
	GX2Surface *z = &t->tex.surface;
	int x0 = MAX(0, x), y0 = MAX(0, y);
	int x1 = MIN((int)q->width, x + w), y1 = MIN((int)q->height, y + h);
	x1 = MIN(x1, x0 + (int)z->width);
	y1 = MIN(y1, y0 + (int)z->height);
	if (x1 <= x0 || y1 <= y0)
		return;
	GX2Invalidate(GX2_INVALIDATE_MODE_COLOR_BUFFER, q->image, q->imageSize);
	GX2Rect r;
	r.left = x0;
	r.top = y0;
	r.right = x1;
	r.bottom = y1;
	GX2Point p;
	p.x = x0 - x;
	p.y = y0 - y;
	GX2CopySurfaceEx(q, 0, 0, z, 0, 0, 1, &r, &p);
	GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, z->image, z->imageSize);
	// GX2CopySurface dreht am Zustand: neu fassen
	_gefasst = false;
	fassen();
}

bool Schicht::texturLesen(const Textur *t, uint8 *rgba) {
	if (!t || !fassen())
		return false;
	const GX2Surface *q = &t->tex.surface;
	GX2Surface lin;
	flaecheVorbereiten(lin, q->width, q->height, GX2_TILE_MODE_LINEAR_ALIGNED);
	lin.image = memalign(lin.alignment, lin.imageSize);
	if (!lin.image)
		return false;
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, lin.image, lin.imageSize);
	GX2CopySurface(q, 0, 0, &lin, 0, 0);
	_gefasst = false;
	warten();
	DCInvalidateRange(lin.image, lin.imageSize);
	for (uint32 y = 0; y < q->height; y++)
		memcpy(rgba + (size_t)y * q->width * 4, (uint8 *)lin.image + (size_t)y * lin.pitch * 4, q->width * 4);
	free(lin.image);
	return true;
}

void Schicht::nachSdl() {
	if (!vorne()) {
		loslassen();
		return;
	}
	uint32 pitch = 0;
	const uint8 *bild = bildHolen(pitch);
	Graphics::Surface *s = bild ? g_system->lockScreen() : nullptr;
	if (s) {
		int b = MIN<int>(s->w, _breit), h = MIN<int>(s->h, _hoch);
		const Graphics::PixelFormat &f = s->format;
		if (f.bytesPerPixel == 2 && f.rShift == 11 && f.gShift == 5 && f.bShift == 0 && f.rLoss == 3 && f.gLoss == 2) {
			for (int y = 0; y < h; y++) {
				const uint32 *q = (const uint32 *)(bild + (size_t)y * pitch * 4);
				uint16 *z = (uint16 *)s->getBasePtr(0, y);
				for (int x = 0; x < b; x++) {
					uint32 p = q[x];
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
	g_system->updateScreen();
	loslassen();
}

void Schicht::bildFertig() {
	if (!vorne()) {
		loslassen();
		return;
	}
	SDL_Window *w = SDL_GetWindowFromID(1);
	bool direkt = !ConfMan.hasKey("gx2_direkt") || ConfMan.getBool("gx2_direkt");
	if (!direkt || (w && SDL_IsScreenKeyboardShown(w))) {
		nachSdl();
		return;
	}
	uint32 flags = w ? SDL_GetWindowFlags(w) : 0;
	zeigen(!(flags & SDL_WINDOW_WIIU_GAMEPAD_ONLY), !(flags & SDL_WINDOW_WIIU_TV_ONLY));
}

} // End of namespace Gx2
} // End of namespace Grim

#endif
