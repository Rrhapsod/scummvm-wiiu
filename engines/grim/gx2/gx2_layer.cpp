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

// GX2 layer for the Grim renderer on the Wii U, see gx2_layer.h for the design.
// A GPU error requires a manual restart of the console.

#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "engines/grim/gx2/gx2_layer.h"

#if defined(__WIIU__)

#include "common/config-manager.h"
#include "common/textconsole.h"
#include "common/system.h"
#include "graphics/surface.h"

#include <SDL.h>
#include <coreinit/cache.h>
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

Layer g_layer;

// SDL reports the switch to the HOME menu before it releases the foreground:
// the event arrives in one PumpEvents, the release happens in the next. The
// watch runs in the same thread, inside SDL_PushEvent.
static volatile bool s_foreground = true;
static bool s_contextReady = false;

static int foregroundWatch(void *, SDL_Event *e) {
	if (e->type == SDL_APP_WILLENTERBACKGROUND) {
		if (s_foreground && s_contextReady)
			GX2DrawDone();
		s_foreground = false;
	} else if (e->type == SDL_APP_DIDENTERFOREGROUND) {
		s_foreground = true;
		g_layer.release();
		g_layer.stateChanged();
	}
	return 1;
}

bool Layer::inForeground() const {
	return s_foreground;
}

// ---------------------------------------------------------------- Programs

Program *Program::load(const char *name, const uint8 *gsh, const Attribute *attribs, int count) {
	WHBGfxShaderGroup *g = (WHBGfxShaderGroup *)memalign(64, sizeof(WHBGfxShaderGroup));
	if (!g)
		return nullptr;
	memset(g, 0, sizeof(*g));
	if (!WHBGfxLoadGFDShaderGroup(g, 0, gsh)) {
		warning("GX2: cannot load shader %s", name);
		free(g);
		return nullptr;
	}
	for (int i = 0; i < count; i++) {
		if (!WHBGfxInitShaderAttribute(g, attribs[i].name, attribs[i].buffer, attribs[i].offset, attribs[i].format))
			warning("GX2: shader %s has no attribute %s", name, attribs[i].name);
	}
	WHBGfxInitFetchShader(g);

	Program *p = new Program();
	p->_name = name;
	p->_group = g;
	p->_texLoc = -1;
	p->_zLoc = -1;
	p->_uLoc = -1;
	p->_vLoc = -1;
	p->_numMissing = 0;
	p->_dirty = true;
	p->_vertexRegCount = p->_pixelRegCount = 0;
	int n = g->vertexShader->uniformVarCount + g->pixelShader->uniformVarCount;
	p->_uniforms = new Uniform[n > 0 ? n : 1];
	p->_numUniforms = 0;
	for (int stage = 0; stage < 2; stage++) {
		uint32 num = stage ? g->pixelShader->uniformVarCount : g->vertexShader->uniformVarCount;
		GX2UniformVar *v = stage ? g->pixelShader->uniformVars : g->vertexShader->uniformVars;
		for (uint32 i = 0; i < num; i++) {
			uint32 size = 4;
			switch (v[i].type) {
			case GX2_SHADER_VAR_TYPE_FLOAT: case GX2_SHADER_VAR_TYPE_BOOL:
			case GX2_SHADER_VAR_TYPE_INT: case GX2_SHADER_VAR_TYPE_UINT: size = 1; break;
			case GX2_SHADER_VAR_TYPE_FLOAT2: size = 2; break;
			case GX2_SHADER_VAR_TYPE_FLOAT3: size = 3; break;
			case GX2_SHADER_VAR_TYPE_FLOAT4X4: size = 16; break;
			default: break;
			}
			Uniform &w = p->_uniforms[p->_numUniforms++];
			w.name = v[i].name;
			w.namePtr = nullptr;
			w.offset = v[i].offset;
			w.size = size;
			w.pixel = stage == 1;
			uint32 end = v[i].offset + (v[i].count > 1 ? v[i].count * 4 : size);
			if (stage)
				p->_pixelRegCount = MAX(p->_pixelRegCount, end);
			else
				p->_vertexRegCount = MAX(p->_vertexRegCount, end);
		}
	}
	for (uint32 i = 0; i < g->pixelShader->samplerVarCount; i++)
		if (!strcmp(g->pixelShader->samplerVars[i].name, "tex"))
			p->_texLoc = (int)g->pixelShader->samplerVars[i].location;
		else if (!strcmp(g->pixelShader->samplerVars[i].name, "texZBuf"))
			p->_zLoc = (int)g->pixelShader->samplerVars[i].location;
		else if (!strcmp(g->pixelShader->samplerVars[i].name, "texU"))
			p->_uLoc = (int)g->pixelShader->samplerVars[i].location;
		else if (!strcmp(g->pixelShader->samplerVars[i].name, "texV"))
			p->_vLoc = (int)g->pixelShader->samplerVars[i].location;
	p->_vertexRegs = new float[p->_vertexRegCount + 4]();
	p->_pixelRegs = new float[p->_pixelRegCount + 4]();
	return p;
}

