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

/*
 * Eine duenne Schicht ueber GX2 fuer den GX2-Renderer der Grim-Engine
 * (Wii U, 11.12.2026). Sie bildet nach, was GfxOpenGLS von OpenGL erwartet:
 * Programme mit Werten (Uniforms) je Programm, einen Zustandsautomaten fuer
 * Mischen/Tiefe/Stencil, Texturen und Eckenpuffer.
 *
 * Warum so und nicht anders - die Fallen der Wii U, alle schon einmal teuer:
 *  - SDL besitzt GX2 und ProcUI. Wir zeichnen in eigenen GX2ContextState und
 *    eigene Puffer im MEM2 und reichen das fertige Bild ueber
 *    copyRectToScreen an SDL. SDL schaltet seinen Kontext vor jedem eigenen
 *    Zeichnen selbst wieder ein (RunCommandQueue -> SetRenderTarget).
 *  - Im Hintergrund (HOME-Menue) laeuft der Hauptfaden weiter, darf aber
 *    KEINEN GX2-Befehl absetzen: sonst "COS encountered unrecoverable error".
 *  - Texturen nie ueber GX2R, Speicher selbst holen (memalign).
 *  - Grosse Lese-Texturen gekachelt ablegen (LINEAR_SPECIAL + GX2CopySurface),
 *    linear kosteten sie in PROBE 3D 10 ms.
 *  - Werte-Register sind bei GX2 global je Stufe, bei OpenGL gehoeren sie dem
 *    Programm. Deshalb haelt jedes Programm seine Werte selbst und laedt sie
 *    beim Zeichnen hoch, wenn es gewechselt hat oder sich etwas aenderte.
 *  - Was der Chip noch liest, darf die CPU nicht ueberschreiben. Je Bild
 *    wartet der Renderer einmal (GX2DrawDone, fuer das Zurueckholen des
 *    Bildes); Daten, die sich innerhalb eines Bildes aendern, kommen in einen
 *    Ring, der nach dem Warten von vorn beginnt.
 */

#ifndef GRIM_GX2_SCHICHT_H
#define GRIM_GX2_SCHICHT_H

#include "common/scummsys.h"

#if defined(__WIIU__)

#include <gx2/context.h>
#include <gx2/enum.h>
#include <gx2/sampler.h>
#include <gx2/shaders.h>
#include <gx2/surface.h>
#include <gx2/texture.h>

namespace Grim {
namespace Gx2 {

/** Ein Eckenmerkmal: Name im Shader, Puffer (0..3), Abstand im Element, Art */
struct Merkmal {
	const char *name;
	uint32 puffer;
	uint32 abstand;
	GX2AttribFormat art;
};

/** Ein Shaderpaar mit seinen Werten, wie ein GL-Programm */
class Programm {
public:
	static Programm *laden(const char *name, const uint8 *gsh, const Merkmal *merkmale, int anzahl);
	~Programm();

	/** Werte setzen; fehlt der Name (vom Uebersetzer gestrichen), geschieht nichts */
	void wert(const char *name, const float *w, int zahl);
	void wert1(const char *name, float a) { wert(name, &a, 1); }
	void wert2(const char *name, float a, float b) { float w[2] = { a, b }; wert(name, w, 2); }
	void wert3(const char *name, float a, float b, float c) { float w[3] = { a, b, c }; wert(name, w, 3); }
	void wert4(const char *name, float a, float b, float c, float d) { float w[4] = { a, b, c, d }; wert(name, w, 4); }
	/** ein Feld vec4 name[n] - Glied fuer Glied, so fuehrt der Uebersetzer es auf */
	void feld4(const char *name, const float *w, int glieder);

