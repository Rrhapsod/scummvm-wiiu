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
#include "tetraedge/game/characters_shadow_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "engines/grim/gx2/gx2_layer.h"
#include "tetraedge/tetraedge.h"
#include "tetraedge/game/character.h"
#include "tetraedge/game/in_game_scene.h"
#include "tetraedge/te/te_3d_texture_gx2.h"
#include "tetraedge/te/te_light.h"
#include "tetraedge/te/te_renderer_gx2.h"

namespace Tetraedge {

using Grim::Gx2::g_layer;

void CharactersShadowGX2::createInternal() {
	Te3DTextureGX2::unbind();
	// R,R,R,A like GL_LUMINANCE_ALPHA
	_tex = g_layer.createOffscreenTarget(_texSize, _texSize, 0x00000003);
}

void CharactersShadowGX2::createTextureInternal(InGameScene *scene) {
	TeRendererGX2 *renderer = TeRendererGX2::gx2();
	if (!_tex)
		return;
	renderer->setShadowTarget(true);
	renderer->setGlClearColor(0.0f, 0.0f, 0.0f, 0.0f);
	renderer->clearBuffer(TeRenderer::ColorAndDepth);

	for (Character *character : scene->_characters) {
		character->_model->draw();
	}
	scene->_character->_model->draw();
	renderer->setShadowTarget(false);
	Te3DTextureGX2::unbind();
	renderer->bindTexture(_tex, true);
	// GL clears the frame buffer here, where it has drawn the shadow image
	renderer->clearBuffer(TeRenderer::ColorAndDepth);
}

void CharactersShadowGX2::deleteTexture() {
	TeRendererGX2 *renderer = TeRendererGX2::gx2();
	if (renderer) {
		renderer->disableTexture();
		renderer->forgetTexture(_tex);
	}
	g_layer.destroyOffscreenTarget();
	_tex = nullptr;
}

void CharactersShadowGX2::draw(InGameScene *scene) {
	TeRendererGX2 *renderer = TeRendererGX2::gx2();
	if (!_tex)
		return;
	renderer->disableZBuffer();
	renderer->enableTexture();
	Te3DTextureGX2::unbind();
	renderer->bindTexture(_tex, true);
	renderer->setCurrentColor(scene->shadowColor());

	TeMatrix4x4 matrix;
	matrix.translate(TeVector3f32(0.5f, 0.5f, 0.5f));
	matrix.scale(TeVector3f32(0.5f, 0.5f, 0.5f));
	matrix = matrix * _camera->projectionMatrix();

	TeMatrix4x4 cammatrix = _camera->worldTransformationMatrix();
	cammatrix.inverse();

	matrix = matrix * cammatrix;
	// glTexGenfv(GL_EYE_PLANE): the rows of the matrix are the planes s, t, r,
	// q
	renderer->setTexGenPlanes(matrix);

	Te3DTextureGX2::unbind();
	renderer->bindTexture(_tex, true);
	renderer->setCurrentColor(scene->shadowColor());

	Common::Array<TeIntrusivePtr<TeModel>> &models =
			(g_engine->gameType() == TetraedgeEngine::kSyberia ?
					scene->zoneModels() : scene->shadowReceivingObjects());
	for (TeIntrusivePtr<TeModel> model : models) {
		if (model->meshes().size() > 0 && model->meshes()[0]->materials().empty()) {
			model->meshes()[0]->defaultMaterial(TeIntrusivePtr<Te3DTexture>());
			model->meshes()[0]->materials()[0]._isShadowTexture = true;
			model->meshes()[0]->materials()[0]._diffuseColor = scene->shadowColor();
		}
		model->draw();
	}

	renderer->disableTexture();
	renderer->enableZBuffer();
}

} // end namespace Tetraedge

#endif
