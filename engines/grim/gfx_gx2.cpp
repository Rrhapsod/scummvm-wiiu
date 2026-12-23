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

// GX2 renderer for the Grim engine, a port of GfxOpenGLS. Differences from it
// are explained where they occur.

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

#include <SDL.h>

namespace Grim {

using Gx2::Attribute;
using Gx2::Program;
using Gx2::GpuTexture;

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

static void setMatrix(Program *p, const char *name, const Math::Matrix4 &m) {
	// Like glUniformMatrix4fv(..., GL_FALSE, m.getData()): passed through as is
	p->setUniform(name, m.getData(), 16);
}

struct GX2TextUserData {
	float *data;
	uint32 characters;
	Color color;
	GpuTexture *texture;
	// TTF font (Remastered): one rendered image per line
	GpuTexture **lineTextures;
	int numLines;
};

// Grim mesh: all faces as triangles (position 3, texcoord 2, normal 3)
struct GX2ModelUserData {
	float *data;
	uint32 size;
};

struct GX2FontUserData {
	int size;
	GpuTexture *texture;
};

struct GX2EMIModelUserData {
	float *verts; // 3 per vertex, rewritten each frame (updateEMIModel)
	float *normals; // 3 per vertex, rewritten each frame
	float *tex; // 2 per vertex
	float *colors; // 4 per vertex, as floats to avoid GX2's byte order
	uint32 count;
	uint32 lastUsed;
};

struct GX2ShadowUserData {
	float *verts;
	uint16 *idx;
	uint32 numVerts;
	uint32 numTriangles;
};

struct GX2BitmapUserData {
	float *texc;
	uint32 size;
};

// Matrix helpers as in gfx_opengl_shaders.cpp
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

GfxGX2::GfxGX2() : _g(Gx2::g_layer) {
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
	_zBufPixels = nullptr;
	_zUnchanged = true;
	_zDirty = false;
	_zBufWidth = _zBufHeight = 0;
	_zFlip = 0.0f;
	_texturedQuad = nullptr;
	_quadEBO = nullptr;

	float div = 6.0f;
	_overworldProjMatrix = gx2FrustumMatrix(-1.f / div, 1.f / div, -0.75f / div, 0.75f / div, 1.0f / div, 3276.8f);
}

GfxGX2::~GfxGX2() {
	releaseMovieFrame();
	for (unsigned int i = 0; i < _numSpecialtyTextures; i++)
		destroyTexture(&_specialtyTextures[i]);
	delete[] _lights;
	_g.destroyTexture(_emergTexture);
	_g.destroyTexture(_storedDisplay);
	_storedSurface.free();
	_g.waitForGpu();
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
	_g.destroyTexture(_zBufTex);
	delete[] _zBufPixels;
	_g.freeStatic(_texturedQuad);
	_g.freeStatic(_quadEBO);
	_g.shutdown();
}

void GfxGX2::setupScreen(int screenW, int screenH) {
	_screenWidth = screenW;
	_screenHeight = screenH;
	_scaleW = _screenWidth / (float)_gameWidth;
	_scaleH = _screenHeight / (float)_gameHeight;

	CursorMan.showMouse(false);

	if (!_g.init(screenW, screenH))
		error("GX2: cannot start the renderer");

	static const Attribute quadAttribs[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		{ "texcoord", 0, 8, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
	};
	static const Attribute pos2Attribs[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
	};
	static const Attribute pos3Attribs[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
	};
	static const Attribute actorAttribs[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "texcoord", 1, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		{ "color",    2, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32 },
	};
	static const Attribute actorLightAttribs[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "texcoord", 1, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		{ "color",    2, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32 },
		{ "normal",   3, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
	};
	static const Attribute sprite[] = {
		{ "position", 0, 0,  GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "texcoord", 0, 12, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
	};
	_backgroundProgram = Program::load("background", gx2_background_gsh, quadAttribs, 2);
	_smushProgram = Program::load("smush", gx2_smush_gsh, quadAttribs, 2);
	_textProgram = Program::load("text", gx2_text_gsh, quadAttribs, 2);
	_emergProgram = Program::load("emerg", gx2_emerg_gsh, quadAttribs, 2);
	if (g_grim->getGameType() == GType_GRIM) {
		// Grim uses GrimVertex (position 3, texcoord 2, normal 3). The vertex
		// color is always white in GL and is dropped. Sprites use the actor
		// program with a stride of 20 bytes.
		static const Attribute grimActorAttribs[] = {
			{ "position", 0, 0,  GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
			{ "texcoord", 0, 12, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		};
		static const Attribute grimActorLightAttribs[] = {
			{ "position", 0, 0,  GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
			{ "texcoord", 0, 12, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
			{ "normal",   0, 20, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		};
		_actorProgram = Program::load("grim_actor", gx2_grim_actor_gsh, grimActorAttribs, 2);
		_actorLightsProgram = Program::load("grim_actorlights", gx2_grim_actorlights_gsh, grimActorLightAttribs, 3);
		_spriteProgram = Program::load("gsprite", gx2_grim_actor_gsh, grimActorAttribs, 2);
		_dimProgram = Program::load("grim_dim", gx2_grim_dim_gsh, quadAttribs, 2);
	} else {
		_actorProgram = Program::load("actor", gx2_actor_gsh, actorAttribs, 3);
		_actorLightsProgram = Program::load("actorlights", gx2_actorlights_gsh, actorLightAttribs, 4);
		_spriteProgram = Program::load("sprite", gx2_sprite_gsh, sprite, 2);
	}
	_primitiveProgram = Program::load("prim", gx2_prim_gsh, pos2Attribs, 1);
	_shadowPlaneProgram = Program::load("shadowplane", gx2_shadowplane_gsh, pos3Attribs, 1);
	_dimPlaneProgram = Program::load("dimplane", gx2_dimplane_gsh, pos2Attribs, 1);
	if (!_backgroundProgram || !_smushProgram || !_textProgram || !_emergProgram || !_actorProgram ||
	    !_actorLightsProgram || !_spriteProgram || !_primitiveProgram || !_shadowPlaneProgram || !_dimPlaneProgram)
		error("GX2: shaders are missing");

	_texturedQuad = (float *)_g.allocStatic(textured_quad, sizeof(textured_quad));
	uint16 idx[6 * 1000];
	uint16 start = 0;
	for (uint16 *p = idx; p < &idx[6 * 1000]; p += 6) {
		p[0] = p[3] = start++;
		p[1] = start++;
		p[2] = p[4] = start++;
		p[5] = start++;
	}
	_quadEBO = (uint16 *)_g.allocStatic(idx, sizeof(idx));

	_g.state.blendType = Gx2::kBlendNormal;
	if (g_grim->getGameType() == GType_MONKEY4) {
		// GL_LEQUAL, so that several faces on the same vertices (color map
		// first, then texture) pass the depth test
		_g.state.depthFunc = GX2_COMPARE_FUNC_LEQUAL;
	}
	if (g_grim->getGameType() == GType_GRIM) {
		// As in setupZBuffer: power of two, with the 640x480 game screen at the
		// top left. Point sampling instead of GL_LINEAR, because averaging the
		// bytes of two depths gives no meaningful depth.
		_zBufWidth = nextHigher2(_gameWidth);
		_zBufHeight = nextHigher2(_gameHeight);
		_zBufPixels = new uint8[_zBufWidth * _zBufHeight * 4];
		memset(_zBufPixels, 0xff, _zBufWidth * _zBufHeight * 4);
		_zBufTex = _g.createLinearTexture(_zBufWidth, _zBufHeight, 4);
		_g.updateTexture(_zBufTex, _zBufPixels, _zBufWidth, _zBufHeight, _zBufWidth * 4);
		uploadZBuffer();
		_g.setDepthTexture(_zBufTex);
		// Direction of gl_FragCoord.y, switchable for testing
		_zFlip = (ConfMan.hasKey("gx2_zflip") && ConfMan.getBool("gx2_zflip")) ? 1.0f : 0.0f;
		Program *actorPrograms[] = { _actorProgram, _actorLightsProgram, _spriteProgram };
		for (int i = 0; i < 3; i++) {
			actorPrograms[i]->setUniform2("texcropZBuf", _gameWidth / (float)_zBufWidth, _gameHeight / (float)_zBufHeight);
			actorPrograms[i]->setUniform2("screenSize", (float)_screenWidth, (float)_screenHeight);
			actorPrograms[i]->setUniform1("zFlip", _zFlip);
		}
	}

	_g.state.depthTest = false;
	_g.stateChanged();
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
	_g.clear(true, true, false);
}

void GfxGX2::clearDepthBuffer() {
	_g.clear(false, true, false);
}

// Present directly instead of through SDL (gx2_direct, on by default). Going
// through SDL costs 34 ms per frame for the readback, the RGB565 conversion and
// three CPU copies.
static bool directPresent() {
	return !ConfMan.hasKey("gx2_direct") || ConfMan.getBool("gx2_direct");
}

void gx2PresentViaSdl(GfxBase *gfx) {
	if (gfx && !strcmp(gfx->getVideoDeviceName(), "GX2 Renderer") && directPresent())
		static_cast<GfxGX2 *>(gfx)->presentViaSdl();
}

void GfxGX2::presentViaSdl() {
	_g.presentViaSdl();
}

void GfxGX2::flipBuffer(bool opportunistic) {
	if (!opportunistic) {
		if (_zUnchanged && _zCurrent.size() != _zPrev.size()) {
			// Fewer depth bitmaps than before: replay the sequence as GL would
			for (uint i = 0; i < _zCurrent.size(); i++)
				writeZBitmap(_zCurrent[i]);
		}
		_zPrev = _zCurrent;
		_zCurrent.clear();
		_zUnchanged = true;
	}
	if (opportunistic && directPresent() && !keyboardOpen()) {
		// SDL has nothing new to show, and its updateScreen would put an old
		// frame on top of ours.
		return;
	}
	if (opportunistic) {
		// Like TinyGL: only refresh the cursor and the menu
		g_system->updateScreen();
		_g.release();
		return;
	}
	_g.endFrame();
}

// SDL draws the Wii U software keyboard only in its own present. While it is
// open, frames go through SDL. Otherwise it is invisible but takes all input.
bool GfxGX2::keyboardOpen() {
	SDL_Window *w = SDL_GetWindowFromID(1);
	return w && SDL_IsScreenKeyboardShown(w);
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
	_currentActor = actor;
	_g.state.depthTest = true;

	Math::Matrix4 viewMatrix = _viewMatrix;
	viewMatrix.transpose();

	Program *shaders[] = { _spriteProgram, _actorProgram, _actorLightsProgram };

	if (g_grim->getGameType() == GType_MONKEY4) {
		_g.state.cull = true;
		_g.state.frontCW = true;

		if (actor->isInOverworld())
			viewMatrix = Math::Matrix4();

		const Math::Matrix4 &viewRot = _currentRot;
		Math::Matrix4 modelMatrix = actor->getFinalMatrix();

		Math::Matrix4 normalMatrix = viewMatrix * modelMatrix;
		normalMatrix.invertAffineOrthonormal();
		modelMatrix.transpose();

		for (int i = 0; i < 3; i++) {
			setMatrix(shaders[i], "modelMatrix", modelMatrix);
			if (actor->isInOverworld()) {
				setMatrix(shaders[i], "viewMatrix", viewMatrix);
				setMatrix(shaders[i], "projMatrix", _overworldProjMatrix);
				shaders[i]->setUniform3("cameraPos", 0.0f, 0.0f, 0.0f);
			} else {
				setMatrix(shaders[i], "viewMatrix", viewRot);
				setMatrix(shaders[i], "projMatrix", _projMatrix);
				shaders[i]->setUniform3("cameraPos", _currentPos.x(), _currentPos.y(), _currentPos.z());
			}
			setMatrix(shaders[i], "normalMatrix", normalMatrix);
			shaders[i]->setUniform1("useVertexAlpha", 0.0f);
			shaders[i]->setUniform4("uniformColor", 1.0f, 1.0f, 1.0f, actor->getEffectiveAlpha());
			shaders[i]->setUniform1("alphaRef", 0.0f);
			shaders[i]->setUniform1("meshAlpha", 1.0f);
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
			setMatrix(shaders[i], "modelMatrix", modelMatrix);
			setMatrix(shaders[i], "viewMatrix", _viewMatrix);
			setMatrix(shaders[i], "projMatrix", _projMatrix);
			setMatrix(shaders[i], "extraMatrix", extraMatrix);
			shaders[i]->setUniform1("hasZBuffer", hasZBuffer ? 1.0f : 0.0f);
			shaders[i]->setUniform1("alphaRef", 0.5f);
		}
		uploadZBuffer();
		_g.setDepthTexture(_zBufTex);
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
		const Math::Vector3d &shadowLight = _currentShadowArray->pos;
		const Math::Vector3d &planePoint = shadowSector->getVertices()[0];

		for (int i = 0; i < 3; i++) {
			shaders[i]->setUniform1("shadowActive", 1.0f);
			shaders[i]->setUniform3("shadowColor", color.x(), color.y(), color.z());
			shaders[i]->setUniform3("shadowLight", shadowLight.x(), shadowLight.y(), shadowLight.z());
			shaders[i]->setUniform3("shadowPoint", planePoint.x(), planePoint.y(), planePoint.z());
			shaders[i]->setUniform3("shadowNormal", normal.x(), normal.y(), normal.z());
		}

		_g.state.depthWrite = false;
		_g.state.blend = false;
		// GfxOpenGLS enables GL_POLYGON_OFFSET_FILL here but never calls
		// glPolygonOffset, so it has no effect.
	} else {
		for (int i = 0; i < 3; i++)
			shaders[i]->setUniform1("shadowActive", 0.0f);
	}
	_g.stateChanged();

	_actorLightsProgram->setUniform1("hasAmbient", _hasAmbientLight ? 1.0f : 0.0f);
	if (_lightsEnabled) {
		float data[4][8 * 4];
		for (int i = 0; i < _maxLights; ++i) {
			const GX2Light &l = _lights[i];

			Math::Vector4d tmp = viewMatrix * l._position;
			data[0][4 * i + 0] = tmp.x();
			data[0][4 * i + 1] = tmp.y();
			data[0][4 * i + 2] = tmp.z();
			data[0][4 * i + 3] = tmp.w();

			Math::Vector4d direction = l._direction;
			direction.w() = 0.0;
			viewMatrix.transformVector(&direction);
			direction.w() = l._direction.w();
			data[1][4 * i + 0] = direction.x();
			data[1][4 * i + 1] = direction.y();
			data[1][4 * i + 2] = direction.z();
			data[1][4 * i + 3] = direction.w();

			data[2][4 * i + 0] = l._color.x();
			data[2][4 * i + 1] = l._color.y();
			data[2][4 * i + 2] = l._color.z();
			data[2][4 * i + 3] = l._color.w();

			data[3][4 * i + 0] = l._params.x();
			data[3][4 * i + 1] = l._params.y();
			data[3][4 * i + 2] = l._params.z();
			data[3][4 * i + 3] = l._params.w();
		}
		_actorLightsProgram->setUniformArray("lightsPosition", data[0], _maxLights);
		_actorLightsProgram->setUniformArray("lightsDirection", data[1], _maxLights);
		_actorLightsProgram->setUniformArray("lightsColor", data[2], _maxLights);
		_actorLightsProgram->setUniformArray("lightsParams", data[3], _maxLights);
	}
}

void GfxGX2::finishActorDraw() {
	_currentActor = nullptr;
	if (g_grim->getGameType() == GType_MONKEY4) {
		_g.state.cull = false;
		_g.stateChanged();
	}
}

void GfxGX2::setShadow(Shadow *shadow) {
	_currentShadowArray = shadow;
}

void GfxGX2::drawShadowPlanes() {
	_g.state.colorWrite = false;
	_g.state.depthWrite = false;
	_g.clear(false, false, true, 0xff);

	_g.state.stencilTest = true;
	_g.state.stencilFunc = GX2_COMPARE_FUNC_ALWAYS;
	_g.state.stencilRef = 1;
	_g.state.stencilOp = GX2_STENCIL_FUNCTION_REPLACE;
	_g.stateChanged();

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
		sud->verts = (float *)_g.allocStatic(vertBuf, 3 * numVertices * sizeof(float));
		sud->idx = (uint16 *)_g.allocStatic(idxBuf, 3 * numTriangles * sizeof(uint16));
		delete[] vertBuf;
		delete[] idxBuf;
	}

	const GX2ShadowUserData *sud = (GX2ShadowUserData *)_currentShadowArray->userData;
	setMatrix(_shadowPlaneProgram, "projMatrix", _projMatrix);
	setMatrix(_shadowPlaneProgram, "viewMatrix", _viewMatrix);
	_g.setProgram(_shadowPlaneProgram);
	_g.setBuffer(0, sud->verts, sud->numVerts * 12, 12);
	_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 3 * sud->numTriangles, sud->idx);

	_g.state.colorWrite = true;
	_g.state.stencilFunc = GX2_COMPARE_FUNC_EQUAL;
	_g.state.stencilOp = GX2_STENCIL_FUNCTION_KEEP;
	_g.stateChanged();
}

void GfxGX2::setShadowMode() {
	GfxBase::setShadowMode();
}

void GfxGX2::clearShadowMode() {
	GfxBase::clearShadowMode();
	_g.state.stencilTest = false;
	_g.state.depthWrite = true;
	_g.stateChanged();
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
		_g.freeStatic(sud->verts);
		_g.freeStatic(sud->idx);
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
	// If the model was already drawn in this frame, the GPU may still read the
	// old vertices.
	_g.waitIfInUse(mud->lastUsed);
	memcpy(mud->verts, model->_drawVertices, mud->count * 3 * sizeof(float));
	memcpy(mud->normals, model->_drawNormals, mud->count * 3 * sizeof(float));
	_g.flushStatic(mud->verts, mud->count * 3 * sizeof(float));
	_g.flushStatic(mud->normals, mud->count * 3 * sizeof(float));
}

void GfxGX2::drawEMIModelFace(const EMIModel *model, const EMIMeshFace *face) {
	if (face->_flags & EMIMeshFace::kAlphaBlend || face->_flags & EMIMeshFace::kUnknownBlend) {
		_g.state.blend = true;
		_g.stateChanged();
	}
	GX2EMIModelUserData *mud = (GX2EMIModelUserData *)model->_userData;
	if (!mud || !face->_indicesEBO)
		return;
	Program *actorShader;
	if ((face->_flags & EMIMeshFace::kNoLighting || isShadowModeActive()) ? false : _lightsEnabled)
		actorShader = _actorLightsProgram;
	else
		actorShader = _actorProgram;
	bool textured = face->_hasTexture && !_currentShadowArray;
	actorShader->setUniform1("textured", textured ? 1.0f : 0.0f);
	actorShader->setUniform1("useVertexAlpha", (_selectedTexture && _selectedTexture->_hasAlpha) ? 1.0f : 0.0f);
	actorShader->setUniform1("meshAlpha", (model->_meshAlphaMode == Actor::AlphaReplace) ? model->_meshAlpha : 1.0f);

	_g.setProgram(actorShader);
	_g.setBuffer(0, mud->verts, mud->count * 12, 12);
	_g.setBuffer(1, mud->tex, mud->count * 8, 8);
	_g.setBuffer(2, mud->colors, mud->count * 16, 16);
	_g.setBuffer(3, mud->normals, mud->count * 12, 12);
	_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 3 * face->_faceLength, (const uint16 *)(uintptr)face->_indicesEBO);
	mud->lastUsed = _g.fenceCount();
}

void GfxGX2::drawDimPlane() {
	if (_dimLevel == 0.0f)
		return;

	_g.state.depthTest = false;
	_g.state.depthWrite = false;
	_g.state.blend = true;
	_g.state.blendType = Gx2::kBlendNormal;
	_g.stateChanged();

	_dimPlaneProgram->setUniform1("dim", _dimLevel);
	_g.setProgram(_dimPlaneProgram);
	_g.setBuffer(0, _texturedQuad, sizeof(textured_quad), 16);
	_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);

	_g.state.depthTest = true;
	_g.state.depthWrite = true;
	_g.stateChanged();
}

void GfxGX2::drawSprite(const Sprite *sprite) {
	if (g_grim->getGameType() == GType_MONKEY4)
		_g.state.depthWrite = true;
	else
		_g.state.depthWrite = false;

	_g.state.blendType = (sprite->_flags1 & Sprite::BlendAdditive) ? Gx2::kBlendAdditive : Gx2::kBlendNormal;
	_g.state.depthTest = (sprite->_flags2 & Sprite::DepthTest) || _currentActor->isInOverworld();
	_g.stateChanged();

	Math::Matrix4 rotateMatrix;
	rotateMatrix.buildAroundZ(_currentActor->getYaw());

	Math::Matrix4 extraMatrix;
	extraMatrix.setPosition(sprite->_pos);
	extraMatrix(0, 0) = sprite->_width;
	extraMatrix(1, 1) = sprite->_height;

	extraMatrix = rotateMatrix * extraMatrix;
	extraMatrix.transpose();
	setMatrix(_spriteProgram, "extraMatrix", extraMatrix);
	_spriteProgram->setUniform1("textured", 1.0f);
	if (g_grim->getGameType() == GType_GRIM)
		_spriteProgram->setUniform1("alphaRef", 0.5f);
	else if (sprite->_flags2 & Sprite::AlphaTest)
		_spriteProgram->setUniform1("alphaRef", 0.1f);
	else
		_spriteProgram->setUniform1("alphaRef", 0.0f);

	_spriteProgram->setUniform4("spriteColor", sprite->_red[0] / 255.0f, sprite->_green[0] / 255.0f,
	                      sprite->_blue[0] / 255.0f, sprite->_alpha[0] / 255.0f);
	if (g_grim->getGameType() == GType_GRIM) {
		// grim_actor computes Texcoord = (0,1) + tc / texScale, and GL keeps
		// the value of the last mesh here. With a repeating texture, (1,1)
		// gives exactly the sprite coordinates.
		_spriteProgram->setUniform2("texScale", 1.0f, 1.0f);
		uploadZBuffer();
		_g.setDepthTexture(_zBufTex);
	}

	float sprite_textured_quad[] = {
	//	 X   ,  Y   , Z   , S   , T
		-0.5f, +0.5f, 0.0f, sprite->_texCoordX[0], sprite->_texCoordY[0],
		+0.5f, +0.5f, 0.0f, sprite->_texCoordX[1], sprite->_texCoordY[1],
		+0.5f, -0.5f, 0.0f, sprite->_texCoordX[2], sprite->_texCoordY[2],
		-0.5f, -0.5f, 0.0f, sprite->_texCoordX[3], sprite->_texCoordY[3],
	};
	void *vertices = _g.allocRing(sprite_textured_quad, sizeof(sprite_textured_quad));
	if (vertices) {
		_g.setProgram(_spriteProgram);
		_g.setBuffer(0, vertices, sizeof(sprite_textured_quad), 20);
		_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
	}

	_g.state.depthTest = true;
	_g.state.depthWrite = true;
	_g.state.blendType = Gx2::kBlendNormal;
	_g.stateChanged();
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
	// All textures are RGBA, GX2 has no 24-bit format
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
	// "Remove darkened lines in EMI intro": clamp instead of repeat
	bool repeat = !(g_grim->getGameType() == GType_MONKEY4 && clamp);
	texture->_texture = _g.createTexture(rgba, texture->_width, texture->_height, repeat, true);
	delete[] rgba;
}

void GfxGX2::selectTexture(const Texture *texture) {
	_g.setTexture((const GpuTexture *)texture->_texture);
	if (texture->_hasAlpha && g_grim->getGameType() == GType_MONKEY4) {
		_g.state.blend = true;
		_g.stateChanged();
	}
	_selectedTexture = const_cast<Texture *>(texture);
}

void GfxGX2::destroyTexture(Texture *texture) {
	if (texture->_texture) {
		_g.destroyTexture((GpuTexture *)texture->_texture);
		texture->_texture = nullptr;
	}
}

void GfxGX2::createBitmap(BitmapData *bitmap) {
	if (bitmap->_format != 1) {
		// Z-buffer bitmaps (Grim only): convert as in GL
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
		GpuTexture **textures = new GpuTexture *[bitmap->_numTex * bitmap->_numImages];
		bitmap->_texIds = textures;

		const Graphics::PixelFormat format_16bpp(2, 5, 6, 5, 0, 11, 5, 0, 0);
		const Graphics::PixelFormat format_32bpp = Graphics::PixelFormat::createFormatRGBA32();

		// As in GL: next power of two with the bitmap at the top left. The tile
		// coordinates in _texc rely on it.
		int actualWidth = nextHigher2(bitmap->_width);
		int actualHeight = nextHigher2(bitmap->_height);
		uint8 *full = new uint8[actualWidth * actualHeight * 4];

		for (int pic = 0; pic < bitmap->_numImages; pic++) {
			const Graphics::Surface &imageData = bitmap->getImageData(pic);
			memset(full, 0, actualWidth * actualHeight * 4);
			if (imageData.format == format_16bpp) {
				for (int y = 0; y < bitmap->_height; y++) {
					const uint16 *q = (const uint16 *)imageData.getBasePtr(0, y);
					uint8 *p = full + y * actualWidth * 4;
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
				const Graphics::Surface &image = bitmap->getImageData(pic);
				for (int y = 0; y < bitmap->_height; y++)
					memcpy(full + y * actualWidth * 4, image.getBasePtr(0, y), bitmap->_width * 4);
			}
			textures[bitmap->_numTex * pic] = _g.createTexture(full, actualWidth, actualHeight, false, false);
		}
		delete[] full;
		bitmap->freeData();

		GX2BitmapUserData *bud = new GX2BitmapUserData;
		bud->texc = nullptr;
		bud->size = 0;
		if (g_grim->getGameType() == GType_MONKEY4 && bitmap->_texc) {
			bud->size = bitmap->_numCoords * 4 * sizeof(float);
			bud->texc = (float *)_g.allocStatic(bitmap->_texc, bud->size);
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
		GpuTexture **textures = (GpuTexture **)bitmap->getTexIds();
		if (!bud || !bud->texc || !textures)
			return;

		_g.state.depthTest = false;
		_g.state.blend = true;
		_g.state.blendType = Gx2::kBlendNormal;
		_g.stateChanged();

		_g.setProgram(_backgroundProgram);
		_g.setBuffer(0, bud->texc, bud->size, 16);
		assert(layer < data->_numLayers);
		uint32 offset = data->_layers[layer]._offset;
		for (uint32 i = offset; i < offset + data->_layers[layer]._numImages; ++i) {
			_g.setTexture(textures[data->_verts[i]._texid]);
			uint32 startVertex = data->_verts[i]._pos / 4 * 6;
			uint32 numVertices = data->_verts[i]._verts / 4 * 6;
			_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, numVertices, _quadEBO + startVertex);
		}
		return;
	}

	int format = bitmap->getFormat();
	if ((format == 1 && !_renderBitmaps) || (format == 5 && !_renderZBitmaps))
		return;
	if (format != 1) {
		// Depth bitmap (Grim only)
		if (bitmap->getActiveImage() - 1 < bitmap->getNumImages())
			drawDepthBitmap(bitmap->getId(), dx, dy, bitmap->getWidth(), bitmap->getHeight(),
			                (const char *)bitmap->getData(bitmap->getActiveImage() - 1).getPixels());
		else
			warning("zbuffer image has index out of bounds! %d/%d", bitmap->getActiveImage(), bitmap->getNumImages());
		return;
	}
	GpuTexture **textures = (GpuTexture **)bitmap->getTexIds();
	if (!textures)
		return;

	// Bitmap without tiles: a quad with the text program (screen coordinates
	// 0..1, origin at the top left, white).
	_g.state.blend = bitmap->getHasTransparency();
	_g.state.blendType = Gx2::kBlendNormal;
	_g.state.depthTest = false;
	_g.state.depthWrite = false;
	_g.stateChanged();

	int cur_tex_idx = bitmap->getNumTex() * (bitmap->getActiveImage() - 1);
	const GpuTexture *t = textures[cur_tex_idx];
	float width = bitmap->getWidth();
	float height = bitmap->getHeight();
	float x0 = float(dx) / _gameWidth, y0 = float(dy) / _gameHeight;
	float x1 = x0 + width / _gameWidth, y1 = y0 + height / _gameHeight;
	float s1 = width / nextHigher2((int)width), t1 = height / nextHigher2((int)height);
	float vertices[] = {
		x0, y0, 0.0f, 0.0f,
		x1, y0, s1, 0.0f,
		x1, y1, s1, t1,
		x0, y1, 0.0f, t1,
	};
	void *p = _g.allocRing(vertices, sizeof(vertices));
	if (p) {
		_textProgram->setUniform3("color", 1.0f, 1.0f, 1.0f);
		_g.setProgram(_textProgram);
		_g.setTexture(t);
		_g.setBuffer(0, p, sizeof(vertices), 16);
		_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
	}

	_g.state.blend = false;
	_g.state.depthWrite = true;
	_g.state.depthTest = true;
	_g.stateChanged();
}

void GfxGX2::drawDepthBitmap(int bitmapId, int x, int y, int w, int h, const char *data) {
	if (!_zBufPixels || !data)
		return;
	// As in GL, the depth buffer persists across frames and each depth bitmap
	// overwrites its rectangle. While a frame draws the same sequence as the
	// previous one, the content stays the same.
	ZBitmapEntry e = { bitmapId, x, y, w, h, data };
	uint k = _zCurrent.size();
	_zCurrent.push_back(e);
	if (_zUnchanged && k < _zPrev.size() && _zPrev[k] == e)
		return;
	if (_zUnchanged) {
		_zUnchanged = false;
		for (uint i = 0; i < k; i++)
			writeZBitmap(_zCurrent[i]);
	}
	writeZBitmap(e);
}

void GfxGX2::writeZBitmap(const ZBitmapEntry &e) {
	// Two bytes per pixel, low byte first (createBitmap: TO_LE_16). GL reads
	// them as LUMINANCE_ALPHA; here r = low, g = high.
	const uint8 *q = (const uint8 *)e.data;
	for (int j = 0; j < e.h; j++) {
		int zy = e.y + j;
		if (zy < 0 || zy >= _zBufHeight)
			continue;
		int i0 = MAX(0, -e.x), i1 = MIN(e.w, _zBufWidth - e.x);
		const uint8 *p = q + 2 * (j * e.w + i0);
		uint8 *z = _zBufPixels + 4 * (zy * _zBufWidth + e.x + i0);
		for (int i = i0; i < i1; i++, p += 2, z += 4) {
			z[0] = p[0];
			z[1] = p[1];
		}
	}
	_zDirty = true;
}

void GfxGX2::uploadZBuffer() {
	if (!_zDirty || !_zBufTex)
		return;
	_g.updateTexture(_zBufTex, _zBufPixels, _zBufWidth, _zBufHeight, _zBufWidth * 4);
	_zDirty = false;
}

void GfxGX2::destroyBitmap(BitmapData *bitmap) {
	GpuTexture **textures = (GpuTexture **)bitmap->_texIds;
	if (textures) {
		for (int i = 0; i < bitmap->_numTex * bitmap->_numImages; i++)
			_g.destroyTexture(textures[i]);
		delete[] textures;
		bitmap->_texIds = nullptr;
	}
	GX2BitmapUserData *bud = (GX2BitmapUserData *)bitmap->_userData;
	if (bud) {
		_g.freeStatic(bud->texc);
		delete bud;
		bitmap->_userData = nullptr;
	}
	if (bitmap->_format != 1)
		bitmap->freeData();
}

void GfxGX2::createFont(Font *f) {
	if (!f->is8Bit())
		return; // TTF (Remastered): lines are rendered per text object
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

	userData->texture = _g.createTexture(temp, size * charsWide, size * charsHigh, false, false);

	delete[] data;
	delete[] temp;
}

void GfxGX2::destroyFont(Font *font) {
	if (font->is8Bit()) {
		const GX2FontUserData *data = static_cast<const GX2FontUserData *>(static_cast<const BitmapFont *>(font)->getUserData());
		if (data) {
			_g.destroyTexture(data->texture);
			delete data;
		}
	}
}

void GfxGX2::createTextObject(TextObject *text) {
	const Color &color = text->getFGColor();
	const Font *f = text->getFont();
	if (!f->is8Bit()) {
		// Like GfxOpenGL: render each line white on transparent and apply the
		// color when drawing.
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		const uint32 blackColor = format.RGBToColor(0, 0, 0);
		const uint32 whiteColor = format.RGBToColor(0xff, 0xff, 0xff);
		int numLines = text->getNumLines();
		GX2TextUserData *td = new GX2TextUserData;
		td->data = nullptr;
		td->characters = 0;
		td->texture = nullptr;
		td->color = color;
		td->numLines = numLines;
		td->lineTextures = new GpuTexture *[MAX(numLines, 1)];
		for (int i = 0; i < numLines; i++) {
			Graphics::Surface surface;
			f->render(surface, text->getLines()[i], format, blackColor, whiteColor, 0);
			td->lineTextures[i] = surface.w > 0 ? _g.createTexture((const uint8 *)surface.getPixels(), surface.w, surface.h, false, false) : nullptr;
			surface.free();
		}
		// drawTextObject computes the position, because the game moves texts
		// after creating them. Coordinates 1 and 2 are in 1920x1080 space, 0 is
		// in game space, others are screen pixels.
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
	td->lineTextures = nullptr;
	td->numLines = 0;
	td->characters = MIN(numCharacters, 1000);
	td->data = numCharacters ? (float *)_g.allocStatic(bufData, numCharacters * 16 * sizeof(float)) : nullptr;
	td->color = color;
	td->texture = userData->texture;
	text->setUserData(td);
	delete[] bufData;
}

void GfxGX2::drawTextObject(const TextObject *text) {
	const GX2TextUserData *td = (const GX2TextUserData *)text->getUserData();
	assert(td);
	if (td->lineTextures) {
		_g.state.blend = true;
		_g.state.blendType = Gx2::kBlendNormal;
		_g.state.depthTest = false;
		_g.stateChanged();
		_textProgram->setUniform3("color", td->color.getRed() / 255.0f, td->color.getGreen() / 255.0f, td->color.getBlue() / 255.0f);
		_g.setProgram(_textProgram);
		const Font *f = text->getFont();
		float sw, sh;
		if (text->getCoords() == 2 || text->getCoords() == 1) {
			sw = 1920.0f; sh = 1080.0f;
		} else if (text->getCoords() == 0) {
			sw = (float)_gameWidth; sh = (float)_gameHeight;
		} else {
			sw = (float)_screenWidth; sh = (float)_screenHeight;
		}
		for (int i = 0; i < td->numLines && i < text->getNumLines(); i++) {
			if (!td->lineTextures[i])
				continue;
			float width = f->getKernedStringLength(text->getLines()[i]);
			float height = f->getKernedHeight();
			float x = text->getLineX(i);
			float y = text->getLineY(i);
			float x0 = x / sw, y0 = y / sh, x1 = (x + width) / sw, y1 = (y + height) / sh;
			float quad[] = {
				x0, y0, 0.0f, 0.0f,
				x1, y0, 1.0f, 0.0f,
				x1, y1, 1.0f, 1.0f,
				x0, y1, 0.0f, 1.0f,
			};
			void *p = _g.allocRing(quad, sizeof(quad));
			if (!p)
				continue;
			_g.setTexture(td->lineTextures[i]);
			_g.setBuffer(0, p, sizeof(quad), 16);
			_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
		}
		_g.state.depthTest = true;
		_g.stateChanged();
		return;
	}
	if (!td->data)
		return;
	_g.state.blend = true;
	_g.state.depthTest = false;
	_g.stateChanged();

	_textProgram->setUniform3("color", td->color.getRed() / 255.0f, td->color.getGreen() / 255.0f, td->color.getBlue() / 255.0f);
	_g.setProgram(_textProgram);
	_g.setTexture(td->texture);
	_g.setBuffer(0, td->data, td->characters * 64, 16);
	_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, td->characters * 6, _quadEBO);

	_g.state.depthTest = true;
	_g.stateChanged();
}

void GfxGX2::destroyTextObject(TextObject *text) {
	GX2TextUserData *td = (GX2TextUserData *)text->getUserData();
	if (!td)
		return;
	_g.freeStatic(td->data);
	if (td->lineTextures) {
		for (int i = 0; i < td->numLines; i++)
			_g.destroyTexture(td->lineTextures[i]);
		delete[] td->lineTextures;
	}
	text->setUserData(nullptr);
	delete td;
}

void GfxGX2::storeDisplay() {
	// EMI only reads the stored image in getScreenshot(useStored), so keep it
	// in main memory.
	uint32 pitch = 0;
	const uint8 *image = _g.readFrame(pitch);
	if (!_storedSurface.getPixels())
		_storedSurface.create(_screenWidth, _screenHeight, Graphics::PixelFormat::createFormatRGBA32());
	for (int y = 0; y < _screenHeight; y++) {
		if (image)
			memcpy(_storedSurface.getBasePtr(0, y), image + (size_t)y * pitch * 4, _screenWidth * 4);
		else
			memset(_storedSurface.getBasePtr(0, y), 0, _screenWidth * 4);
	}
	if (g_grim->getGameType() == GType_GRIM) {
		// Grim shows the stored image again in its menu (copyStoredToDisplay)
		_g.destroyTexture(_storedDisplay);
		_storedDisplay = _g.copyFrameToTexture();
	}
}

Bitmap *GfxGX2::getScreenshot(int w, int h, bool useStored) {
	Graphics::Surface src;
	src.create(_screenWidth, _screenHeight, Graphics::PixelFormat::createFormatRGBA32());
	if (useStored && _storedSurface.getPixels()) {
		src.copyFrom(_storedSurface);
	} else {
		uint32 pitch = 0;
		const uint8 *image = _g.readFrame(pitch);
		for (int y = 0; y < _screenHeight; y++) {
			if (image)
				memcpy(src.getBasePtr(0, y), image + (size_t)y * pitch * 4, _screenWidth * 4);
			else
				memset(src.getBasePtr(0, y), 0, _screenWidth * 4);
		}
	}
	// As in GL: rows are top first, and the bitmap gets flipped
	Bitmap *bmp = createScreenshotBitmap(&src, w, h, true);
	src.free();
	return bmp;
}

void GfxGX2::createMesh(Mesh *mesh) {
	static const float zeroTex[] = { 0.0f, 0.0f };
	Common::Array<float> data;
	data.reserve(mesh->_numVertices * 5 * 8);
	for (int i = 0; i < mesh->_numFaces; ++i) {
		MeshFace *face = &mesh->_faces[i];
		face->_userData = new uint32;
		*(uint32 *)face->_userData = data.size() / 8;

		if (face->getNumVertices() < 3)
			continue;

		for (int j = 2; j < face->getNumVertices(); ++j) {
			int corner[3] = { 0, j - 1, j };
			for (int k = 0; k < 3; k++) {
				const float *v = &mesh->_vertices[3 * face->getVertex(corner[k])];
				const float *t = face->hasTexture() ? &mesh->_textureVerts[2 * face->getTextureVertex(corner[k])] : zeroTex;
				const float *n = &mesh->_vertNormals[3 * face->getVertex(corner[k])];
				data.push_back(v[0]); data.push_back(v[1]); data.push_back(v[2]);
				data.push_back(t[0]); data.push_back(t[1]);
				data.push_back(n[0]); data.push_back(n[1]); data.push_back(n[2]);
			}
		}
	}

	if (data.empty()) {
		mesh->_userData = nullptr;
		return;
	}
	GX2ModelUserData *mud = new GX2ModelUserData;
	mud->size = data.size() * sizeof(float);
	mud->data = (float *)_g.allocStatic(&data[0], mud->size);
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
	_g.freeStatic(mud->data);
	delete mud;
}

void GfxGX2::drawMesh(const Mesh *mesh) {
	const GX2ModelUserData *mud = (const GX2ModelUserData *)mesh->_userData;
	if (!mud || !mud->data)
		return;
	Program *actorShader = (_lightsEnabled && !isShadowModeActive()) ? _actorLightsProgram : _actorProgram;
	setMatrix(actorShader, "extraMatrix", _matrixStack.top());
	_g.setProgram(actorShader);
	uploadZBuffer();
	_g.setDepthTexture(_zBufTex);
	_g.setBuffer(0, mud->data, mud->size, 32);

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
		actorShader->setUniform1("textured", textured ? 1.0f : 0.0f);
		if (_selectedTexture)
			actorShader->setUniform2("texScale", (float)_selectedTexture->_width, (float)_selectedTexture->_height);
		_g.draw(GX2_PRIMITIVE_MODE_TRIANGLES, faces, *(uint32 *)face->_userData);
	}
}

// A textured quad in screen fractions 0..1, origin at the top left
void GfxGX2::drawScreenQuad(Program *prog, const GpuTexture *t, float x0, float y0, float x1, float y1,
                               float s0, float t0, float s1, float t1) {
	float vertices[] = {
		x0, y0, s0, t0,
		x1, y0, s1, t0,
		x1, y1, s1, t1,
		x0, y1, s0, t1,
	};
	void *p = _g.allocRing(vertices, sizeof(vertices));
	if (!p)
		return;
	_g.setProgram(prog);
	_g.setTexture(t);
	_g.setBuffer(0, p, sizeof(vertices), 16);
	_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
}

void GfxGX2::copyStoredToDisplay() {
	// Grim menu: show the stored image dimmed, like grim_dim in GL. EMI has no
	// _dimProgram; GL does nothing there either.
	if (!_dimProgram || !_storedDisplay)
		return;
	_g.state.depthTest = false;
	_g.state.depthWrite = false;
	_g.state.blend = false;
	_g.stateChanged();
	_dimProgram->setUniform2("scaleWH", 1.0f, 1.0f);
	drawScreenQuad(_dimProgram, _storedDisplay, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
	_g.state.depthTest = true;
	_g.state.depthWrite = true;
	_g.stateChanged();
}

void GfxGX2::dimRegion(int xin, int yReal, int w, int h, float level) {
	if (!_dimProgram)
		return;
	xin = (int)(xin * _scaleW);
	yReal = (int)(yReal * _scaleH);
	w = (int)(w * _scaleW);
	h = (int)(h * _scaleH);
	// GL copies the region from the frame buffer. Here the whole frame is
	// copied and only the region is sampled (row 0 is at the top).
	GpuTexture *image = _g.copyFrameToTexture();
	if (!image)
		return;
	_g.state.depthTest = false;
	_g.state.depthWrite = false;
	_g.state.blend = false;
	_g.stateChanged();
	float sw = (float)_screenWidth, sh = (float)_screenHeight;
	_dimProgram->setUniform2("scaleWH", 1.0f, 1.0f);
	drawScreenQuad(_dimProgram, image, xin / sw, yReal / sh, (xin + w) / sw, (yReal + h) / sh,
	                  xin / sw, yReal / sh, (xin + w) / sw, (yReal + h) / sh);
	_g.destroyTexture(image);
	_g.state.depthTest = true;
	_g.state.depthWrite = true;
	_g.stateChanged();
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
	void *p = _g.allocRing(points, sizeof(points));
	if (!p)
		return;
	_g.state.depthTest = false;
	_g.state.depthWrite = false;
	_g.state.blend = false;
	_g.stateChanged();
	// GL uses the screen size for the outer edge but divides by the game size.
	// Use the game size for both.
	_primitiveProgram->setUniform3("color", 0.0f, 0.0f, 0.0f);
	_primitiveProgram->setUniform2("scaleWH", 1.f / _gameWidth, 1.f / _gameHeight);
	_g.setProgram(_primitiveProgram);
	_g.setBuffer(0, p, sizeof(points), 8);
	_g.draw(GX2_PRIMITIVE_MODE_TRIANGLE_STRIP, 10);
	_g.state.depthTest = true;
	_g.state.depthWrite = true;
	_g.stateChanged();
}

void GfxGX2::drawOverlay(const Overlay *overlay) {
	// Remastered: UI elements in 1920x1080 space. Overlay::draw has already
	// selected the texture.
	_g.state.depthTest = false;
	_g.state.depthWrite = false;
	_g.state.blend = true;
	_g.state.blendType = Gx2::kBlendNormal;
	_g.stateChanged();
	float x = overlay->_x / 1920.0f, y = overlay->_y / 1080.0f;
	float w = overlay->getWidth() / 1920.0f, h = overlay->getHeight() / 1080.0f;
	float vertices[] = {
		x, y, 0.0f, 0.0f,
		x + w, y, 1.0f, 0.0f,
		x + w, y + h, 1.0f, 1.0f,
		x, y + h, 0.0f, 1.0f,
	};
	void *p = _g.allocRing(vertices, sizeof(vertices));
	if (p) {
		_textProgram->setUniform3("color", 1.0f, 1.0f, 1.0f);
		_g.setProgram(_textProgram);
		_g.setBuffer(0, p, sizeof(vertices), 16);
		_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);
	}
	_g.state.blend = false;
	_g.state.depthTest = true;
	_g.state.depthWrite = true;
	_g.stateChanged();
}

void GfxGX2::createSpecialtyTextureFromScreen(uint id, uint8 *data, int x, int y, int width, int height) {
	uint32 pitch = 0;
	const uint8 *image = _g.readFrame(pitch);
	for (int i = 0; i < height; i++) {
		uint8 *dest = data + (size_t)i * width * 4;
		if (image && y + i < _screenHeight)
			memcpy(dest, image + ((size_t)(y + i) * pitch + x) * 4, MIN(width, _screenWidth - x) * 4);
		else
			memset(dest, 0, width * 4);
	}
	createSpecialtyTexture(id, data, width, height);
}

void GfxGX2::drawEmergString(int x, int y, const char *text, const Color &fgColor) {
	if (!*text || !_emergTexture)
		return;

	_g.state.blend = true;
	_g.state.depthTest = false;
	_g.stateChanged();
	_g.setTexture(_emergTexture);
	_emergProgram->setUniform3("color", fgColor.getRed() / 255.0f, fgColor.getGreen() / 255.0f, fgColor.getBlue() / 255.0f);
	_emergProgram->setUniform2("sizeWH", float(8) / _gameWidth, float(16) / _gameHeight);
	_emergProgram->setUniform2("texScale", float(8) / 128, float(16) / 128);

	for (; *text; ++text, x += 10) {
		int blockcol = *text & 0xf;
		int blockrow = *text / 16;
		_emergProgram->setUniform2("offsetXY", float(x) / _gameWidth, float(y) / _gameHeight);
		_emergProgram->setUniform2("texOffsetXY", float(blockcol * 8) / 128, float(blockrow * 16) / 128);
		_g.setProgram(_emergProgram);
		_g.setBuffer(0, _texturedQuad, sizeof(textured_quad), 16);
		_g.draw(GX2_PRIMITIVE_MODE_TRIANGLE_FAN, 4);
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
	_emergTexture = _g.createTexture(atlas, 128, 128, false, true);
	delete[] atlas;
}

void GfxGX2::drawGenericPrimitive(const float *vertices, uint32 numVertices, const PrimitiveObject *primitive) {
	const Color color(primitive->getColor());
	void *p = _g.allocRing(vertices, numVertices * sizeof(float));
	if (!p)
		return;

	_g.state.depthTest = false;
	_g.state.depthWrite = false;
	_g.stateChanged();

	_primitiveProgram->setUniform3("color", color.getRed() / 255.f, color.getGreen() / 255.f, color.getBlue() / 255.f);
	// The vertices are already scaled to the screen. GL divides by the game
	// size, which is only the same at 640x480.
	_primitiveProgram->setUniform2("scaleWH", 1.f / _screenWidth, 1.f / _screenHeight);
	_g.setProgram(_primitiveProgram);
	_g.setBuffer(0, p, numVertices * sizeof(float), 8);

	switch (primitive->getType()) {
	case PrimitiveObject::RectangleType:
		_g.draw(GX2_PRIMITIVE_MODE_TRIANGLE_STRIP, 4);
		break;
	case PrimitiveObject::LineType:
		_g.draw(GX2_PRIMITIVE_MODE_LINES, 2);
		break;
	case PrimitiveObject::PolygonType:
		_g.draw(GX2_PRIMITIVE_MODE_LINES, 4);
		break;
	default:
		break;
	}

	_g.state.depthWrite = true;
	_g.state.depthTest = true;
	_g.stateChanged();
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

// Movies use the screen format (RGB565) like TinyGL, which halves the bytes
// Bink has to write. gx2_movie32=true selects 32 bits for comparison.
static bool movie565() {
	const Graphics::PixelFormat f = g_system->getScreenFormat();
	return f == Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0) &&
	       !(ConfMan.hasKey("gx2_movie32") && ConfMan.getBool("gx2_movie32"));
}

const Graphics::PixelFormat GfxGX2::getMovieFormat() const {
	if (movie565())
		return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
	return Graphics::PixelFormat::createFormatRGBA32();
}

void GfxGX2::prepareMovieFrame(Graphics::Surface *frame) {
	int width = frame->w;
	int height = frame->h;
	if (frame->format != getMovieFormat()) {
		// Keep the previous frame rather than show wrong colors
		warning("GX2: cannot show a movie frame in format %s", frame->format.toString().c_str());
		return;
	}
	int bpp = frame->format.bytesPerPixel;
	if (!_smushTexture || _smushWidth != width || _smushHeight != height || _smushTexture->bpp != bpp) {
		_g.destroyTexture(_smushTexture);
		_smushTexture = _g.createLinearTexture(width, height, bpp);
	}
	_g.updateTexture(_smushTexture, (const uint8 *)frame->getPixels(), width, height, frame->pitch);
	_smushWidth = width;
	_smushHeight = height;
}

void GfxGX2::drawMovieFrame(int offsetX, int offsetY) {
	if (!_smushTexture)
		return;
	_g.state.depthTest = false;
	_g.stateChanged();

	_smushProgram->setUniform2("texcrop", 1.0f, 1.0f);
	if (g_grim->isRemastered() && _smushWidth * 9 == _smushHeight * 16) {
		// HD movie of the Remastered version (16:9 at any size): full screen,
		// as GfxOpenGL does for 1920x1080.
		_smushProgram->setUniform2("scale", 1.0f, 1.0f);
		_smushProgram->setUniform2("offset", 0.0f, 0.0f);
	} else {
		_smushProgram->setUniform2("scale", float(_smushWidth) / float(_gameWidth), float(_smushHeight) / float(_gameHeight));
		_smushProgram->setUniform2("offset", float(offsetX) / float(_gameWidth), float(offsetY) / float(_gameHeight));
	}
	_g.setProgram(_smushProgram);
	_g.setTexture(_smushTexture);
	_g.setBuffer(0, _texturedQuad, sizeof(textured_quad), 16);
	_g.drawIndexed(GX2_PRIMITIVE_MODE_TRIANGLES, 6, _quadEBO);

	_g.state.depthTest = true;
	_g.stateChanged();
}

void GfxGX2::releaseMovieFrame() {
	if (_smushTexture) {
		_g.destroyTexture(_smushTexture);
		_smushTexture = nullptr;
	}
}

void GfxGX2::createEMIModel(EMIModel *model) {
	GX2EMIModelUserData *mud = new GX2EMIModelUserData;
	model->_userData = mud;
	uint32 n = model->_numVertices;
	mud->count = n;
	mud->lastUsed = 0;
	mud->verts = (float *)_g.allocStatic(model->_vertices, n * 3 * sizeof(float));
	mud->normals = (float *)_g.allocStatic(model->_normals, n * 3 * sizeof(float));
	mud->tex = (float *)_g.allocStatic(model->_texVerts, n * 2 * sizeof(float));
	float *colors = new float[MAX<uint32>(n, 1) * 4];
	for (uint32 i = 0; i < n; i++) {
		colors[4 * i + 0] = model->_colorMap[i].r / 255.0f;
		colors[4 * i + 1] = model->_colorMap[i].g / 255.0f;
		colors[4 * i + 2] = model->_colorMap[i].b / 255.0f;
		colors[4 * i + 3] = model->_colorMap[i].a / 255.0f;
	}
	mud->colors = (float *)_g.allocStatic(colors, n * 4 * sizeof(float));
	delete[] colors;

	for (uint32 i = 0; i < model->_numFaces; ++i) {
		EMIMeshFace *face = &model->_faces[i];
		void *idx = _g.allocStatic(face->_indexes, face->_faceLength * 3 * sizeof(uint16));
		face->_indicesEBO = (uint32)(uintptr)idx; // pointers are 32 bits on the Wii U
	}
}

void GfxGX2::destroyEMIModel(EMIModel *model) {
	for (uint32 i = 0; i < model->_numFaces; ++i) {
		EMIMeshFace *face = &model->_faces[i];
		_g.freeStatic((void *)(uintptr)face->_indicesEBO);
		face->_indicesEBO = 0;
	}
	GX2EMIModelUserData *mud = static_cast<GX2EMIModelUserData *>(model->_userData);
	if (mud) {
		_g.freeStatic(mud->verts);
		_g.freeStatic(mud->normals);
		_g.freeStatic(mud->tex);
		_g.freeStatic(mud->colors);
		delete mud;
	}
	model->_userData = nullptr;
}

void GfxGX2::setBlendMode(bool additive) {
	_g.state.blendType = additive ? Gx2::kBlendAdditive : Gx2::kBlendNormal;
	_g.stateChanged();
}

} // End of namespace Grim

#endif
