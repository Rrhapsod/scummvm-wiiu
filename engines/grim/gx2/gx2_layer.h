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
 * A thin layer over GX2 for the GX2 renderers. It provides what GfxOpenGLS
 * expects from OpenGL: programs with their own uniforms, a state machine for
 * blending, depth and stencil, textures and vertex buffers.
 *
 * Constraints on the Wii U:
 *  - SDL owns GX2 and ProcUI. This layer draws with its own GX2ContextState and
 *    its own buffers in MEM2. SDL restores its context before it draws.
 *  - In the background (HOME menu) the main thread keeps running but must not
 *    issue any GX2 command, or the system crashes.
 *  - Textures use memalign, not GX2R.
 *  - Large textures are tiled (LINEAR_SPECIAL + GX2CopySurface) for speed.
 *  - Uniform registers are global per stage in GX2 but belong to the program in
 *    OpenGL. Each program keeps its values and loads them when needed.
 *  - The CPU must not overwrite what the GPU still reads. The renderer waits
 *    once per frame; data that changes within a frame goes into a ring that
 *    starts over after the wait.
 */

#ifndef GRIM_GX2_LAYER_H
#define GRIM_GX2_LAYER_H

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

/** A vertex attribute: name in the shader, buffer (0..3), offset in the element, format */
struct Attribute {
	const char *name;
	uint32 buffer;
	uint32 offset;
	GX2AttribFormat format;
};

/** A shader pair with its uniform values, like a GL program */
class Program {
public:
	static Program *load(const char *name, const uint8 *gsh, const Attribute *attribs, int count);
	~Program();

	/** Set a uniform; names the compiler removed are ignored */
	void setUniform(const char *name, const float *w, int num);
	void setUniform1(const char *name, float a) { setUniform(name, &a, 1); }
	void setUniform2(const char *name, float a, float b) { float w[2] = { a, b }; setUniform(name, w, 2); }
	void setUniform3(const char *name, float a, float b, float c) { float w[3] = { a, b, c }; setUniform(name, w, 3); }
	void setUniform4(const char *name, float a, float b, float c, float d) { float w[4] = { a, b, c, d }; setUniform(name, w, 4); }
	/** An array vec4 name[n] */
	void setUniformArray(const char *name, const float *w, int count);

	const char *_name;
	void *_group; // WHBGfxShaderGroup
	int _texLoc; // location of the sampler "tex", -1 if none
	int _zLoc; // location of the sampler "texZBuf" (Grim), -1 if none
	int _uLoc; // locations of "texU" and "texV" (YUV movies), -1 if none
	int _vLoc;
	struct Uniform {
		const char *name;
		const char *namePtr; // last address passed for this name
		uint32 offset;
		uint32 size; // in 32-bit values (one element for arrays)
		bool pixel;
	};
	Uniform *_uniforms;
	int _numUniforms;
	const char *_missing[16];
	int _numMissing;
	float *_vertexRegs, *_pixelRegs; // copies of the registers
	uint32 _vertexRegCount, _pixelRegCount; // number of values to load
	bool _dirty;

private:
	Program() {}
	int find(const char *name);
};

/** A texture with its sampler */
struct GpuTexture {
	GX2Texture tex;
	GX2Sampler sampler;
	uint32 lastUsed; // fence count when it was last drawn
	bool linear; // for movie frames: rewritten every frame
	int bpp;
};

/** The two glBlendFunc variants that Grim uses */
enum BlendType { kBlendNormal = 0, kBlendAdditive = 1 };

/** The state that the GL renderer controls with glEnable/glDisable */
struct RenderState {
	bool blend;
	BlendType blendType;
	bool depthTest;
	bool depthWrite;
	GX2CompareFunction depthFunc;
	bool cull; // GL_CULL_FACE (back faces)
	bool frontCW; // glFrontFace(GL_CW)
	bool stencilTest;
	GX2CompareFunction stencilFunc;
	GX2StencilFunction stencilOp; // the same for all three cases, as in Grim
	uint8 stencilRef;
	bool colorWrite;
	bool glAlpha; // alpha like glBlendFuncSeparate(.., ONE, ONE_MINUS_SRC_ALPHA) (Tetraedge)
};

/** The graphics layer; there is exactly one */
class Layer {
public:
	bool init(int width, int height);
	void shutdown();

	/** May GX2 commands be issued now? */
	bool inForeground() const;

	/** Activate our context if SDL used GX2 in the meantime */
	bool acquire();
	/** SDL used GX2 (after updateScreen etc.): activate our context again next time */
	void release() { _acquired = false; }

	// ---- GL-like state
	RenderState state;
	void stateChanged() { _stateDirty = true; }

	// ---- Drawing
	void setProgram(Program *p) { _prog = p; }
	void setTexture(const GpuTexture *t) { _texture = t; }
	/** Second texture: depth of the background for Grim actors */
	void setDepthTexture(const GpuTexture *t) { _depthTexture = t; }
	/** Planes U and V of a movie frame (Y is the main texture) */
	void setChromaTextures(const GpuTexture *u, const GpuTexture *v) { _textureU = u; _textureV = v; }
	void setBuffer(uint32 slot, const void *data, uint32 size, uint32 stride);
	void draw(GX2PrimitiveMode mode, uint32 num, uint32 first = 0);
	void drawIndexed(GX2PrimitiveMode mode, uint32 num, const uint16 *idx);