	const char *_name;
	void *_gruppe;                // WHBGfxShaderGroup
	int _texOrt;                  // Ort des Samplers "tex", -1 wenn keiner
	int _zOrt;                    // Ort des Samplers "texZBuf" (Grim), -1 wenn keiner
	int _uOrt;                    // Orte der Sampler "texU" und "texV" (Filme in YUV), -1 wenn keiner
	int _vOrt;
	struct Wert {
		const char *name;
		const char *zeiger;       // zuletzt gereichte Adresse des Namens
		uint32 ort;
		uint32 groesse;           // in 32-Bit-Werten (fuer Felder ein Glied)
		bool pixel;
	};
	Wert *_werte;
	int _anzahlWerte;
	const char *_fehlt[16];
	int _anzahlFehlt;
	float *_ecken, *_punkte;      // Abbild der Register
	uint32 _eckenMax, _punkteMax; // so weit wird hochgeladen
	bool _geaendert;

private:
	Programm() {}
	int suchen(const char *name);
};

/** Eine Textur mit Sampler */
struct Textur {
	GX2Texture tex;
	GX2Sampler sampler;
	uint32 benutzt;   // Stand des Wartezaehlers beim letzten Zeichnen
	bool linear;      // fuer Filmbilder: wird je Bild neu beschrieben
	int bpp;
};

/** Wie OpenGLs glBlendFunc fuer Grim: nur diese beiden kommen vor */
enum Mischart { kMischenNormal = 0, kMischenAddiert = 1 };

/** Der Zustand, den der GL-Renderer mit glEnable/glDisable fuehrt */
struct Zustand {
	bool mischen;
	Mischart mischart;
	bool tiefeTest;
	bool tiefeSchreiben;
	GX2CompareFunction tiefeVergleich;
	bool kehren;           // GL_CULL_FACE (Rueckseiten weg)
	bool vorneCW;          // glFrontFace(GL_CW)
	bool stencilTest;
	GX2CompareFunction stencilVergleich;
	GX2StencilFunction stencilBestanden;  // fuer alle drei Faelle gleich, wie in Grim
	uint8 stencilRef;
	bool farbeSchreiben;
	bool alphaWieGl;       // Alpha wie glBlendFuncSeparate(.., ONE, ONE_MINUS_SRC_ALPHA) (Syberia)
};

/** Der Grafikbaustein - es gibt genau einen */
class Schicht {
public:
	bool starten(int breit, int hoch);
	void beenden();

	/** darf jetzt etwas an den Chip? (Vordergrund) */
	bool vorne() const;

	/** eigenen Kontext einschalten, falls SDL ihn inzwischen hatte */
	bool fassen();
	/** nach updateScreen u. ae.: SDL hatte GX2, beim naechsten Mal neu fassen */
	void loslassen() { _gefasst = false; }

	// ---- Zustand wie GL
	Zustand z;
	void zustandGeaendert() { _zustandAlt = true; }

	// ---- Zeichnen
	void programm(Programm *p) { _prog = p; }
	void textur(const Textur *t) { _textur = t; }
	/** zweite Textur: das Tiefenbild des Hintergrunds fuer Grim-Figuren */
	void texturZ(const Textur *t) { _texturZ = t; }
	/** Farbebenen U und V eines Filmbilds (Y liegt in textur) */
	void texturUV(const Textur *u, const Textur *v) { _texturU = u; _texturV = v; }
	void puffer(uint32 nr, const void *daten, uint32 groesse, uint32 schritt);
	void zeichne(GX2PrimitiveMode art, uint32 zahl, uint32 erste = 0);
	void zeichneIdx(GX2PrimitiveMode art, uint32 zahl, const uint16 *idx);

	void loeschen(bool farbe, bool tiefe, bool stencil, uint8 stencilWert = 0xff);

	// ---- fuer den Festfunktions-Nachbau der Syberia-Engine (12.12.2026)
	/** Farbe, mit der loeschen() den Farbpuffer fuellt (Grim: immer 0) */
	void loeschFarbe(float r, float g, float b, float a);
	/** Sichtfenster in Bildpunkten des aktuellen Ziels, y von oben */
	void sicht(int x, int y, int w, int h);
	/** Schere (glScissor), y von oben; aus = ganzes Ziel */
	void schere(bool an, int x, int y, int w, int h);
	int zielBreit() const;
	int zielHoch() const;
	/**
	 * Zweites Zeichenziel mit eigener Tiefe (Schattenbild). Liefert es als
	 * Textur zum Lesen; compMap waehlt die Kanaele (0x00000003 = R,R,R,A
	 * wie GL_LUMINANCE_ALPHA).
	 */
	Textur *nebenzielAnlegen(int breit, int hoch, uint32 compMap);
	void nebenzielWeg();
	/** zwischen Haupt- und Nebenziel wechseln; zurueck macht das Bild lesbar */
	void ziel(bool neben);
	bool imNebenziel() const { return _neben; }
	/** Ausschnitt des aktuellen Ziels (y von oben) an den Anfang einer Textur kopieren */
	void kopiere(Textur *t, int x, int y, int w, int h);
	/** Inhalt einer Textur lesen, RGBA, Zeilen in Speicherfolge, dicht */
	bool texturLesen(const Textur *t, uint8 *rgba);
	/** fertiges Bild ueber SDL zeigen (Umweg: zurueckholen, umrechnen) */
	void nachSdl();
	/** fertiges Bild direkt oder (Bildschirmtastatur offen) ueber SDL zeigen */
	void bildFertig();

