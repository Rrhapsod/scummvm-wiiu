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
struct GpuTexture;
}
}

namespace Tetraedge {

/**
 * A movie frame as three planes on the GPU: Y at full size, U and V at half the
 * width and height. The shader (te.frag) converts the colors. Reference counted
 * by the movie and by each texture that shows it.
 */
struct TeGx2YuvFrame {
	Grim::Gx2::GpuTexture *plane[3];
	int width, height;
	int refs;
};
TeGx2YuvFrame *teGx2YuvCreate(int width, int height);
void teGx2YuvRetain(TeGx2YuvFrame *s);
void teGx2YuvRelease(TeGx2YuvFrame *s);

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
	Grim::Gx2::GpuTexture *_tex;
	TeGx2YuvFrame *_yuv; // instead of _tex for movie frames
	/** Drawn by the GPU (copyCurrentRender): row 0 is at the top, not at the bottom as in GL */
	bool _flipped;
};

} // end namespace Tetraedge

#endif

#endif