Program::~Program() {
	WHBGfxShaderGroup *g = (WHBGfxShaderGroup *)_group;
	if (g) {
		WHBGfxFreeShaderGroup(g);
		free(g);
	}
	delete[] _uniforms;
	delete[] _vertexRegs;
	delete[] _pixelRegs;
}

int Program::find(const char *name) {
	for (int i = 0; i < _numUniforms; i++)
		if (_uniforms[i].namePtr == name)
			return i;
	for (int i = 0; i < _numMissing; i++)
		if (_missing[i] == name)
			return -1;
	for (int i = 0; i < _numUniforms; i++)
		if (!strcmp(_uniforms[i].name, name)) {
			_uniforms[i].namePtr = name;
			return i;
		}
	if (_numMissing < 16)
		_missing[_numMissing++] = name;
	return -1;
}

void Program::setUniform(const char *name, const float *w, int num) {
	// The same name can exist in both stages ("textured"): set both.
	for (int i = 0; i < _numUniforms; i++) {
		Uniform &v = _uniforms[i];
		if (v.namePtr != name) {
			if (v.namePtr || strcmp(v.name, name))
				continue;
			v.namePtr = name;
		}
		uint32 n = MIN((uint32)num, v.size);
		float *dest = (v.pixel ? _pixelRegs : _vertexRegs) + v.offset;
		if (memcmp(dest, w, n * 4)) {
			memcpy(dest, w, n * 4);
			_dirty = true;
		}
	}
}

void Program::setUniformArray(const char *name, const float *w, int count) {
	// Either the whole array under one name (count > 1) or one entry per
	// element, "name[i]"
	for (int i = 0; i < _numUniforms; i++) {
		Uniform &v = _uniforms[i];
		if (!strcmp(v.name, name)) {
			float *dest = (v.pixel ? _pixelRegs : _vertexRegs) + v.offset;
			memcpy(dest, w, count * 16);
			_dirty = true;
			return;
		}
	}
	char buf[64];
	for (int k = 0; k < count; k++) {
		snprintf(buf, sizeof(buf), "%s[%d]", name, k);
		for (int i = 0; i < _numUniforms; i++) {
			Uniform &v = _uniforms[i];
			if (!strcmp(v.name, buf)) {
				float *dest = (v.pixel ? _pixelRegs : _vertexRegs) + v.offset;
				memcpy(dest, w + 4 * k, 16);
				_dirty = true;
			}
		}
	}
}

// ---------------------------------------------------------------- Setup

bool Layer::init(int width, int height) {
	_width = width;
	_height = height;
	_prog = _loadedProg = nullptr;
	_texture = nullptr;
	_depthTexture = nullptr;
	_textureU = _textureV = nullptr;
	_fenceCount = 1;
	_numPendingInvalidates = 0;
	_invalidateAll = false;
	_maxPendingFrees = 1024;
	_pendingFrees = new PendingFree[_maxPendingFrees];
	_numPendingFrees = _pendingFreeBytes = 0;

	memset(&state, 0, sizeof(state));
	state.depthTest = false;
	state.depthWrite = true;
	state.depthFunc = GX2_COMPARE_FUNC_LESS;
	state.blendType = kBlendNormal;
	state.stencilFunc = GX2_COMPARE_FUNC_ALWAYS;
	state.stencilOp = GX2_STENCIL_FUNCTION_KEEP;
	state.colorWrite = true;
	_stateDirty = true;
	_offscreenColor = _offscreenDepth = nullptr;
	_offscreenTexture = nullptr;
	_offscreen = false;
	_sx = _sy = 0;
	_sw = width;
	_sh = height;
	_scissorOn = false;
	_scx = _scy = _scw = _sch = 0;
	_clearColor[0] = _clearColor[1] = _clearColor[2] = _clearColor[3] = 0.0f;

	// 4 MB ring for sprites, text, primitives and per-frame actor vertices.
	// When it is full, wait for the GPU and start over.
	_ringSize = 4 * 1024 * 1024;
	_ringPos = 0;
	_ring = (uint8 *)memalign(256, _ringSize);

	_context = (GX2ContextState *)memalign(GX2_CONTEXT_STATE_ALIGNMENT, sizeof(GX2ContextState));

	GX2ColorBuffer *cb = new GX2ColorBuffer;
	memset(cb, 0, sizeof(*cb));
	cb->surface.use = (GX2SurfaceUse)(GX2_SURFACE_USE_TEXTURE | GX2_SURFACE_USE_COLOR_BUFFER);
	cb->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	cb->surface.width = width;
	cb->surface.height = height;
	cb->surface.depth = 1;
	cb->surface.mipLevels = 1;
	cb->surface.format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
	cb->surface.aa = GX2_AA_MODE1X;
	cb->surface.tileMode = GX2_TILE_MODE_DEFAULT;
	cb->viewNumSlices = 1;
	GX2CalcSurfaceSizeAndAlignment(&cb->surface);
	GX2InitColorBufferRegs(cb);
	cb->surface.image = memalign(cb->surface.alignment, cb->surface.imageSize);
	_colorBuffer = cb;

	GX2DepthBuffer *db = new GX2DepthBuffer;
	memset(db, 0, sizeof(*db));
	db->surface.use = GX2_SURFACE_USE_DEPTH_BUFFER;
	db->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	db->surface.width = width;
	db->surface.height = height;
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
	_depthBuffer = db;

	GX2Surface *lin = new GX2Surface;
	memset(lin, 0, sizeof(*lin));
	lin->dim = GX2_SURFACE_DIM_TEXTURE_2D;
	lin->width = width;
	lin->height = height;
	lin->depth = 1;
	lin->mipLevels = 1;
	lin->format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8;
	lin->aa = GX2_AA_MODE1X;
	lin->use = GX2_SURFACE_USE_TEXTURE;
	lin->tileMode = GX2_TILE_MODE_LINEAR_ALIGNED;
	GX2CalcSurfaceSizeAndAlignment(lin);
	lin->image = memalign(lin->alignment, lin->imageSize);
	_linear = lin;

	if (!_ring || !_context || !cb->surface.image || !db->surface.image || !lin->image) {
		warning("GX2: out of memory for the renderer");
		return false;
	}

	SDL_AddEventWatch(foregroundWatch, nullptr);
	if (!s_foreground)
		return false;

	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, cb->surface.image, cb->surface.imageSize);
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, db->surface.image, db->surface.imageSize);
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, lin->image, lin->imageSize);
	GX2SetupContextStateEx(_context, TRUE);
	GX2SetContextState(_context);
	s_contextReady = true;
	_acquired = false;
	acquire();
	clear(true, true, true);
	return true;
}

