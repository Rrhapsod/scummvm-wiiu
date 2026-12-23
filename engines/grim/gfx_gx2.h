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
 * GX2 renderer for the Grim engine on the Wii U: Escape from Monkey Island,
 * Grim Fandango and its Remastered version.
 *
 * It is a port of GfxOpenGLS (gfx_opengl_shaders.cpp) with the same shaders and
 * the same order of operations, on top of the GX2 layer in gx2/.
 */

#ifndef GRIM_GFX_GX2_H
#define GRIM_GFX_GX2_H

#include "engines/grim/gfx_base.h"

#if defined(__WIIU__)

#include "common/stack.h"
#include "common/array.h"
#include "graphics/surface.h"
#include "engines/grim/gx2/gx2_layer.h"

namespace Grim {

/** Called by GrimEngine::pauseEngineIntern: hand the frame to SDL before the menu opens */
void gx2PresentViaSdl(GfxBase *gfx);

class GfxGX2 : public GfxBase {
public:
	GfxGX2();
	virtual ~GfxGX2();

	void setupScreen(int screenW, int screenH) override;
	bool isHardwareAccelerated() override { return true; }
	bool supportsShaders() override { return true; }

	void setupCameraFrustum(float fov, float nclip, float fclip) override;
	void positionCamera(const Math::Vector3d &pos, const Math::Vector3d &interest, float roll) override;
	void positionCamera(const Math::Vector3d &pos, const Math::Matrix4 &rot) override;

	Math::Matrix4 getModelView() override;
	Math::Matrix4 getProjection() override;

	void clearScreen() override;
	void clearDepthBuffer() override;
	void flipBuffer(bool opportunistic = false) override;

	void getScreenBoundingBox(const Mesh *model, int *x1, int *y1, int *x2, int *y2) override;
	void getScreenBoundingBox(const EMIModel *model, int *x1, int *y1, int *x2, int *y2) override;
	void getActorScreenBBox(const Actor *actor, Common::Point &p1, Common::Point &p2) override;
	void startActorDraw(const Actor *actor) override;
	void finishActorDraw() override;
	void setShadow(Shadow *shadow) override;
	void drawShadowPlanes() override;
	void setShadowMode() override;
	void clearShadowMode() override;
	void setShadowColor(byte r, byte g, byte b) override;
	void getShadowColor(byte *r, byte *g, byte *b) override;
	void destroyShadow(Shadow *shadow) override;

	void set3DMode() override {}

	void translateViewpointStart() override;
	void translateViewpoint(const Math::Vector3d &vec) override;
	void rotateViewpoint(const Math::Angle &angle, const Math::Vector3d &axis) override;
	void rotateViewpoint(const Math::Matrix4 &rot) override;
	void translateViewpointFinish() override;

	void drawEMIModelFace(const EMIModel *model, const EMIMeshFace *face) override;
	void drawModelFace(const Mesh *mesh, const MeshFace *face) override {}
	void drawSprite(const Sprite *sprite) override;
	void drawMesh(const Mesh *mesh) override;
	void createMesh(Mesh *mesh) override;
	void destroyMesh(const Mesh *mesh) override;
	void drawDimPlane() override;

	void enableLights() override { _lightsEnabled = true; }
	void disableLights() override { _lightsEnabled = false; }
	void setupLight(Light *light, int lightId) override;
	void turnOffLight(int lightId) override;

	void createTexture(Texture *texture, const uint8 *data, const CMap *cmap, bool clamp) override;
	void selectTexture(const Texture *texture) override;
	void destroyTexture(Texture *texture) override;

	void createBitmap(BitmapData *bitmap) override;
	void drawBitmap(const Bitmap *bitmap, int x, int y, uint32 layer = 0) override;
	void destroyBitmap(BitmapData *bitmap) override;

	void createFont(Font *font) override;
	void destroyFont(Font *font) override;

	void createTextObject(TextObject *text) override;
	void drawTextObject(const TextObject *text) override;
	void destroyTextObject(TextObject *text) override;

	Bitmap *getScreenshot(int w, int h, bool useStored) override;
	void storeDisplay() override;
	void copyStoredToDisplay() override;

