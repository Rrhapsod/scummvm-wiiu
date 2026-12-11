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
 * GX2-Renderer fuer die Grim-Engine auf der Wii U (11.12.2026).
 *
 * Nachgebaut nach GfxOpenGLS (gfx_opengl_shaders.cpp): dieselben Shader,
 * dieselbe Reihenfolge, nur statt OpenGL die GX2-Schicht in gx2/. Bisher nur
 * fuer Escape from Monkey Island (GType_MONKEY4); Grim Fandango bleibt bei
 * TinyGL, die Grim-eigenen Teile (Meshes, Z-Puffer-Bilder, Iris) sind leer.
 *
 * Das fertige Bild geht ueber lockScreen an das SDL-Backend (RGB565). So
 * bleiben Mauszeiger, Menue und Skalierung, wie sie sind.
 */

#ifndef GRIM_GFX_GX2_H
#define GRIM_GFX_GX2_H

#include "engines/grim/gfx_base.h"

#if defined(__WIIU__)

#include "common/stack.h"
#include "graphics/surface.h"
#include "engines/grim/gx2/gx2_schicht.h"

namespace Grim {

/** aus GrimEngine::pauseEngineIntern: vor dem Menue das Bild an SDL geben */
void gx2BildNachSdl(GfxBase *gfx);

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
	void drawMesh(const Mesh *mesh) override {}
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
	void copyStoredToDisplay() override {}

	void dimScreen() override {}
	void dimRegion(int x, int y, int w, int h, float level) override {}
	void irisAroundRegion(int x1, int y1, int x2, int y2) override {}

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

	/** das aktuelle Bild einmal ueber SDL zeigen (vor dem ScummVM-Menue) */
	void bildUeberSdl();

	void renderBitmaps(bool render) override {}
	void renderZBitmaps(bool render) override {}

	void createEMIModel(EMIModel *model) override;
	void updateEMIModel(const EMIModel *model) override;
	void destroyEMIModel(EMIModel *model) override;

	void createSpecialtyTextureFromScreen(uint id, uint8 *data, int x, int y, int width, int height) override;
	void setBlendMode(bool additive) override;

private:
	void drawGenericPrimitive(const float *vertices, uint32 numVertices, const PrimitiveObject *primitive);
	void bildZeigen(bool ohneSdl);
	void prepareMovieFrameInnen(Graphics::Surface *frame);

	Gx2::Schicht &_g;
	const Actor *_currentActor;
	int _maxLights;

	Gx2::Programm *_backgroundProgram;
	Gx2::Programm *_smushProgram;
	Gx2::Programm *_textProgram;
	Gx2::Programm *_emergProgram;
	Gx2::Programm *_actorProgram;
	Gx2::Programm *_actorLightsProgram;
	Gx2::Programm *_spriteProgram;
	Gx2::Programm *_primitiveProgram;
	Gx2::Programm *_shadowPlaneProgram;
	Gx2::Programm *_dimPlaneProgram;

	float *_texturedQuad;     // im Dauerspeicher: x, y, s, t je Ecke
	uint16 *_quadEBO;         // 1000 Vierecke als Dreiecke

	Gx2::Textur *_emergTexture;
	Gx2::Textur *_smushTexture;
	int _smushWidth, _smushHeight;
	Gx2::Textur *_storedDisplay;
	Graphics::Surface _storedSurface;   // storeDisplay: das Bild als RGBA im Hauptspeicher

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

	// Messung: Zeit fuer das Zurueckholen und Umrechnen des Bildes
	uint32 _messHolen, _messBilder, _messWarten, _messZeigen, _messFilm;
};

} // End of namespace Grim

#endif
#endif