void Layer::shutdown() {
	destroyOffscreenTarget();
	SDL_DelEventWatch(foregroundWatch, nullptr);
	if (s_foreground && s_contextReady)
		GX2DrawDone();
	s_contextReady = false;
	for (uint32 i = 0; i < _numPendingFrees; i++)
		free(_pendingFrees[i].p);
	_numPendingFrees = 0;
	delete[] _pendingFrees;
	GX2ColorBuffer *cb = (GX2ColorBuffer *)_colorBuffer;
	GX2DepthBuffer *db = (GX2DepthBuffer *)_depthBuffer;
	GX2Surface *lin = (GX2Surface *)_linear;
	if (cb) { free(cb->surface.image); delete cb; }
	if (db) { free(db->surface.image); delete db; }
	if (lin) { free(lin->image); delete lin; }
	free(_ring);
	free(_context);
	_colorBuffer = _depthBuffer = _linear = nullptr;
	_ring = nullptr;
	_context = nullptr;
}

bool Layer::acquire() {
	if (!s_foreground || !s_contextReady)
		return false;
	if (_acquired)
		return true;
	GX2SetContextState(_context);
	GX2SetColorBuffer((GX2ColorBuffer *)(_offscreen ? _offscreenColor : _colorBuffer), GX2_RENDER_TARGET_0);
	GX2SetDepthBuffer((GX2DepthBuffer *)(_offscreen ? _offscreenDepth : _depthBuffer));
	applyViewport();
	GX2SetShaderMode(GX2_SHADER_MODE_UNIFORM_REGISTER);
	GX2SetLineWidth(1.0f);
	_acquired = true;
	_stateDirty = true;
	_loadedProg = nullptr;
	// Tell the GPU about data written while in the background
	for (uint32 i = 0; i < _numPendingInvalidates; i++)
		GX2Invalidate(_pendingInvalidates[i].mode, _pendingInvalidates[i].p, _pendingInvalidates[i].size);
	_numPendingInvalidates = 0;
	if (_invalidateAll) {
		// More than 64 pieces: invalidate the whole ring
		GX2Invalidate(GX2_INVALIDATE_MODE_ATTRIBUTE_BUFFER, _ring, _ringSize);
		_invalidateAll = false;
	}
	return true;
}

void Layer::flushCache(void *p, uint32 size, GX2InvalidateMode mode) {
	if (!p || !size)
		return;
	if (s_foreground && s_contextReady) {
		GX2Invalidate((GX2InvalidateMode)(mode | GX2_INVALIDATE_MODE_CPU), p, size);
		return;
	}
	DCFlushRange(p, size);
	if (_numPendingInvalidates < ARRAYSIZE(_pendingInvalidates)) {
		_pendingInvalidates[_numPendingInvalidates].p = p;
		_pendingInvalidates[_numPendingInvalidates].size = size;
		_pendingInvalidates[_numPendingInvalidates].mode = mode;
		_numPendingInvalidates++;
	} else {
		_invalidateAll = true;
	}
}

// ---------------------------------------------------------------- State