	// ---- Speicher
	/** Platz im Ring fuer dieses Bild (64-Byte-ausgerichtet); kopiert daten hinein */
	void *ring(const void *daten, uint32 groesse);
	/** dauerhafter Puffer fuer Ecken/Indizes, Cache schon geleert */
	void *dauer(const void *daten, uint32 groesse);
	void dauerWeg(void *p);
	/** nach dem CPU-Schreiben in einen Dauerpuffer */
	void geschrieben(void *p, uint32 groesse);

	Textur *texturRGBA(const uint8 *rgba, int breit, int hoch, bool wiederholen, bool glatt);
	/** fuer Filmbilder; bpp 4 = RGBA8, bpp 2 = RGB565 wie der Schirm (R in den hohen Bits) */
	/** bpp 1: eine Ebene (R8), etwa Y, U oder V eines Filmbilds */
	Textur *texturLinear(int breit, int hoch, int bpp = 4, bool glatt = false);
	void texturSchreiben(Textur *t, const uint8 *rgba, int breit, int hoch, int pitchBytes);
	void texturWeg(Textur *t);
	/** Stelle vor dem Schreiben sicher, dass der Chip sie nicht mehr liest */
	void freigeben(uint32 benutzt);

	/** GX2DrawDone: danach ist alles gezeichnet, der Ring beginnt von vorn */
	void warten();
	uint32 wartezaehler() const { return _wartezaehler; }

	/** fertiges Bild direkt auf Fernseher/GamePad zeigen (ohne SDL), danach warten */
	bool zeigen(bool tv, bool drc);

	/** Bild in RGBA (oben zuerst) holen - Ausschnitt in Bildpunkten */
	const uint8 *bildHolen(uint32 &pitchPunkte);
	/** Bildpuffer als Textur kopieren (storeDisplay) */
	Textur *bildAlsTextur();

	int breit() const { return _breit; }
	int hoch() const { return _hoch; }

	// Messung
	uint32 _zeichnungen;

private:
	void zustandSetzen();
	void ladeWerte();
	void cache(void *p, uint32 groesse, GX2InvalidateMode art);
	void spaeterFrei(void *p, uint32 groesse);

	GX2ContextState *_kontext;
	void *_farbe;           // GX2ColorBuffer
	void *_tiefe;           // GX2DepthBuffer
	void *_linear;          // GX2Surface fuer das Zurueckholen
	int _breit, _hoch;
	bool _gefasst;
	bool _zustandAlt;
	Programm *_prog, *_progGeladen;
	const Textur *_textur;
	const Textur *_texturZ;
	const Textur *_texturU;
	const Textur *_texturV;
	void texturenBinden();

	uint8 *_ring;
	uint32 _ringGroesse, _ringStand;
	uint32 _wartezaehler;

	struct Frei { void *p; uint32 groesse; };
	Frei *_frei;
	uint32 _anzahlFrei, _maxFrei, _freiBytes;

	void sichtSetzen();
	void *_nebenFarbe, *_nebenTiefe;
	Textur *_nebenTextur;
	bool _neben;
	int _sx, _sy, _sw, _sh;
	bool _schereAn;
	int _scx, _scy, _scw, _sch;
	float _lf[4];

	struct Nachholen { void *p; uint32 groesse; GX2InvalidateMode art; };
	Nachholen _nachholen[64];
	uint32 _anzahlNachholen;
	bool _alleNachholen;
};

extern Schicht g_schicht;

} // End of namespace Gx2
} // End of namespace Grim

#endif
#endif
