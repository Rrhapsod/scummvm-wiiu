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
#include "tetraedge/te/te_3d_texture_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "common/textconsole.h"
#include "graphics/surface.h"

#include "engines/grim/gx2/gx2_schicht.h"
#include "tetraedge/tetraedge.h"
#include "tetraedge/te/te_renderer_gx2.h"

namespace Tetraedge {

using Grim::Gx2::g_schicht;

TeGx2YuvSatz *teGx2YuvNeu(int breit, int hoch) {
	TeGx2YuvSatz *s = new TeGx2YuvSatz;
	s->breit = breit;
	s->hoch = hoch;
	s->verweise = 1;
	// glatt: Filme werden fast immer verkleinert oder vergroessert gezeigt
	s->ebene[0] = g_schicht.texturLinear(breit, hoch, 1, true);
	s->ebene[1] = g_schicht.texturLinear(breit / 2, hoch / 2, 1, true);
	s->ebene[2] = g_schicht.texturLinear(breit / 2, hoch / 2, 1, true);
	if (!s->ebene[0] || !s->ebene[1] || !s->ebene[2]) {
		teGx2YuvLassen(s);
		return nullptr;
	}
	return s;
}

void teGx2YuvHalten(TeGx2YuvSatz *s) {
	if (s)
		s->verweise++;
}

void teGx2YuvLassen(TeGx2YuvSatz *s) {
	if (!s || --s->verweise > 0)
		return;
	TeRendererGX2 *r = TeRendererGX2::gx2();
	for (int i = 0; i < 3; i++) {
		if (!s->ebene[i])
			continue;
		if (r)
			r->vergiss(s->ebene[i]);
		g_schicht.texturWeg(s->ebene[i]);   // gibt erst frei, wenn der Chip fertig ist
	}
	delete s;
}

Te3DTextureGX2::Te3DTextureGX2() : _tex(nullptr), _yuv(nullptr), _kopfueber(false) {
	create();
}

Te3DTextureGX2::~Te3DTextureGX2() {
	destroy();
}

void Te3DTextureGX2::bind() const {
	TeRenderer *renderer = g_engine->getRenderer();
	if (_yuv)
		TeRendererGX2::gx2()->bindeYuv(_yuv->ebene[0], _yuv->ebene[1], _yuv->ebene[2]);
	else
		TeRendererGX2::gx2()->bindeTextur(_tex, _kopfueber);
	renderer->setMatrixMode(TeRenderer::MM_GL_TEXTURE);
	renderer->loadMatrix(_matrix);
	renderer->loadCurrentMatrixToGL();
	renderer->setMatrixMode(TeRenderer::MM_GL_MODELVIEW);
}

void Te3DTextureGX2::copyCurrentRender(uint xoffset, uint yoffset, uint x, uint y) {
	_matrix.setToIdentity();
	const TeVector3f32 texScale((float)_width / _texWidth, (float)_height / _texHeight, 1.0);
	_matrix.scale(texScale);
	const TeVector3f32 offset((float)_leftBorder / _width, (float)_btmBorder / _height, 0.0);
	_matrix.translate(offset);
	const TeVector3f32 borderScale(
			1.0 - (float)(_rightBorder + _leftBorder) / (float)_width,
			1.0 - (float)(_topBorder + _btmBorder) / (float)_height, 1.0);
	_matrix.scale(borderScale);
	// Der Chip legt Zeile 0 oben ab, GL unten: beim Zeichnen kehrt der Shader t um
	_kopfueber = true;
	bind();
	if (!_tex || xoffset || yoffset) {
		if (xoffset || yoffset)
			warning("Te3DTextureGX2::copyCurrentRender mit Versatz %u/%u nicht nachgebaut", xoffset, yoffset);
		return;
	}
	int h = g_schicht.zielHoch();
	g_schicht.kopiere(_tex, x, h - (int)y - (int)_texHeight, _texWidth, _texHeight);
}

void Te3DTextureGX2::writeTo(Graphics::Surface &surf) {
	Graphics::Surface fullTex;
	fullTex.create(_texWidth, _texHeight, Graphics::PixelFormat::createFormatRGBA32());
	if (!_tex || !g_schicht.texturLesen(_tex, (uint8 *)fullTex.getPixels()))
		memset(fullTex.getPixels(), 0, fullTex.pitch * fullTex.h);
	else if (_kopfueber)
		fullTex.flipVertical(Common::Rect(fullTex.w, fullTex.h));  // wie GL: Zeile 0 unten
	surf.create(_width, _height, fullTex.format);
	surf.copyRectToSurface(fullTex, 0, 0, Common::Rect(MIN<int>(_width, fullTex.w), MIN<int>(_height, fullTex.h)));
	fullTex.free();
}

void Te3DTextureGX2::create() {
	_flipY = false;
	_leftBorder = _btmBorder = _texWidth = _texHeight = 0;
	_rightBorder = _topBorder = _width = _height = 0;
	_hasAlpha = false;
	_loaded = false;
	_createdTexture = true;
}

void Te3DTextureGX2::destroy() {
	TeRendererGX2 *r = TeRendererGX2::gx2();
	if (_tex) {
		if (r)
			r->vergiss(_tex);
		g_schicht.texturWeg(_tex);
		_tex = nullptr;
	}
	teGx2YuvLassen(_yuv);
	_yuv = nullptr;
	_createdTexture = false;
	_loaded = false;
}

void Te3DTextureGX2::forceTexData(uint gltexture, uint xsize, uint ysize) {
	warning("Te3DTextureGX2::forceTexData ist nicht nachgebaut");
}

bool Te3DTextureGX2::load(const TeImage &img) {
	setAccessName(img.getAccessName().append(".3dtex"));

	_width = img.w;
	_height = img.h;
	_hasAlpha = img.format.aBits() > 0;

	_flipY = true;
	_leftBorder = 0;
	_btmBorder = 0;
	_rightBorder = 0;
	_topBorder = 0;
	_kopfueber = false;

	// Der Chip kann jede Groesse: keine Zweierpotenz wie bei GL (optimisedSize)
	_texWidth = _width;
	_texHeight = _height;

	if (_tex) {
		TeRendererGX2::gx2()->vergiss(_tex);
		g_schicht.texturWeg(_tex);
		_tex = nullptr;
	}
	teGx2YuvLassen(_yuv);
	_yuv = nullptr;
	if (img._gx2Yuv) {
		// Filmbild: liegt schon auf dem Chip (TeTheora), nur festhalten
		_yuv = (TeGx2YuvSatz *)img._gx2Yuv;
		teGx2YuvHalten(_yuv);
	} else if (img.format == Graphics::PixelFormat::createFormatRGBA32() && img.w > 0 && img.h > 0) {
		const uint8 *q = (const uint8 *)img.getPixels();
		uint8 *dicht = nullptr;
		if (_alphaOnly || img.pitch != img.w * 4) {
			dicht = (uint8 *)malloc((size_t)img.w * img.h * 4);
			for (int y = 0; y < img.h; y++) {
				const uint32 *z = (const uint32 *)(q + (size_t)y * img.pitch);
				uint32 *d = (uint32 *)(dicht + (size_t)y * img.w * 4);
				for (int x = 0; x < img.w; x++) {
					if (_alphaOnly) {
						// wie bei GL: Rot in alle vier Kanaele (nur Alpha zaehlt)
						byte a, r, g, b;
						img.format.colorToARGB(z[x], a, r, g, b);
						d[x] = img.format.ARGBToColor(r, r, r, r);
					} else {
						d[x] = z[x];
					}
				}
			}
			q = dicht;
		}
		_tex = g_schicht.texturRGBA(q, img.w, img.h, false, true);
		free(dicht);
	} else {
		warning("Te3DTexture::load can't send image format %s to GX2.", img.format.toString().c_str());
	}

	_matrix.setToIdentity();
	_matrix.scale(TeVector3f32((float)_width / _texWidth, (float)_height / _texHeight, 1.0f));
	_matrix.translate(TeVector3f32((float)_leftBorder / _width, (float)_btmBorder / _height, 0.0f));
	_matrix.scale(TeVector3f32(1.0 - (float)(_rightBorder + _leftBorder) / _width,
					1.0 - (float)(_topBorder + _btmBorder) / _height, 1.0f));
	if (_flipY) {
		_matrix.translate(TeVector3f32(0.0f, 1.0f, 0.0f));
		_matrix.scale(TeVector3f32(1.0f, -1.0f, 1.0f));
	}
	_loaded = true;
	return true;
}

/*static*/
void Te3DTextureGX2::unbind() {
	TeRenderer *renderer = g_engine->getRenderer();
	renderer->setMatrixMode(TeRenderer::MM_GL_TEXTURE);
	renderer->loadIdentityMatrix();
	renderer->loadCurrentMatrixToGL();
	TeRendererGX2::gx2()->bindeTextur(nullptr, false);
	renderer->setMatrixMode(TeRenderer::MM_GL_MODELVIEW);
}

bool Te3DTextureGX2::unload() {
	if (_tex) {
		TeRendererGX2::gx2()->vergiss(_tex);
		g_schicht.texturWeg(_tex);
		_tex = nullptr;
	}
	teGx2YuvLassen(_yuv);
	_yuv = nullptr;
	_loaded = false;
	return true;
}

void Te3DTextureGX2::update(const TeImage &img, uint xoff, uint yoff) {
	if (!img.w || !img.h)
		return;
	setAccessName(img.getAccessName().append(".3dtex"));
	if (!xoff && !yoff && img.w == (int)_width && img.h == (int)_height) {
		load(img);
		return;
	}
	static bool gemeldet = false;
	if (!gemeldet) {
		warning("Te3DTextureGX2::update fuer Ausschnitte ist nicht nachgebaut");
		gemeldet = true;
	}
}

} // end namespace Tetraedge

#endif
