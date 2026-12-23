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

#ifndef TETRAEDGE_TE_TE_RENDERER_GX2_H
#define TETRAEDGE_TE_TE_RENDERER_GX2_H

#include "tetraedge/te/te_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "tetraedge/te/te_renderer.h"

namespace Grim {
namespace Gx2 {
class Program;
struct GpuTexture;
}
}

namespace Tetraedge {

/**
 * The engine uses fixed-function OpenGL 1.x. This renderer keeps the GL state
 * itself (matrices, lights, material, texture environment) and passes it to a
 * shader that emulates the fixed function (te/gx2/shader). The order of calls
 * is the same as in TeRendererOpenGL.
 */
class TeRendererGX2 : public TeRenderer {
public:
	// Same values as the GL constants, because TeMesh::getTexEnvMode passes
	// them on
	enum { kEnvModulate = 0x2100, kEnvBlend = 0x0BE2, kEnvReplace = 0x1E01, kEnvCombine = 0x8570 };

	TeRendererGX2();
	~TeRendererGX2() override;

	void clearBuffer(Buffer buf) override;
	void colorMask(bool r, bool g, bool b, bool a) override;
	void disableAllLights() override;
	void disableTexture() override;
	void disableWireFrame() override;
	void disableZBuffer() override;
	void drawLine(const TeVector3f32 &from, const TeVector3f32 &to) override;
	void enableAllLights() override;
	void enableTexture() override;
	void enableWireFrame() override;
	void enableZBuffer() override;
	void init(uint width, uint height) override;
	void loadProjectionMatrix(const TeMatrix4x4 &matrix) override;
	Common::String renderer() override;
	void renderTransparentMeshes() override;
	void reset() override;
	void setClearColor(const TeColor &col) override;
	void setCurrentColor(const TeColor &col) override;
	void setMatrixMode(enum MatrixMode mode) override;
	void setViewport(int x, int y, int w, int h) override;
	void shadowMode(enum ShadowMode mode) override;
	using TeRenderer::shadowMode;
	void applyMaterial(const TeMaterial &m) override;
	void updateGlobalLight() override;
	void updateScreen() override;
	Common::String vendor() override;

	/** The current renderer, or nullptr */
	static TeRendererGX2 *gx2();

	// ---- GL state for meshes, textures, lights and shadows
	struct LightState {
		bool on;
		float amb[4], diff[4], spec[4];
		float pos[4]; // in eye space
		float dir[4]; // spot direction in eye space
		float att[3];
		float cutoffDeg; // GL_SPOT_CUTOFF in degrees, 180 = no spot
		float exponent;
	};
	LightState _lightState[8];
	float _globalAmb[4];
	bool _lightingOn;

	/** glBindTexture; flipped = drawn by the GPU (row 0 at the top) */
	void bindTexture(const Grim::Gx2::GpuTexture *t, bool flipped);
	/** Bind a movie frame as three planes; the shader converts the colors */
	void bindYuv(const Grim::Gx2::GpuTexture *y, const Grim::Gx2::GpuTexture *u, const Grim::Gx2::GpuTexture *v);
	/** The texture is about to be freed: unbind it */
	void forgetTexture(const Grim::Gx2::GpuTexture *t) {
		if (_texture == t || _texU == t || _texV == t)
			_texture = _texU = _texV = nullptr;
	}
	void texEnv(uint32 mode) { _envMode = mode; }
	void alphaTest(bool on) { _alphaTest = on; }
	void texGen(bool on) { _texGen = on; }
	/** glTexGenfv(GL_EYE_PLANE) for s, t, r, q: rows of planes, with the current modelview */
	void setTexGenPlanes(const TeMatrix4x4 &planes);
	void setGlClearColor(float r, float g, float b, float a);
	void setShadowTarget(bool on);
	const TeMatrix4x4 &glMatrix(MatrixMode m) const { return _gl[m]; }
	void loadGlMatrix(MatrixMode m, const TeMatrix4x4 &mat) { _gl[m] = mat; }
	void applyScissor(bool on);

	/** Vertex arrays of a mesh in the ring of this frame (glVertexPointer etc.) */
	struct VertexArrays {
		void *positions, *norm, *uv, *color;
		uint numVertices;
	};
	/** Upload arrays; a missing one (nullptr) uses the constant value as in GL */
	VertexArrays upload(const float *positions, const float *normals, const float *uv, const TeColor *colors, uint numVertices);
	/** glDrawElements; primitive is a GX2PrimitiveMode, withUv/withColor are the enabled arrays */
	void draw(int mode, const VertexArrays &f, bool withUv, bool withColor, const uint16 *idx, uint count);
	/** Like GL_TEXTURE_COORD_ARRAY: the mesh texture coordinates are only used when set */
	bool _uvArrayEnabled;

protected:
	void loadMatrixToGL(const TeMatrix4x4 &matrix) override;

private:
	void applyViewport();

	Grim::Gx2::Program *_prog;
	TeMatrix4x4 _gl[3];
	bool _texOn;
	const Grim::Gx2::GpuTexture *_texture;
	const Grim::Gx2::GpuTexture *_texU; // only for YUV movie frames
	const Grim::Gx2::GpuTexture *_texV;
	bool _texFlipped;
	uint32 _envMode;
	float _envColor[4];
	bool _alphaTest;
	bool _texGen;
	TeMatrix4x4 _gen;
	float _color[4];
	float _matAmb[4], _matDiff[4], _matSpec[4], _matEmis[4];
	float _matShininess;
	float _glClearColor[4];
	int _vx, _vy, _vw, _vh;
	bool _inShadowTarget;
};

} // end namespace Tetraedge

#endif

#endif
