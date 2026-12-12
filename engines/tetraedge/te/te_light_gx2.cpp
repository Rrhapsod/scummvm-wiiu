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
#include "tetraedge/te/te_light_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "tetraedge/tetraedge.h"
#include "tetraedge/te/te_color.h"
#include "tetraedge/te/te_renderer_gx2.h"

namespace Tetraedge {

// Wie TeLightOpenGL, nur dass der Zustand im Renderer liegt (glLight*)

TeLightGX2::TeLightGX2() {
}

void TeLightGX2::disable(uint lightno) {
	if (lightno < 8)
		TeRendererGX2::gx2()->_licht[lightno].an = false;
}

void TeLightGX2::enable(uint lightno) {
	if (lightno >= 8)
		return;
	TeRendererGX2::gx2()->_licht[lightno].an =
		!(_colDiffuse.r() == 0 && _colDiffuse.g() == 0 && _colDiffuse.b() == 0);
}

/*static*/
void TeLightGX2::disableAll() {
	TeRendererGX2::gx2()->_lichtAn = false;
}

/*static*/
void TeLightGX2::enableAll() {
	TeRendererGX2::gx2()->_lichtAn = true;
}

void TeLightGX2::draw(TeCamera &camera) {
	error("TODO: Finish TeLight::draw");
}

void TeLightGX2::update(uint lightno) {
	if (lightno >= 8)
		error("Invalid light no %d", lightno);
	TeRendererGX2 *r = TeRendererGX2::gx2();
	TeRendererGX2::Licht &l = r->_licht[lightno];
	// GL bringt Lage und Richtung beim Setzen mit der jetzigen Modelview in den Augenraum
	const TeMatrix4x4 &mv = r->glMatrix(TeRenderer::MM_GL_MODELVIEW);

	l.amb[0] = _colAmbient.r() / 255.0f;
	l.amb[1] = _colAmbient.g() / 255.0f;
	l.amb[2] = _colAmbient.b() / 255.0f;
	l.amb[3] = 1.0f;
	l.diff[0] = _colDiffuse.r() / 255.0f;
	l.diff[1] = _colDiffuse.g() / 255.0f;
	l.diff[2] = _colDiffuse.b() / 255.0f;
	l.diff[3] = 1.0f;

	// WORKAROUND wie bei OpenGL: Syberia CitStation/31130 hat ein Schattenlicht
	// mit (4, 0, 0), das sonst alles verdunkelt.
	if (l.diff[0] < 0.02f && l.diff[1] < 0.02f && l.diff[2] < 0.02f)
		l.an = false;

	l.spec[0] = _colSpecular.r() / 255.0f;
	l.spec[1] = _colSpecular.g() / 255.0f;
	l.spec[2] = _colSpecular.b() / 255.0f;
	l.spec[3] = 1.0f;

	if (_type == LightTypeSpot || _type == LightTypePoint) {
		const float p[4] = { _position3d.x(), _position3d.y(), _position3d.z(), 1.0f };
		for (int i = 0; i < 4; i++)
			l.pos[i] = mv(i, 0) * p[0] + mv(i, 1) * p[1] + mv(i, 2) * p[2] + mv(i, 3) * p[3];
		l.att[0] = _constAtten;
		l.att[1] = _linearAtten;
		l.att[2] = _quadraticAtten;
	}

	if (_type == LightTypeDirectional) {
		const TeVector3f32 d = directionVector();
		for (int i = 0; i < 3; i++)
			l.pos[i] = mv(i, 0) * d.x() + mv(i, 1) * d.y() + mv(i, 2) * d.z();
		l.pos[3] = 0.0f;
	}

	if (_type == LightTypeSpot) {
		const TeVector3f32 d = directionVector();
		for (int i = 0; i < 3; i++)
			l.dir[i] = mv(i, 0) * d.x() + mv(i, 1) * d.y() + mv(i, 2) * d.z();
		l.dir[3] = 0.0f;
		l.kegelGrad = (_cutoff * 180.0f) / M_PI;
		// Den Exponenten setzt nur Syberia 1
		if (g_engine->gameType() == TetraedgeEngine::kSyberia)
			l.exponent = _exponent;
	} else {
		l.kegelGrad = 180.0f;
	}
}

/*static*/
void TeLightGX2::updateGlobal() {
	TeRendererGX2::gx2()->updateGlobalLight();
}

} // end namespace Tetraedge

#endif