void Layer::applyState() {
	GX2SetDepthStencilControl(state.depthTest, state.depthTest && state.depthWrite, state.depthFunc,
	                          state.stencilTest, state.stencilTest,
	                          state.stencilFunc, state.stencilOp, state.stencilOp, state.stencilOp,
	                          state.stencilFunc, state.stencilOp, state.stencilOp, state.stencilOp);
	GX2SetStencilMask(0xff, 0xff, state.stencilRef, 0xff, 0xff, state.stencilRef);
	GX2SetCullOnlyControl(state.frontCW ? GX2_FRONT_FACE_CW : GX2_FRONT_FACE_CCW, FALSE, state.cull);
	GX2SetBlendControl(GX2_RENDER_TARGET_0, GX2_BLEND_MODE_SRC_ALPHA,
	                   state.blendType == kBlendAdditive ? GX2_BLEND_MODE_ONE : GX2_BLEND_MODE_INV_SRC_ALPHA,
	                   GX2_BLEND_COMBINE_MODE_ADD, state.glAlpha ? TRUE : FALSE,
	                   GX2_BLEND_MODE_ONE, state.glAlpha ? GX2_BLEND_MODE_INV_SRC_ALPHA : GX2_BLEND_MODE_ZERO,
	                   GX2_BLEND_COMBINE_MODE_ADD);
	GX2SetColorControl(GX2_LOGIC_OP_COPY, state.blend ? 1 : 0, FALSE, state.colorWrite ? TRUE : FALSE);
	_stateDirty = false;
}

void Layer::loadUniforms() {
	Program *p = _prog;
	WHBGfxShaderGroup *g = (WHBGfxShaderGroup *)p->_group;
	if (_loadedProg != p) {
		GX2SetFetchShader(&g->fetchShader);
		GX2SetVertexShader(g->vertexShader);
		GX2SetPixelShader(g->pixelShader);
		p->_dirty = true;
	}
	if (p->_dirty) {
		if (p->_vertexRegCount)
			GX2SetVertexUniformReg(0, p->_vertexRegCount, p->_vertexRegs);
		if (p->_pixelRegCount)
			GX2SetPixelUniformReg(0, p->_pixelRegCount, p->_pixelRegs);
		p->_dirty = false;
	}
	_loadedProg = p;
}

// ---------------------------------------------------------------- Drawing

void Layer::setBuffer(uint32 slot, const void *data, uint32 size, uint32 stride) {
	if (!acquire())
		return;
	GX2SetAttribBuffer(slot, size, stride, data);
}

void Layer::bindTextures() {
	if (_texture && _prog->_texLoc >= 0) {
		GX2SetPixelTexture(&_texture->tex, _prog->_texLoc);
		GX2SetPixelSampler(&_texture->sampler, _prog->_texLoc);
		const_cast<GpuTexture *>(_texture)->lastUsed = _fenceCount;
	}
	if (_depthTexture && _prog->_zLoc >= 0) {
		GX2SetPixelTexture(&_depthTexture->tex, _prog->_zLoc);
		GX2SetPixelSampler(&_depthTexture->sampler, _prog->_zLoc);
		const_cast<GpuTexture *>(_depthTexture)->lastUsed = _fenceCount;
	}
	if (_textureU && _prog->_uLoc >= 0) {
		GX2SetPixelTexture(&_textureU->tex, _prog->_uLoc);
		GX2SetPixelSampler(&_textureU->sampler, _prog->_uLoc);
		const_cast<GpuTexture *>(_textureU)->lastUsed = _fenceCount;
	}
	if (_textureV && _prog->_vLoc >= 0) {
		GX2SetPixelTexture(&_textureV->tex, _prog->_vLoc);
		GX2SetPixelSampler(&_textureV->sampler, _prog->_vLoc);
		const_cast<GpuTexture *>(_textureV)->lastUsed = _fenceCount;
	}
}

void Layer::draw(GX2PrimitiveMode mode, uint32 num, uint32 first) {
	if (!_prog || !num || !acquire())
		return;
	if (_stateDirty)
		applyState();
	loadUniforms();
	bindTextures();
	GX2DrawEx(mode, num, first, 1);
}

void Layer::drawIndexed(GX2PrimitiveMode mode, uint32 num, const uint16 *idx) {
	if (!_prog || !num || !acquire())
		return;
	if (_stateDirty)
		applyState();
	loadUniforms();
	bindTextures();
	GX2DrawIndexedEx(mode, num, GX2_INDEX_TYPE_U16, idx, 0, 1);
}

void Layer::clear(bool color, bool depth, bool stencil, uint8 stencilValue) {
	if (!acquire())
		return;
	GX2DepthBuffer *db = (GX2DepthBuffer *)(_offscreen ? _offscreenDepth : _depthBuffer);
	if (color)
		GX2ClearColor((GX2ColorBuffer *)(_offscreen ? _offscreenColor : _colorBuffer), _clearColor[0], _clearColor[1], _clearColor[2], _clearColor[3]);
	if (depth || stencil) {
		int mode = (depth ? GX2_CLEAR_FLAGS_DEPTH : 0) | (stencil ? GX2_CLEAR_FLAGS_STENCIL : 0);
		db->stencilClear = stencilValue;
		GX2ClearDepthStencilEx(db, 1.0f, stencilValue, (GX2ClearFlags)mode);
	}
	// Clearing changes the GPU state: restore our context
	_acquired = false;
	acquire();
}

// ---------------------------------------------------------------- Memory

