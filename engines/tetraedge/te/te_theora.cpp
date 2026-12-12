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

#include "common/file.h"

#include "video/theora_decoder.h"

#include "tetraedge/te/te_theora.h"
#if defined(TETRAEDGE_GX2)
#include "engines/grim/gx2/gx2_schicht.h"
#include "tetraedge/te/te_3d_texture_gx2.h"
#endif

namespace Tetraedge {

TeTheora::TeTheora() : _hitEnd(false) {
	_decoder = new Video::TheoraDecoder();
#if defined(TETRAEDGE_GX2)
	_rohYuv = false;
	_yuvSatz[0] = _yuvSatz[1] = nullptr;
	_yuvNaechster = 0;
#endif
}

TeTheora::~TeTheora() {
#if defined(TETRAEDGE_GX2)
	yuvSaetzeWeg();
#endif
	delete _decoder;
}

#if defined(TETRAEDGE_GX2)
void TeTheora::yuvSaetzeWeg() {
	for (int i = 0; i < 2; i++) {
		teGx2YuvLassen(_yuvSatz[i]);
		_yuvSatz[i] = nullptr;
	}
}

bool TeTheora::yuvHochladen(TeImage &imgout) {
	const byte *y, *u, *v;
	int yPitch, uvPitch;
	if (!_decoder->rohYuv(y, u, v, yPitch, uvPitch))
		return false;
	const int breit = _decoder->getWidth(), hoch = _decoder->getHeight();
	TeGx2YuvSatz *&satz = _yuvSatz[_yuvNaechster];
	if (satz && (satz->breit != breit || satz->hoch != hoch)) {
		teGx2YuvLassen(satz);
		satz = nullptr;
	}
	if (!satz)
		satz = teGx2YuvNeu(breit, hoch);
	if (!satz)
		return false;
	// texturSchreiben wartet, falls der Chip diesen Satz noch zeigt
	Grim::Gx2::g_schicht.texturSchreiben(satz->ebene[0], y, breit, hoch, yPitch);
	Grim::Gx2::g_schicht.texturSchreiben(satz->ebene[1], u, breit / 2, hoch / 2, uvPitch);
	Grim::Gx2::g_schicht.texturSchreiben(satz->ebene[2], v, breit / 2, hoch / 2, uvPitch);
	imgout._gx2Yuv = satz;
	_yuvNaechster ^= 1;
	return true;
}
#endif

/*static*/
bool TeTheora::matchExtension(const Common::String &extn) {
	return extn == "ogv";
}

bool TeTheora::load(const TetraedgeFSNode &node) {
	_loadedNode = node;
	if (!_decoder->loadStream(node.createReadStream()))
		return false;
	_decoder->setOutputPixelFormat(Graphics::PixelFormat::createFormatRGBA32());
#if defined(TETRAEDGE_GX2)
	// Die Farben rechnet der Grafikchip; bei anderen Formaten als 4:2:0 wie bisher
	_rohYuv = teGx2Aktiv() && _decoder->setRohYuv(true);
#endif
	return true;
}

uint TeTheora::width() {
	return _decoder->getWidth();
}

uint TeTheora::height() {
	return _decoder->getHeight();
}

int TeTheora::nbFrames() {
	return _decoder->getFrameCount();
}

Graphics::PixelFormat TeTheora::pixelFormat() {
	return _decoder->getPixelFormat();
}

void TeTheora::setLeftBorderSize(uint val) {
	error("TODO: Implement TeTheora::setLeftBorderSize");
}

uint TeTheora::leftBorderSize() {
	error("TODO: Implement TeTheora::leftBorderSize");
}

void TeTheora::setRightBorderSize(uint val) {
	error("TODO: Implement TeTheora::setRightBorderSize");
}

uint TeTheora::rightBorderSize() {
	error("TODO: Implement TeTheora::rightBorderSize");
}

void TeTheora::setBottomBorderSize(uint val) {
	error("TODO: Implement TeTheora::setBottomBorderSize");
}

uint TeTheora::bottomBorderSize() {
	error("TODO: Implement TeTheora::bottomBorderSize");
}

void TeTheora::setTopBorderSize(uint val) {
	error("TODO: Implement TeTheora::setTopBorderSize");
}

uint TeTheora::topBorderSize() {
	error("TODO: Implement TeTheora::topBorderSize");
}

float TeTheora::frameRate() {
	return _decoder->getFrameRate().toDouble();
}

bool TeTheora::update(uint i, TeImage &imgout) {
	if (!_decoder->isPlaying())
		_decoder->start();

	if (_decoder->getCurFrame() > (int)i && _loadedNode.exists()) {
		// rewind.. no good way to do that, but it should
		// only happen on loop.
		load(_loadedNode);
		_decoder->start();
	}

#if defined(TETRAEDGE_GX2)
	if (_rohYuv) {
		// Wie unten, nur ohne RGBA: dekodiert wird jedes Bild, auf den Chip
		// kommt allein das letzte
		const int vorher = _decoder->getCurFrame();
		while (_decoder->getCurFrame() <= (int)i && !_decoder->endOfVideo())
			_decoder->decodeNextFrame();
		_hitEnd = _decoder->endOfVideo();
		if (_decoder->getCurFrame() != vorher)
			return yuvHochladen(imgout);
		if (_hitEnd && _loadedNode.exists()) {
			load(_loadedNode);
			_decoder->decodeNextFrame();
			return yuvHochladen(imgout);
		}
		return false;
	}
#endif
	const Graphics::Surface *frame = nullptr;
	while (_decoder->getCurFrame() <= (int)i && !_decoder->endOfVideo())
		frame = _decoder->decodeNextFrame();

	_hitEnd = _decoder->endOfVideo();

	if (frame && frame->getPixels()) {
		//debug("TeTheora: %s %ld", _path.toString().c_str(), i);
		imgout.copyFrom(*frame);
		return true;
	} else if (_hitEnd && _loadedNode.exists()) {
		// Loop to the start.
		load(_loadedNode);
		frame = _decoder->decodeNextFrame();
		if (frame) {
			imgout.copyFrom(*frame);
			return true;
		}
	}
	return false;
}

bool TeTheora::isAtEnd() {
	return _hitEnd;
}

void TeTheora::setColorKeyActivated(bool val) {
	error("TODO: Implement TeTheora::setColorKeyActivated");
}

void TeTheora::setColorKey(const TeColor &col) {
	error("TODO: Implement TeTheora::setColorKey");
}

void TeTheora::setColorKeyTolerence(float val) {
	error("TODO: Implement TeTheora::setColorKeyTolerence");
}

} // end namespace Tetraedge
