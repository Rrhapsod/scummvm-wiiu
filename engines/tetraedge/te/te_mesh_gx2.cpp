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
#include "tetraedge/te/te_mesh_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "tetraedge/tetraedge.h"
#include "tetraedge/te/te_renderer_gx2.h"

#include <gx2/enum.h>

namespace Tetraedge {

TeMeshGX2::TeMeshGX2() : _modus(MeshMode_Points), _envArt(TeRendererGX2::kEnvModulate) {
}

static int gx2Art(TeMesh::Mode m) {
	switch (m) {
	case TeMesh::MeshMode_Points: return GX2_PRIMITIVE_MODE_POINTS;
	case TeMesh::MeshMode_Lines: return GX2_PRIMITIVE_MODE_LINES;
	case TeMesh::MeshMode_LineLoop: return GX2_PRIMITIVE_MODE_LINE_LOOP;
	case TeMesh::MeshMode_LineStrip: return GX2_PRIMITIVE_MODE_LINE_STRIP;
	case TeMesh::MeshMode_TriangleStrip: return GX2_PRIMITIVE_MODE_TRIANGLE_STRIP;
	case TeMesh::MeshMode_TriangleFan: return GX2_PRIMITIVE_MODE_TRIANGLE_FAN;
	default: return GX2_PRIMITIVE_MODE_TRIANGLES;
	}
}

// Ablauf wie TeMeshOpenGL::draw, Schritt fuer Schritt
void TeMeshGX2::draw() {
	if (!worldVisible())
		return;

	TeRendererGX2 *renderer = TeRendererGX2::gx2();
	renderer->pushMatrix();
	if (_matrixForced)
		renderer->multiplyMatrix(_forcedMatrix);
	else
		renderer->multiplyMatrix(worldTransformationMatrix());

	if (renderer->shadowMode() != TeRenderer::ShadowModeCreating) {
		if (_faceCounts.empty()) {
			if (hasAlpha(0) && _shouldDraw) {
				renderer->addTransparentMesh(*this, 0, 0, 0);
				renderer->popMatrix();
				return;
			}
		} else {
			assert(_faceCounts.size() == _materials.size());
			int totalFaceCount = 0;
			for (uint i = 0; i < _faceCounts.size(); i++) {
				if (!_faceCounts[i])
					continue;
				if (hasAlpha(i)) {
					renderer->addTransparentMesh(*this, totalFaceCount, _faceCounts[i], i);
				}
				totalFaceCount += _faceCounts[i];
			}
		}
	}

	const Common::Array<TeVector3f32> &normals = (_updatedVerticies.empty() ? _normals : _updatedNormals);
	const Common::Array<TeVector3f32> &verticies = (_updatedVerticies.empty() ? _verticies : _updatedVerticies);

	renderer->setMatrixMode(TeRenderer::MM_GL_MODELVIEW);
	renderer->pushMatrix();
	renderer->loadCurrentMatrixToGL();

	const bool mitUvs = !_uvs.empty() && renderer->shadowMode() != TeRenderer::ShadowModeDrawing;
	const TeRendererGX2::Felder felder = renderer->hochladen(
		(const float *)verticies.data(),
		normals.empty() ? nullptr : (const float *)normals.data(),
		mitUvs ? (const float *)_uvs.data() : nullptr,
		_colors.empty() ? nullptr : _colors.data(), verticies.size());
	const bool mitFarbe = !_colors.empty();
	const int art = gx2Art(_modus);

	renderer->texEnv(_envArt);
	if (renderer->scissorEnabled())
		renderer->schere(true);

	if (_faceCounts.empty()) {
		if (!_materials.empty())
			renderer->applyMaterial(_materials[0]);

		renderer->zeichne(art, felder, renderer->_uvFeld, mitFarbe, _indexes.data(), _indexes.size());
		if (!_materials.empty()) {
			renderer->_uvFeld = false;
			renderer->disableTexture();
		}
	} else {
		int totalFaceCount = 0;
		assert(_faceCounts.size() == _materials.size());
		for (uint i = 0; i < _materials.size(); i++) {
			if (!_faceCounts[i])
				continue;
			if (!hasAlpha(i) || renderer->shadowMode() == TeRenderer::ShadowModeCreating || !_shouldDraw) {
				renderer->applyMaterial(_materials[i]);
				renderer->zeichne(art, felder, renderer->_uvFeld, mitFarbe,
				                  _indexes.data() + totalFaceCount * 3, _faceCounts[i] * 3);
				renderer->_uvFeld = false;
				renderer->disableTexture();
			}
			totalFaceCount += _faceCounts[i];
		}
	}

	if (!renderer->scissorEnabled())
		renderer->schere(false);

	renderer->texEnv(TeRendererGX2::kEnvModulate);

	renderer->setMatrixMode(TeRenderer::MM_GL_MODELVIEW);
	renderer->popMatrix();
	renderer->popMatrix();
}

TeMesh::Mode TeMeshGX2::getMode() const {
	return _modus;
}

void TeMeshGX2::setMode(enum Mode mode) {
	if (mode < MeshMode_Points || mode > MeshMode_TriangleFan)
		error("Invalid mesh mode %d", (int)mode);
	_modus = mode;
}

void TeMeshGX2::setglTexEnvBlend() {
	_envArt = TeRendererGX2::kEnvBlend;
}

uint32 TeMeshGX2::getTexEnvMode() const {
	return _envArt;
}

} // end namespace Tetraedge

#endif