void *Layer::allocRing(const void *data, uint32 size) {
	uint32 g = (size + 63) & ~63u;
	if (g > _ringSize)
		return nullptr;
	if (_ringPos + g > _ringSize) {
		// Full: let the GPU finish, then start over
		waitForGpu();
	}
	uint8 *p = _ring + _ringPos;
	_ringPos += g;
	if (data)
		memcpy(p, data, size);
	flushCache(p, size, GX2_INVALIDATE_MODE_ATTRIBUTE_BUFFER);
	return p;
}

void *Layer::allocStatic(const void *data, uint32 size) {
	void *p = memalign(64, (size + 63) & ~63u);
	if (!p)
		return nullptr;
	if (data)
		memcpy(p, data, size);
	flushCache(p, size, GX2_INVALIDATE_MODE_ATTRIBUTE_BUFFER);
	return p;
}

void Layer::flushStatic(void *p, uint32 size) {
	flushCache(p, size, GX2_INVALIDATE_MODE_ATTRIBUTE_BUFFER);
}

void Layer::freeStatic(void *p) {
	if (p)
		freeLater(p, 0);
}

void Layer::freeLater(void *p, uint32 size) {
	// The GPU may still read from it: free it after the next wait
	if (!s_contextReady) {
		free(p);
		return;
	}
	if (_numPendingFrees == _maxPendingFrees || _pendingFreeBytes > 16 * 1024 * 1024)
		waitForGpu();
	_pendingFrees[_numPendingFrees].p = p;
	_pendingFrees[_numPendingFrees].size = size;
	_numPendingFrees++;
	_pendingFreeBytes += size;
}

void Layer::waitIfInUse(uint32 lastUsed) {
	if (lastUsed == _fenceCount)
		waitForGpu();
}

void Layer::waitForGpu() {
	if (s_foreground && s_contextReady)
		GX2DrawDone();
	_fenceCount++;
	_ringPos = 0;
	for (uint32 i = 0; i < _numPendingFrees; i++)
		free(_pendingFrees[i].p);
	_numPendingFrees = 0;
	_pendingFreeBytes = 0;
}

// ---------------------------------------------------------------- Textures

static void setupSampler(GpuTexture *t, bool repeat, bool smooth) {
	GX2InitSampler(&t->sampler, repeat ? GX2_TEX_CLAMP_MODE_WRAP : GX2_TEX_CLAMP_MODE_CLAMP,
	               smooth ? GX2_TEX_XY_FILTER_MODE_LINEAR : GX2_TEX_XY_FILTER_MODE_POINT);
	GX2InitSamplerZMFilter(&t->sampler, GX2_TEX_Z_FILTER_MODE_NONE, GX2_TEX_MIP_FILTER_MODE_NONE);
	GX2InitSamplerLOD(&t->sampler, 0.0f, 0.0f, 0.0f);
}

static void setupSurface(GX2Surface &s, int width, int height, GX2TileMode tileMode,
                              GX2SurfaceFormat format = GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8) {
	memset(&s, 0, sizeof(s));
	s.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	s.width = width;
	s.height = height;
	s.depth = 1;
	s.mipLevels = 1;
	s.format = format;
	s.aa = GX2_AA_MODE1X;
	s.use = GX2_SURFACE_USE_TEXTURE;
	s.tileMode = tileMode;
	GX2CalcSurfaceSizeAndAlignment(&s);
}

GpuTexture *Layer::createTexture(const uint8 *rgba, int width, int height, bool repeat, bool smooth) {
	GpuTexture *t = new GpuTexture;
	memset(t, 0, sizeof(*t));
	if (width <= 0 || height <= 0) {
		width = height = 1;
		rgba = nullptr;
	}
	// Tile only in the foreground (GX2CopySurface is a draw command) and unless
	// disabled (gx2_tiling=false, for comparison).
	bool tiled = s_foreground && s_contextReady && width >= 32 && height >= 32 &&
	               (!ConfMan.hasKey("gx2_tiling") || ConfMan.getBool("gx2_tiling"));
	GX2Surface &s = t->tex.surface;
	setupSurface(s, width, height, tiled ? GX2_TILE_MODE_DEFAULT : GX2_TILE_MODE_LINEAR_ALIGNED);
	t->tex.viewNumSlices = 1;
	t->tex.viewNumMips = 1;
	t->tex.compMap = 0x00010203;
	t->bpp = 4;
	s.image = memalign(s.alignment, s.imageSize);
	if (!s.image) {
		warning("GX2: out of memory for a texture %dx%d", width, height);
		delete t;
		return nullptr;
	}
	if (tiled) {
		GX2Surface q;
		setupSurface(q, width, height, GX2_TILE_MODE_LINEAR_SPECIAL);
		q.image = memalign(q.alignment, q.imageSize);
		if (!q.image) {
			tiled = false;
		} else {
			for (int y = 0; y < height; y++) {
				if (rgba)
					memcpy((uint8 *)q.image + (size_t)y * q.pitch * 4, rgba + (size_t)y * width * 4, width * 4);
				else
					memset((uint8 *)q.image + (size_t)y * q.pitch * 4, 0, width * 4);
			}
			acquire();
			GX2Invalidate(GX2_INVALIDATE_MODE_CPU, q.image, q.imageSize);
			GX2Invalidate(GX2_INVALIDATE_MODE_CPU, s.image, s.imageSize);
			GX2CopySurface(&q, 0, 0, &s, 0, 0);
			GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, s.image, s.imageSize);
			// GX2CopySurface changes the GPU state
			_acquired = false;
			acquire();
			freeLater(q.image, q.imageSize);
		}
	}
	if (!tiled) {
		if (s.tileMode != GX2_TILE_MODE_LINEAR_ALIGNED) {
			free(s.image);
			setupSurface(s, width, height, GX2_TILE_MODE_LINEAR_ALIGNED);
			s.image = memalign(s.alignment, s.imageSize);
			if (!s.image) {
				delete t;
				return nullptr;
			}
		}
		for (int y = 0; y < height; y++) {
			if (rgba)
				memcpy((uint8 *)s.image + (size_t)y * s.pitch * 4, rgba + (size_t)y * width * 4, width * 4);
			else
				memset((uint8 *)s.image + (size_t)y * s.pitch * 4, 0, width * 4);
		}
		flushCache(s.image, s.imageSize, GX2_INVALIDATE_MODE_TEXTURE);
	}
	GX2InitTextureRegs(&t->tex);
	setupSampler(t, repeat, smooth);
	return t;
}

