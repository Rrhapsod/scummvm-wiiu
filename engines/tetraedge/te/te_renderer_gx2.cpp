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

#include "engines/grim/gx2/gx2_layer.h"
#include "tetraedge/tetraedge.h"
#include "tetraedge/te/te_camera.h"
#include "tetraedge/te/te_material.h"
#include "tetraedge/te/te_3d_texture.h"
#include "tetraedge/te/te_light.h"
#include "tetraedge/te/gx2/gx2_te_shader.h"

#include <gx2/enum.h>
#include <math.h>

namespace Tetraedge {

using Grim::Gx2::g_layer;
using Grim::Gx2::Attribute;
using Grim::Gx2::Program;

bool teGx2Enabled() {
	Graphics::RendererType r = Graphics::Renderer::parseTypeCode(ConfMan.get("renderer"));
	return r != Graphics::kRendererTypeTinyGL;
}

static inline void colorToFloats(float *z, const TeColor &c) {
	z[0] = c.r() / 255.0f;
	z[1] = c.g() / 255.0f;
	z[2] = c.b() / 255.0f;
	z[3] = c.a() / 255.0f;
}

static TeRendererGX2 *s_renderer = nullptr;

TeRendererGX2::TeRendererGX2() : _prog(nullptr), _lightingOn(false), _texOn(false), _texture(nullptr),
		_texU(nullptr), _texV(nullptr),
		_texFlipped(false), _envMode(kEnvModulate), _alphaTest(false), _texGen(false), _matShininess(0.0f),
		_vx(0), _vy(0), _vw(0), _vh(0), _inShadowTarget(false), _uvArrayEnabled(false) {
	for (int i = 0; i < 8; i++) {
		// OpenGL defaults; light 0 has white diffuse and specular
		LightState &l = _lightState[i];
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
		l.cutoffDeg = 180.0f;
	}
	_globalAmb[0] = _globalAmb[1] = _globalAmb[2] = 0.2f;
	_globalAmb[3] = 1.0f;
	_envColor[0] = _envColor[1] = _envColor[2] = _envColor[3] = 0.0f;
	_color[0] = _color[1] = _color[2] = _color[3] = 1.0f;
	// OpenGL material defaults
	_matAmb[0] = _matAmb[1] = _matAmb[2] = 0.2f;
	_matAmb[3] = 1.0f;
	_matDiff[0] = _matDiff[1] = _matDiff[2] = 0.8f;
	_matDiff[3] = 1.0f;
	_matSpec[0] = _matSpec[1] = _matSpec[2] = 0.0f;
	_matSpec[3] = 1.0f;
	_matEmis[0] = _matEmis[1] = _matEmis[2] = 0.0f;
	_matEmis[3] = 1.0f;
	_glClearColor[0] = _glClearColor[1] = _glClearColor[2] = 0.0f;
	_glClearColor[3] = 1.0f;
	s_renderer = this;
}

TeRendererGX2::~TeRendererGX2() {
	s_renderer = nullptr;
	g_layer.waitForGpu();
	delete _prog;
	g_layer.shutdown();
}

TeRendererGX2 *TeRendererGX2::gx2() {
	return s_renderer;
}

void TeRendererGX2::init(uint width, uint height) {
	// SDL gets the frame only for the software keyboard and the ScummVM menu
	// (RGB565 like the backend).
	Graphics::PixelFormat f(2, 5, 6, 5, 0, 11, 5, 0, 0);
	initGraphics(width, height, &f);

	if (!g_layer.init(width, height))
		error("GX2: cannot start the renderer");
	static const Attribute attribs[] = {
		{ "position", 0, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "normal",   1, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32 },
		{ "texcoord", 2, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32 },
		{ "color",    3, 0, GX2_ATTRIB_FORMAT_FLOAT_32_32_32_32 },
	};
	_prog = Program::load("te", gx2_te_gsh, attribs, 4);
	if (!_prog)
		error("GX2: the shader is missing");

	Grim::Gx2::RenderState &state = g_layer.state;
	state.cull = false;
	state.frontCW = false;
	state.depthTest = true;
	state.depthWrite = true;
	state.depthFunc = GX2_COMPARE_FUNC_LEQUAL;
	state.blend = true;
	state.blendType = Grim::Gx2::kBlendNormal;
	state.glAlpha = true;
	state.colorWrite = true;
	g_layer.stateChanged();
	_lightingOn = false;
	_clearColor = TeColor(0, 0, 0, 255);
	setGlClearColor(0, 0, 0, 1.0f);
	_currentColor = TeColor(255, 255, 255, 255);
	_color[0] = _color[1] = _color[2] = _color[3] = 1.0f;
	_scissorEnabled = false;
	_scissorX = _scissorY = _scissorWidth = _scissorHeight = 0;
	_vx = _vy = 0;
	_vw = width;
	_vh = height;
	applyViewport();
}

void TeRendererGX2::applyViewport() {
	// GL counts y from the bottom, the GPU from the top
	int h = g_layer.targetHeight();
	g_layer.setViewport(_vx, h - _vy - _vh, _vw, _vh);
}

void TeRendererGX2::applyScissor(bool on) {
	int h = g_layer.targetHeight();
	g_layer.setScissor(on, _scissorX, h - _scissorY - _scissorHeight, _scissorWidth, _scissorHeight);
}

void TeRendererGX2::clearBuffer(TeRenderer::Buffer buf) {
	g_layer.setClearColor(_glClearColor[0], _glClearColor[1], _glClearColor[2], _glClearColor[3]);
	g_layer.clear(buf & ColorBuffer, buf & DepthBuffer, buf & StencilBuffer, 0);
}

void TeRendererGX2::setGlClearColor(float r, float g, float b, float a) {
	_glClearColor[0] = r;
	_glClearColor[1] = g;
	_glClearColor[2] = b;
	_glClearColor[3] = a;
}

void TeRendererGX2::colorMask(bool r, bool g, bool b, bool a) {
	g_layer.state.colorWrite = r || g || b || a;
	g_layer.stateChanged();
}

void TeRendererGX2::disableAllLights() {
	_lightingOn = false;
}

void TeRendererGX2::enableAllLights() {
	_lightingOn = true;
}

void TeRendererGX2::disableTexture() {
	_texOn = false;
	_textureEnabled = false;
}

void TeRendererGX2::enableTexture() {
	_texOn = true;
	_textureEnabled = true;
}

void TeRendererGX2::disableWireFrame() {
}

void TeRendererGX2::enableWireFrame() {
}

void TeRendererGX2::disableZBuffer() {
	g_layer.state.depthTest = false;
	g_layer.state.depthWrite = false;
	g_layer.stateChanged();
}

void TeRendererGX2::enableZBuffer() {
	g_layer.state.depthTest = true;
	g_layer.state.depthWrite = true;
	g_layer.stateChanged();
}

void TeRendererGX2::drawLine(const TeVector3f32 &from, const TeVector3f32 &to) {
	// Only used for debugging in the engine; TinyGL does not support it either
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

void TeRendererGX2::bindTexture(const Grim::Gx2::GpuTexture *t, bool flipped) {
	_texture = t;
	_texU = _texV = nullptr;
	_texFlipped = flipped;
}

void TeRendererGX2::bindYuv(const Grim::Gx2::GpuTexture *y, const Grim::Gx2::GpuTexture *u, const Grim::Gx2::GpuTexture *v) {
	_texture = y;
	_texU = u;
	_texV = v;
	_texFlipped = false;
}

void TeRendererGX2::setTexGenPlanes(const TeMatrix4x4 &planes) {
	// GL transforms the planes with the inverse of the modelview when they are
	// set
	TeMatrix4x4 inv = _gl[MM_GL_MODELVIEW];
	inv.inverse();
	_gen = planes * inv;
}

void TeRendererGX2::setShadowTarget(bool on) {
	g_layer.setOffscreenTarget(on);
	_inShadowTarget = on && g_layer.isOffscreen();
	applyViewport();
	if (_scissorEnabled)
		applyScissor(true);
}

TeRendererGX2::VertexArrays TeRendererGX2::upload(const float *positions, const float *normals, const float *uv,
                                               const TeColor *colors, uint numVertices) {
	VertexArrays f;
	memset(&f, 0, sizeof(f));
	if (!numVertices || !positions || !g_layer.inForeground())
		return f;
	Grim::Gx2::Layer &g = g_layer;
	f.numVertices = numVertices;
	f.positions = g.allocRing(positions, numVertices * 12);
	f.norm = normals ? g.allocRing(normals, numVertices * 12) : nullptr;
	f.uv = uv ? g.allocRing(uv, numVertices * 8) : nullptr;
	if (colors) {
		f.color = g.allocRing(nullptr, numVertices * 16);
		if (f.color) {
			float *z = (float *)f.color;
			for (uint i = 0; i < numVertices; i++, z += 4)
				colorToFloats(z, colors[i]);
			g.flushStatic(f.color, numVertices * 16);
		}
	}
	return f;
}

void TeRendererGX2::draw(int mode, const VertexArrays &f, bool withUv, bool withColor, const uint16 *idx, uint count) {
	if (!f.positions || !count || !_prog || !g_layer.inForeground())
		return;
	Grim::Gx2::Layer &g = g_layer;
	void *pPos = f.positions;
	void *pNorm = f.norm;
	void *pUv = withUv ? f.uv : nullptr;
	void *pColor = withColor ? f.color : nullptr;
	uint numVertices = f.numVertices;
	void *pIdx = g.allocRing(idx, count * 2);
	if (!pIdx)
		return;

	Program *p = _prog;
	const TeMatrix4x4 &mv = _gl[MM_GL_MODELVIEW];
	TeMatrix4x4 mvp = _gl[MM_GL_PROJECTION] * mv;
	p->setUniform("uMVP", mvp.getData(), 16);
	p->setUniform("uMV", mv.getData(), 16);
	p->setUniform("uTex", _gl[MM_GL_TEXTURE].getData(), 16);
	bool lighting = _lightingOn;
	p->setUniform4("uFlags", lighting ? 1.0f : 0.0f, pColor ? 1.0f : 0.0f, pUv ? 1.0f : 0.0f, _texGen ? 1.0f : 0.0f);
	p->setUniform4("uFlags2", pNorm ? 1.0f : 0.0f, _texFlipped ? 1.0f : 0.0f, 0.0f, 0.0f);
	p->setUniform("uColor", _color, 4);
	if (_texGen)
		p->setUniform("uGen", _gen.getData(), 16);
	if (lighting) {
		TeMatrix4x4 n = mv;
		n.inverse();
		n = n.transpose();
		p->setUniform("uNormal", n.getData(), 16);
		p->setUniform4("uConstNormal", 0.0f, 0.0f, 1.0f, 0.0f);
		p->setUniform("uMatAmb", _matAmb, 4);
		p->setUniform("uMatDiff", _matDiff, 4);
		p->setUniform("uMatSpec", _matSpec, 4);
		p->setUniform("uMatEmis", _matEmis, 4);
		p->setUniform4("uMatShininess", _matShininess, 0.0f, 0.0f, 0.0f);
		p->setUniform("uGlobAmb", _globalAmb, 4);
		float amb[32], diff[32], spec[32], pos[32], dir[32], att[32], spot[32];
		for (int i = 0; i < 8; i++) {
			const LightState &l = _lightState[i];
			memcpy(amb + i * 4, l.amb, 16);
			memcpy(diff + i * 4, l.diff, 16);
			memcpy(spec + i * 4, l.spec, 16);
			memcpy(pos + i * 4, l.pos, 16);
			memcpy(dir + i * 4, l.dir, 16);
			att[i * 4 + 0] = l.att[0];
			att[i * 4 + 1] = l.att[1];
			att[i * 4 + 2] = l.att[2];
			att[i * 4 + 3] = l.on ? 1.0f : 0.0f;
			bool isSpot = l.cutoffDeg < 179.99f;
			spot[i * 4 + 0] = isSpot ? cosf(l.cutoffDeg * (float)M_PI / 180.0f) : -1.0f;
			spot[i * 4 + 1] = l.exponent;
			spot[i * 4 + 2] = isSpot ? 1.0f : 0.0f;
			spot[i * 4 + 3] = 0.0f;
		}
		p->setUniformArray("uLAmb", amb, 8);
		p->setUniformArray("uLDiff", diff, 8);
		p->setUniformArray("uLSpec", spec, 8);
		p->setUniformArray("uLPos", pos, 8);
		p->setUniformArray("uLDir", dir, 8);
		p->setUniformArray("uLAtt", att, 8);
		p->setUniformArray("uLSpot", spot, 8);
	}
	bool tex = _texOn && _texture;
	float env = 0.0f;
	if (_envMode == kEnvCombine)
		env = 1.0f;
	else if (_envMode == kEnvBlend)
		env = 2.0f;
	else if (_envMode == kEnvReplace)
		env = 3.0f;
	const bool yuv = tex && _texU && _texV;
	p->setUniform4("uTexFlags", tex ? (yuv ? 2.0f : 1.0f) : 0.0f, env, _alphaTest ? 1.0f : 0.0f, 0.5f);
	p->setUniform("uEnvColor", _envColor, 4);

	g.setProgram(p);
	g.setTexture(tex ? _texture : nullptr);
	g.setChromaTextures(yuv ? _texU : nullptr, yuv ? _texV : nullptr);
	g.setBuffer(0, pPos, numVertices * 12, 12);
	g.setBuffer(1, pNorm ? pNorm : pPos, numVertices * 12, 12);
	g.setBuffer(2, pUv ? pUv : pPos, numVertices * (pUv ? 8 : 12), pUv ? 8 : 12);
	if (pColor)
		g.setBuffer(3, pColor, numVertices * 16, 16);
	else
		g.setBuffer(3, pPos, numVertices * 12, 12);
	g.drawIndexed((GX2PrimitiveMode)mode, count, (const uint16 *)pIdx);
}

void TeRendererGX2::renderTransparentMeshes() {
	if (!_numTransparentMeshes)
		return;

	g_layer.state.depthWrite = false;
	g_layer.stateChanged();

	optimiseTransparentMeshProperties();

	TeMaterial lastMaterial;
	int vertsDrawn = 0;
	// Upload the arrays of all transparent meshes once, as GL sets them once
	// with glVertexPointer etc.
	const VertexArrays arrays = upload((const float *)_transparentMeshVertexes.data(),
	                                (const float *)_transparentMeshNormals.data(),
	                                (const float *)_transparentMeshCoords.data(),
	                                _transparentMeshColors.data(), _transparentMeshVertexes.size());
	bool useUv = true, useColor = true;
	for (uint i = 0; i < _transparentMeshProps.size(); i++) {
		const TransparentMeshProperties &meshProperties = _transparentMeshProps[i];
		if (!meshProperties._shouldDraw)
			continue;

		const TeMaterial &material = meshProperties._material;

		meshProperties._camera->applyProjection();
		_matrixMode = MM_GL_MODELVIEW;
		const TeMatrix4x4 oldModelView = _gl[MM_GL_MODELVIEW];
		_matriciesStacks[_matrixMode].pushMatrix();
		_matriciesStacks[_matrixMode].loadMatrix(meshProperties._matrix);
		loadCurrentMatrixToGL();
		if (material._texture) {
			_texOn = true;
			_textureEnabled = true;
		}
		if (material._isShadowTexture) {
			useUv = false;
			useColor = false;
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
			applyScissor(true);
			_scissorX = sx;
			_scissorY = sy;
			_scissorWidth = sw;
			_scissorHeight = sh;
		}
		_envMode = meshProperties._glTexEnvMode;
		draw(GX2_PRIMITIVE_MODE_TRIANGLES, arrays, useUv, useColor,
		        _transparentMeshVertexNums.data() + vertsDrawn, meshProperties._vertexCount);

		vertsDrawn += meshProperties._vertexCount;

		if (material._isShadowTexture) {
			useUv = true;
			useColor = true;
		}
		_envMode = kEnvModulate;
		if (meshProperties._scissorEnabled)
			g_layer.setScissor(false, 0, 0, 0, 0);
		if (material._texture) {
			_texOn = false;
			_textureEnabled = false;
		}
		_gl[MM_GL_MODELVIEW] = oldModelView;
		_matriciesStacks[_matrixMode].popMatrix();
		TeCamera::restore();
	}
	_numTransparentMeshes = 0;
	_pendingTransparentMeshProperties = 0;
	g_layer.state.depthWrite = g_layer.state.depthTest;
	g_layer.stateChanged();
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
	setGlClearColor(col.r() / 255.0f, col.g() / 255.0f, col.b() / 255.0f, col.a() / 255.0f);
}

void TeRendererGX2::setCurrentColor(const TeColor &col) {
	if (col == _currentColor)
		return;
	colorToFloats(_color, col);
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
	applyViewport();
}

void TeRendererGX2::shadowMode(enum ShadowMode mode) {
	_shadowMode = mode;
	Grim::Gx2::RenderState &state = g_layer.state;
	if (mode == ShadowModeNone) {
		state.cull = false;
		g_layer.stateChanged();
		return;
	}
	state.cull = mode == ShadowModeCreating;
	state.blend = true;
	state.blendType = Grim::Gx2::kBlendNormal;
	g_layer.stateChanged();
	_lightingOn = false;
}

void TeRendererGX2::applyMaterial(const TeMaterial &m) {
	if (_shadowMode == TeRenderer::ShadowModeNone) {
		_lightingOn = m._enableLights;

		if (m._texture) {
			enableTexture();
			_uvArrayEnabled = true;
			m._texture->bind();
		}

		_alphaTest = false;
		if (m._mode == TeMaterial::MaterialMode0) {
			_envColor[0] = _envColor[1] = _envColor[2] = _envColor[3] = 1.0f;
			_envMode = kEnvCombine;
		} else {
			_envMode = kEnvModulate;
			if (m._mode != TeMaterial::MaterialMode1)
				_alphaTest = true;
		}
		colorToFloats(_matAmb, m._ambientColor);
		colorToFloats(_matSpec, m._specularColor);
		colorToFloats(_matEmis, m._emissionColor);
		_matShininess = m._shininess;
		colorToFloats(_matDiff, m._diffuseColor);
		setCurrentColor(m._diffuseColor);
	} else if (_shadowMode == TeRenderer::ShadowModeCreating) {
		_lightingOn = false;
		_alphaTest = false;
		_envMode = kEnvModulate;
		for (int i = 0; i < 4; i++)
			_matAmb[i] = _matDiff[i] = _matSpec[i] = _matEmis[i] = 1.0f;
	}

	if (!m._isShadowTexture) {
		_texGen = false;
	} else {
		_envMode = kEnvModulate;
		_texGen = true;
		_lightingOn = false;
		_alphaTest = false;
		enableTexture();
		colorToFloats(_matAmb, m._diffuseColor);
		colorToFloats(_matDiff, m._diffuseColor);
		colorToFloats(_matSpec, m._diffuseColor);
		colorToFloats(_matEmis, m._diffuseColor);
	}
}

void TeRendererGX2::updateGlobalLight() {
	colorToFloats(_globalAmb, TeLight::globalAmbient());
	_globalAmb[3] = 1.0f;
}

void TeRendererGX2::updateScreen() {
	if (_inShadowTarget)
		setShadowTarget(false);
	g_layer.endFrame();
}

} // end namespace Tetraedge

#endif
