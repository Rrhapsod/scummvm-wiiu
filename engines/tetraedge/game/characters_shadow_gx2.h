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


#ifndef TETRAEDGE_GAME_CHARACTERS_SHADOW_GX2_H
#define TETRAEDGE_GAME_CHARACTERS_SHADOW_GX2_H

#include "tetraedge/te/te_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "tetraedge/game/characters_shadow.h"

namespace Grim {
namespace Gx2 {
struct Textur;
}
}

namespace Tetraedge {

class InGameScene;

/**
 * Das Schattenbild der Figuren. GL zeichnet es in den Bildpuffer und kopiert
 * es in eine Textur; der Puffer der Wii U ist mit 800x600 kleiner als das
 * Schattenbild (720x720), deshalb hier ein eigenes Zeichenziel, das zugleich
 * die Textur ist.
 */
class CharactersShadowGX2 : public CharactersShadow {
public:
	CharactersShadowGX2() : _tex(nullptr) {}

	void draw(InGameScene *scene) override;

protected:
	void createInternal() override;
	void createTextureInternal(InGameScene *scene) override;
	void deleteTexture() override;

private:
	Grim::Gx2::Textur *_tex;
};

} // end namespace Tetraedge

#endif

#endif