GpuTexture *Layer::createLinearTexture(int width, int height, int bpp, bool smooth) {
	GpuTexture *t = new GpuTexture;
	memset(t, 0, sizeof(*t));
	GX2Surface &s = t->tex.surface;
	// RGB565 as UNORM_R5_G6_B5. The GPU expects the 16-bit values byte-swapped
	// (see updateTexture).
	setupSurface(s, width, height, GX2_TILE_MODE_LINEAR_ALIGNED,
	                   bpp == 1 ? GX2_SURFACE_FORMAT_UNORM_R8 :
	                   bpp == 2 ? GX2_SURFACE_FORMAT_UNORM_R5_G6_B5 : GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8);
	t->tex.viewNumSlices = 1;
	t->tex.viewNumMips = 1;
	// After the swap, red is in the low bits, so red and blue are exchanged. A
	// single plane (bpp 1) goes to all four channels.
	t->tex.compMap = bpp == 1 ? 0x00000000 : bpp == 2 ? 0x02010003 : 0x00010203;
	t->linear = true;
	t->bpp = bpp;
	s.image = memalign(s.alignment, s.imageSize);
	if (!s.image) {
		delete t;
		return nullptr;
	}
	memset(s.image, 0, s.imageSize);
	flushCache(s.image, s.imageSize, GX2_INVALIDATE_MODE_TEXTURE);
	GX2InitTextureRegs(&t->tex);
	setupSampler(t, false, smooth);
	return t;
}

void Layer::updateTexture(GpuTexture *t, const uint8 *rgba, int width, int height, int pitchBytes) {
	if (!t || !t->linear)
		return;
	waitIfInUse(t->lastUsed);
	GX2Surface &s = t->tex.surface;
	width = MIN(width, (int)s.width);
	height = MIN(height, (int)s.height);
	int bpp = t->bpp ? t->bpp : 4;
	if (bpp == 2) {
		// The GPU reads 16-bit texels in the opposite byte order. Swap two
		// pixels at a time while copying.
		for (int y = 0; y < height; y++) {
			const uint32 *q = (const uint32 *)(rgba + (size_t)y * pitchBytes);
			uint32 *z = (uint32 *)((uint8 *)s.image + (size_t)y * s.pitch * 2);
			int n = width / 2;
			for (int x = 0; x < n; x++) {
				uint32 w = q[x];
				z[x] = ((w & 0x00FF00FFu) << 8) | ((w >> 8) & 0x00FF00FFu);
			}
			if (width & 1) {
				uint16 w = ((const uint16 *)q)[width - 1];
				((uint16 *)z)[width - 1] = (uint16)((w << 8) | (w >> 8));
			}
		}
	} else {
		for (int y = 0; y < height; y++)
			memcpy((uint8 *)s.image + (size_t)y * s.pitch * bpp, rgba + (size_t)y * pitchBytes, width * bpp);
	}
	flushCache(s.image, s.pitch * bpp * height, GX2_INVALIDATE_MODE_TEXTURE);
}

void Layer::destroyTexture(GpuTexture *t) {
	if (!t)
		return;
	if (_texture == t)
		_texture = nullptr;
	if (_depthTexture == t)
		_depthTexture = nullptr;
	if (_textureU == t)
		_textureU = nullptr;
	if (_textureV == t)
		_textureV = nullptr;
	freeLater(t->tex.surface.image, t->tex.surface.imageSize);
	delete t;
}

// ---------------------------------------------------------------- Present