	void clear(bool color, bool depth, bool stencil, uint8 stencilValue = 0xff);

	// ---- For the fixed-function emulation of the Tetraedge engine
	/** Color used by clear() (Grim: always 0) */
	void setClearColor(float r, float g, float b, float a);
	/** Viewport in pixels of the current target, y from the top */
	void setViewport(int x, int y, int w, int h);
	/** Like glScissor, but y from the top; off = whole target */
	void setScissor(bool on, int x, int y, int w, int h);
	int targetWidth() const;
	int targetHeight() const;
	/**
	 * Second render target with its own depth buffer (shadow image), returned
	 * as a texture. compMap selects the channels (0x00000003 = R,R,R,A like
	 * GL_LUMINANCE_ALPHA).
	 */
	GpuTexture *createOffscreenTarget(int width, int height, uint32 compMap);
	void destroyOffscreenTarget();
	/** Switch between the main and the offscreen target; switching back makes the image readable */
	void setOffscreenTarget(bool offscreen);
	bool isOffscreen() const { return _offscreen; }
	/** Copy a region of the current target (y from the top) to the start of a texture */
	void copyFromTarget(GpuTexture *t, int x, int y, int w, int h);
	/** Read a texture as tightly packed RGBA, rows in memory order */
	bool readTexture(const GpuTexture *t, uint8 *rgba);
	/** Show the finished frame through SDL (readback and conversion) */
	void presentViaSdl();
	/** Show the finished frame directly, or through SDL while the software keyboard is open */
	void endFrame();

	// ---- Memory
	/** Space in the ring for this frame (64-byte aligned); copies data into it */
	void *allocRing(const void *data, uint32 size);
	/** Persistent buffer for vertices or indices, already flushed */
	void *allocStatic(const void *data, uint32 size);
	void freeStatic(void *p);
	/** Call after the CPU wrote to a persistent buffer */
	void flushStatic(void *p, uint32 size);

	GpuTexture *createTexture(const uint8 *rgba, int width, int height, bool repeat, bool smooth);
	/**
	 * For movie frames; bpp 4 = RGBA8, bpp 2 = RGB565 like the screen (R in the
	 * high bits), bpp 1 = a single plane (R8), such as Y, U or V
	 */
	GpuTexture *createLinearTexture(int width, int height, int bpp = 4, bool smooth = false);
	void updateTexture(GpuTexture *t, const uint8 *rgba, int width, int height, int pitchBytes);
	void destroyTexture(GpuTexture *t);
	/** Wait if the GPU may still read data that was last used at this fence count */
	void waitIfInUse(uint32 lastUsed);

	/** GX2DrawDone: all drawing is finished and the ring starts over */
	void waitForGpu();
	uint32 fenceCount() const { return _fenceCount; }

	/** Show the finished frame directly on TV/GamePad (without SDL), then wait */
	bool present(bool tv, bool drc);

	/** Read the frame as RGBA, top row first */
	const uint8 *readFrame(uint32 &pitchPixels);
	/** Copy the frame buffer to a texture (storeDisplay) */
	GpuTexture *copyFrameToTexture();

	int width() const { return _width; }
	int height() const { return _height; }

private:
	void applyState();
	void loadUniforms();
	void flushCache(void *p, uint32 size, GX2InvalidateMode mode);
	void freeLater(void *p, uint32 size);

	GX2ContextState *_context;
	void *_colorBuffer; // GX2ColorBuffer
	void *_depthBuffer; // GX2DepthBuffer
	void *_linear; // GX2Surface for the readback
	int _width, _height;
	bool _acquired;
	bool _stateDirty;
	Program *_prog, *_loadedProg;
	const GpuTexture *_texture;
	const GpuTexture *_depthTexture;
	const GpuTexture *_textureU;
	const GpuTexture *_textureV;
	void bindTextures();

	uint8 *_ring;
	uint32 _ringSize, _ringPos;
	uint32 _fenceCount;

	struct PendingFree { void *p; uint32 size; };
	PendingFree *_pendingFrees;
	uint32 _numPendingFrees, _maxPendingFrees, _pendingFreeBytes;

	void applyViewport();
	void *_offscreenColor, *_offscreenDepth;
	GpuTexture *_offscreenTexture;
	bool _offscreen;
	int _sx, _sy, _sw, _sh;
	bool _scissorOn;
	int _scx, _scy, _scw, _sch;
	float _clearColor[4];

	struct PendingInvalidate { void *p; uint32 size; GX2InvalidateMode mode; };
	PendingInvalidate _pendingInvalidates[64];
	uint32 _numPendingInvalidates;
	bool _invalidateAll;
};

extern Layer g_layer;

} // End of namespace Gx2
} // End of namespace Grim

#endif
#endif
