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


#ifndef TETRAEDGE_TE_TE_3D_TEXTURE_GX2_H
#define TETRAEDGE_TE_TE_3D_TEXTURE_GX2_H

#include "tetraedge/te/te_gx2.h"

#if defined(TETRAEDGE_GX2)

#include "tetraedge/te/te_3d_texture.h"

namespace Grim {
namespace Gx2 {
struct Textur;
}
}

namespace Tetraedge {

/**
 * Ein Filmbild als drei Ebenen auf dem Grafikchip: Y in voller Groesse, U und
 * V halb so breit und hoch. Die Farben rechnet erst der Shader (te.frag), die
 * CPU spart so die Umrechnung nach RGBA. Mit Verweiszaehler: der Film und
 * jede Textur, die das Bild zeigt, halten ihn.
 */
struct TeGx2YuvSatz {
	Grim::Gx2::Textur *ebene[3];
	int breit, hoch;
	int verweise;
};
TeGx2YuvSatz *teGx2YuvNeu(int breit, int hoch);
void teGx2YuvHalten(TeGx2YuvSatz *s);
void teGx2YuvLassen(TeGx2YuvSatz *s);

class Te3DTextureGX2 : public Te3DTexture {
public:
	Te3DTextureGX2();
	virtual ~Te3DTextureGX2();

	void bind() const override;
	void copyCurrentRender(uint xoffset, uint yoffset, uint x, uint y) override;
	void create() override;
	void destroy() override;
	void forceTexData(uint gltexture, uint xsize, uint ysize) override;

	bool load(const TeImage &img) override;

	static void unbind();
	bool unload() override;
	void update(const TeImage &img, uint xoff, uint yoff) override;

	void writeTo(Graphics::Surface &surf) override;

private:
	Grim::Gx2::Textur *_tex;
	TeGx2YuvSatz *_yuv;       // statt _tex bei Filmbildern
	/** vom Chip gezeichnet (copyCurrentRender): Zeile 0 ist oben, bei GL unten */
	bool _kopfueber;
};

} // end namespace Tetraedge

#endif

#endif