bool Layer::present(bool tv, bool drc) {
	if (!acquire())
		return false;
	// Like SDL in WIIU_SDL_RenderPresent: copy the color buffer (scaled) to the
	// scan buffers and swap. The frame never leaves the GPU.
	GX2ColorBuffer *cb = (GX2ColorBuffer *)_colorBuffer;
	if (tv)
		GX2CopyColorBufferToScanBuffer(cb, GX2_SCAN_TARGET_TV);
	if (drc)
		GX2CopyColorBufferToScanBuffer(cb, GX2_SCAN_TARGET_DRC);
	GX2SwapScanBuffers();
	GX2Flush();
	_acquired = false;
	waitForGpu();
	return true;
}

// ---------------------------------------------------------------- Readback

const uint8 *Layer::readFrame(uint32 &pitchPixels) {
	GX2Surface *lin = (GX2Surface *)_linear;
	pitchPixels = lin->pitch;
	if (!acquire())
		return nullptr;
	GX2CopySurface(&((GX2ColorBuffer *)_colorBuffer)->surface, 0, 0, lin, 0, 0);
	_acquired = false;
	waitForGpu();
	DCInvalidateRange(lin->image, lin->imageSize);
	return (const uint8 *)lin->image;
}

GpuTexture *Layer::copyFrameToTexture() {
	if (!acquire())
		return nullptr;
	GpuTexture *t = new GpuTexture;
	memset(t, 0, sizeof(*t));
	GX2Surface &s = t->tex.surface;
	setupSurface(s, _width, _height, GX2_TILE_MODE_DEFAULT);
	t->tex.viewNumSlices = 1;
	t->tex.viewNumMips = 1;
	t->tex.compMap = 0x00010203;
	s.image = memalign(s.alignment, s.imageSize);
	if (!s.image) {
		delete t;
		return nullptr;
	}
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, s.image, s.imageSize);
	GX2CopySurface(&((GX2ColorBuffer *)_colorBuffer)->surface, 0, 0, &s, 0, 0);
	GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, s.image, s.imageSize);
	_acquired = false;
	acquire();
	GX2InitTextureRegs(&t->tex);
	setupSampler(t, false, true);
	return t;
}

// ---------------------------------------------------------------- For Tetraedge

void Layer::setClearColor(float r, float g, float b, float a) {
	_clearColor[0] = r;
	_clearColor[1] = g;
	_clearColor[2] = b;
	_clearColor[3] = a;
}

int Layer::targetWidth() const {
	if (_offscreen && _offscreenColor)
		return ((GX2ColorBuffer *)_offscreenColor)->surface.width;
	return _width;
}

int Layer::targetHeight() const {
	if (_offscreen && _offscreenColor)
		return ((GX2ColorBuffer *)_offscreenColor)->surface.height;
	return _height;
}

void Layer::applyViewport() {
	int zb = targetWidth(), zh = targetHeight();
	GX2SetViewport((float)_sx, (float)_sy, (float)_sw, (float)_sh, 0.0f, 1.0f);
	int x0 = 0, y0 = 0, x1 = zb, y1 = zh;
	if (_scissorOn) {
		x0 = MAX(0, _scx);
		y0 = MAX(0, _scy);
		x1 = MIN(zb, _scx + _scw);
		y1 = MIN(zh, _scy + _sch);
		if (x1 < x0) x1 = x0;
		if (y1 < y0) y1 = y0;
	}
	// Always clip to the target: unlike GL, GX2 does not protect the pixels
	// outside of it.
	GX2SetScissor(x0, y0, x1 - x0, y1 - y0);
}

void Layer::setViewport(int x, int y, int w, int h) {
	if (x == _sx && y == _sy && w == _sw && h == _sh)
		return;
	_sx = x;
	_sy = y;
	_sw = w;
	_sh = h;
	if (_acquired)
		applyViewport();
}

void Layer::setScissor(bool on, int x, int y, int w, int h) {
	if (on == _scissorOn && (!on || (x == _scx && y == _scy && w == _scw && h == _sch)))
		return;
	_scissorOn = on;
	_scx = x;
	_scy = y;
	_scw = w;
	_sch = h;
	if (_acquired)
		applyViewport();
}

GpuTexture *Layer::createOffscreenTarget(int width, int height, uint32 compMap) {
	destroyOffscreenTarget();
	GX2ColorBuffer *cb = new GX2ColorBuffer;
	memset(cb, 0, sizeof(*cb));
	cb->surface.use = (GX2SurfaceUse)(GX2_SURFACE_USE_TEXTURE | GX2_SURFACE_USE_COLOR_BUFFER);
	cb->surface.dim = GX2_SURFACE_DIM_TEXTURE_2D;
	cb->surface.width = width;
	cb->surface.height = height;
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
	db->surface.width = width;
	db->surface.height = height;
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
		warning("GX2: out of memory for an offscreen target %dx%d", width, height);
		return nullptr;
	}
	memset(cb->surface.image, 0, cb->surface.imageSize);
	DCFlushRange(cb->surface.image, cb->surface.imageSize);
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, cb->surface.image, cb->surface.imageSize);
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, db->surface.image, db->surface.imageSize);
	_offscreenColor = cb;
	_offscreenDepth = db;

	GpuTexture *t = new GpuTexture;
	memset(t, 0, sizeof(*t));
	t->tex.surface = cb->surface;
	t->tex.viewNumSlices = 1;
	t->tex.viewNumMips = 1;
	t->tex.compMap = compMap;
	t->bpp = 4;
	GX2InitTextureRegs(&t->tex);
	setupSampler(t, false, true);
	_offscreenTexture = t;
	return t;
}