	void dimScreen() override {}
	void dimRegion(int x, int y, int w, int h, float level) override;
	void irisAroundRegion(int x1, int y1, int x2, int y2) override;
	void drawOverlay(const Overlay *overlay) override;

	void drawEmergString(int x, int y, const char *text, const Color &fgColor) override;
	void loadEmergFont() override;

	void drawRectangle(const PrimitiveObject *primitive) override;
	void drawLine(const PrimitiveObject *primitive) override;
	void drawPolygon(const PrimitiveObject *primitive) override;

	const Graphics::PixelFormat getMovieFormat() const override;
	void prepareMovieFrame(Graphics::Surface *frame) override;
	void drawMovieFrame(int offsetX, int offsetY) override;
	void releaseMovieFrame() override;

	const char *getVideoDeviceName() override { return "GX2 Renderer"; }

	/** Show the current frame through SDL once (before the ScummVM menu) */
	void presentViaSdl();

	void createEMIModel(EMIModel *model) override;
	void updateEMIModel(const EMIModel *model) override;
	void destroyEMIModel(EMIModel *model) override;

	void createSpecialtyTextureFromScreen(uint id, uint8 *data, int x, int y, int width, int height) override;
	void setBlendMode(bool additive) override;

private:
	void drawGenericPrimitive(const float *vertices, uint32 numVertices, const PrimitiveObject *primitive);
	static bool keyboardOpen();
	void drawDepthBitmap(int bitmapId, int x, int y, int w, int h, const char *data);
	void drawScreenQuad(Gx2::Program *prog, const Gx2::GpuTexture *t, float x0, float y0, float x1, float y1,
	                       float s0, float t0, float s1, float t1);

	Gx2::Layer &_g;
	const Actor *_currentActor;
	int _maxLights;

	Gx2::Program *_backgroundProgram;
	Gx2::Program *_smushProgram;
	Gx2::Program *_textProgram;
	Gx2::Program *_emergProgram;
	Gx2::Program *_actorProgram;
	Gx2::Program *_actorLightsProgram;
	Gx2::Program *_spriteProgram;
	Gx2::Program *_primitiveProgram;
	Gx2::Program *_shadowPlaneProgram;
	Gx2::Program *_dimPlaneProgram;
	Gx2::Program *_dimProgram; // Grim only: dimmed region (menu)

	// Grim: depth of the painted background as RGBA (r = low byte, g = high
	// byte), in main memory and as a texture for the actors
	Gx2::GpuTexture *_zBufTex;
	uint8 *_zBufPixels;
	int _zBufWidth, _zBufHeight;
	float _zFlip;
	// Remember the depth bitmaps of each frame. If they match the previous
	// frame, the texture is kept; converting and uploading it costs about 30
	// ms.
	struct ZBitmapEntry {
		int id, x, y, w, h;
		const char *data;
		bool operator==(const ZBitmapEntry &o) const {
			return id == o.id && x == o.x && y == o.y && w == o.w && h == o.h && data == o.data;
		}
	};
	Common::Array<ZBitmapEntry> _zPrev, _zCurrent;
	bool _zUnchanged, _zDirty;
	void writeZBitmap(const ZBitmapEntry &e);
	void uploadZBuffer();

	float *_texturedQuad; // x, y, s, t per vertex
	uint16 *_quadEBO; // 1000 quads as triangles

	Gx2::GpuTexture *_emergTexture;
	Gx2::GpuTexture *_smushTexture;
	int _smushWidth, _smushHeight;
	Gx2::GpuTexture *_storedDisplay;
	Graphics::Surface _storedSurface; // storeDisplay: the frame as RGBA in main memory

	float _fov, _nclip, _fclip;
	Math::Matrix4 _projMatrix;
	Math::Matrix4 _viewMatrix;
	Math::Matrix4 _mvpMatrix;
	Math::Matrix4 _overworldProjMatrix;
	Common::Stack<Math::Matrix4> _matrixStack;
	Texture *_selectedTexture;

	struct GX2Light {
		Math::Vector4d _position;
		Math::Vector4d _direction;
		Math::Vector4d _color;
		Math::Vector4d _params;
	};
	GX2Light *_lights;
	bool _hasAmbientLight;
	bool _lightsEnabled;
};

} // End of namespace Grim

#endif
#endif