void Layer::destroyOffscreenTarget() {
	if (_offscreen)
		setOffscreenTarget(false);
	if (!_offscreenColor)
		return;
	GX2ColorBuffer *cb = (GX2ColorBuffer *)_offscreenColor;
	GX2DepthBuffer *db = (GX2DepthBuffer *)_offscreenDepth;
	if (_texture == _offscreenTexture)
		_texture = nullptr;
	// The GPU reads the images until the next wait
	freeLater(cb->surface.image, cb->surface.imageSize);
	freeLater(db->surface.image, db->surface.imageSize);
	delete cb;
	delete db;
	delete _offscreenTexture;
	_offscreenColor = _offscreenDepth = nullptr;
	_offscreenTexture = nullptr;
}

void Layer::setOffscreenTarget(bool offscreen) {
	if (offscreen && !_offscreenColor)
		return;
	if (offscreen == _offscreen)
		return;
	if (_offscreen && acquire()) {
		// Finished drawing: flush the color buffer so that it can be read as a
		// texture
		GX2ColorBuffer *cb = (GX2ColorBuffer *)_offscreenColor;
		GX2Invalidate(GX2_INVALIDATE_MODE_COLOR_BUFFER, cb->surface.image, cb->surface.imageSize);
		GX2Invalidate(GX2_INVALIDATE_MODE_TEXTURE, cb->surface.image, cb->surface.imageSize);
	}
	_offscreen = offscreen;
	_acquired = false;
	acquire();
}

void Layer::copyFromTarget(GpuTexture *t, int x, int y, int w, int h) {
	if (!t || !acquire())
		return;
	GX2Surface *q = &((GX2ColorBuffer *)(_offscreen ? _offscreenColor : _colorBuffer))->surface;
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
	// GX2CopySurface changes the GPU state
	_acquired = false;
	acquire();
}

bool Layer::readTexture(const GpuTexture *t, uint8 *rgba) {
	if (!t || !acquire())
		return false;
	const GX2Surface *q = &t->tex.surface;
	GX2Surface lin;
	setupSurface(lin, q->width, q->height, GX2_TILE_MODE_LINEAR_ALIGNED);
	lin.image = memalign(lin.alignment, lin.imageSize);
	if (!lin.image)
		return false;
	GX2Invalidate(GX2_INVALIDATE_MODE_CPU, lin.image, lin.imageSize);
	GX2CopySurface(q, 0, 0, &lin, 0, 0);
	_acquired = false;
	waitForGpu();
	DCInvalidateRange(lin.image, lin.imageSize);
	for (uint32 y = 0; y < q->height; y++)
		memcpy(rgba + (size_t)y * q->width * 4, (uint8 *)lin.image + (size_t)y * lin.pitch * 4, q->width * 4);
	free(lin.image);
	return true;
}

void Layer::presentViaSdl() {
	if (!inForeground()) {
		release();
		return;
	}
	uint32 pitch = 0;
	const uint8 *image = readFrame(pitch);
	Graphics::Surface *s = image ? g_system->lockScreen() : nullptr;
	if (s) {
		int b = MIN<int>(s->w, _width), h = MIN<int>(s->h, _height);
		const Graphics::PixelFormat &f = s->format;
		if (f.bytesPerPixel == 2 && f.rShift == 11 && f.gShift == 5 && f.bShift == 0 && f.rLoss == 3 && f.gLoss == 2) {
			for (int y = 0; y < h; y++) {
				const uint32 *q = (const uint32 *)(image + (size_t)y * pitch * 4);
				uint16 *z = (uint16 *)s->getBasePtr(0, y);
				for (int x = 0; x < b; x++) {
					uint32 p = q[x];
					z[x] = (uint16)(((p >> 16) & 0xF800) | ((p >> 13) & 0x07E0) | ((p >> 11) & 0x001F));
				}
			}
		} else {
			for (int y = 0; y < h; y++) {
				const uint8 *q = image + (size_t)y * pitch * 4;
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
	release();
}

void Layer::endFrame() {
	if (!inForeground()) {
		release();
		return;
	}
	SDL_Window *w = SDL_GetWindowFromID(1);
	bool directPresent = !ConfMan.hasKey("gx2_direct") || ConfMan.getBool("gx2_direct");
	if (!directPresent || (w && SDL_IsScreenKeyboardShown(w))) {
		presentViaSdl();
		return;
	}
	uint32 flags = w ? SDL_GetWindowFlags(w) : 0;
	present(!(flags & SDL_WINDOW_WIIU_GAMEPAD_ONLY), !(flags & SDL_WINDOW_WIIU_TV_ONLY));
}

} // End of namespace Gx2
} // End of namespace Grim

#endif
