//***************************************************************************
// Looks of the interface the port draws itself; see uiskin.h.
//***************************************************************************

#include "uiskin.h"
#include "nineslice.h"
#include "mclib.h"
#include "inifile.h"
#include "paths.h"
#include "utils/Image.h"

#include <cstdio>
#include <memory>

namespace uiskin {

namespace {

struct Picture {
	DWORD texture;		// 0: no picture
	float width, height;
	nineslice::Margins margins;
	float scale;		// screen pixels per picture pixel
};

// How an element looks once its files are read.
struct Look {
	DWORD fill, border;
	long borderWidth;
	DWORD text;
	Picture picture;
};

struct Row {
	const char* name;
	Element family;
	DWORD fill, border;
	long borderWidth;
	DWORD text;
};

const Row kRows[ELEMENT_COUNT] = {
#define UI_SKIN_ROW(id, name, family, fill, border, width, text) { name, family, fill, border, width, text },
	UI_SKIN_ELEMENTS(UI_SKIN_ROW)
#undef UI_SKIN_ROW
};

const long kLargestPicture = 4096;

void FilePath (char* out, size_t size, Element element, const char* extension) {
	snprintf(out, size, "%sui" PATH_SEPARATOR "%s.%s", artPath, kRows[element].name, extension);
}

// A picture the texture code cannot take would stop the game: say what is
// wrong and go on without it.
bool UsableTga (const unsigned char* data, long size) {
	if (size < 18)
		return false;
	const int type = data[2], bits = data[16];
	const long width = data[12] | (data[13] << 8), height = data[14] | (data[15] << 8);
	if ((type != 2 && type != 10) || (bits != 24 && bits != 32) || data[1] != 0)
		return false;
	if (width < 1 || height < 1 || width > kLargestPicture || height > kLargestPicture)
		return false;
	if (type == 10) // packed: only unpacking shows whether it is whole
		return size > 18 + data[0] && Image().loadTGA(data, size);
	return size >= 18 + data[0] + width * height * (bits / 8);
}

void ReadPicture (Element element, Picture& picture) {
	char path[256];
	FilePath(path, sizeof(path), element, "tga");
	File file;
	if (!fileExists(path) || file.open(path) != NO_ERR)
		return;
	const long size = file.fileSize();
	std::unique_ptr<unsigned char[]> data(new unsigned char[size > 0 ? size : 1]);
	file.read(data.get(), size);
	file.close();
	if (!UsableTga(data.get(), size)) {
		fprintf(stderr, "[skin] %s: not used: it is damaged or the wrong kind, save it as a 24 or 32 bit TGA of at most %ld pixels a side\n", path,
			kLargestPicture);
		return;
	}
	picture.width = (float)(data[12] | (data[13] << 8));
	picture.height = (float)(data[14] | (data[15] << 8));
	// an icon is scaled as a whole
	const float cut = (element >= FIRST_ICON) ? 0.0f : 1.0f / 3;
	picture.margins = nineslice::Margins{picture.width * cut, picture.height * cut, picture.width * cut,
		picture.height * cut};
	picture.scale = 1.0f;
	picture.texture = gos_NewTextureFromMemory(gos_Texture_Alpha, path, data.get(), size, gosHint_DisableMipmap);
	fprintf(stderr, "[skin] %s: %ldx%ld\n", path, (long)picture.width, (long)picture.height);
}

void ReadMargin (FitIniFile& file, const char* name, float size, float& margin) {
	float value = 0.0f;
	if (file.readIdFloat(name, value) == NO_ERR)
		margin = (value < 0.0f) ? 0.0f : (value > size) ? size : value;
}

void ReadSettings (Element element, Look& look) {
	char path[256];
	FilePath(path, sizeof(path), element, "fit");
	FitIniFile file;
	if (!fileExists(path) || file.open(path) != NO_ERR)
		return;
	if (file.seekBlock("Skin") != NO_ERR) {
		fprintf(stderr, "[skin] %s: not used, it has no [Skin] block\n", path);
		return;
	}
	file.readIdULong("Fill", look.fill);
	file.readIdULong("Border", look.border);
	file.readIdULong("Text", look.text);
	Picture& picture = look.picture;
	ReadMargin(file, "MarginLeft", picture.width, picture.margins.left);
	ReadMargin(file, "MarginTop", picture.height, picture.margins.top);
	ReadMargin(file, "MarginRight", picture.width, picture.margins.right);
	ReadMargin(file, "MarginBottom", picture.height, picture.margins.bottom);
	float scale = 0.0f;
	if (file.readIdFloat("Scale", scale) == NO_ERR && scale > 0.0f)
		picture.scale = scale;
	fprintf(stderr, "[skin] %s: read\n", path);
}

const Look& LookOf (Element element) {
	static Look looks[ELEMENT_COUNT];
	static bool known[ELEMENT_COUNT];
	if (!known[element]) {
		const Row& row = kRows[element];
		Look look = {row.fill, row.border, row.borderWidth, row.text, {}};
		if (row.family != NO_FAMILY)
			look.picture = LookOf(row.family).picture;
		ReadPicture(element, look.picture);
		ReadSettings(element, look);
		looks[element] = look;
		known[element] = true;
	}
	return looks[element];
}

DWORD Multiply (DWORD a, DWORD b) {
	DWORD out = 0;
	for (int shift = 0; shift < 32; shift += 8)
		out |= (((a >> shift) & 0xff) * ((b >> shift) & 0xff) / 255) << shift;
	return out;
}

} // namespace

bool DrawPicture (Element element, const GUI_RECT& box, DWORD tint) {
	const Picture& picture = LookOf(element).picture;
	if (!picture.texture)
		return false;
	if (box.right <= box.left || box.bottom <= box.top)
		return true;
	const nineslice::Cuts across = nineslice::Cut((float)box.left, (float)box.right, picture.width,
		picture.margins.left, picture.margins.right, picture.scale);
	const nineslice::Cuts down = nineslice::Cut((float)box.top, (float)box.bottom, picture.height,
		picture.margins.top, picture.margins.bottom, picture.scale);

	gos_SetRenderState(gos_State_Texture, picture.texture);
	gos_SetRenderState(gos_State_ZWrite, 0);
	gos_SetRenderState(gos_State_ZCompare, 0);
	gos_SetRenderState(gos_State_AlphaTest, 0);
	gos_SetRenderState(gos_State_AlphaMode, gos_Alpha_AlphaInvAlpha);
	gos_SetRenderState(gos_State_Filter, gos_FilterBiLinear);
	gos_SetRenderState(gos_State_TextureAddress, gos_TextureClamp);
	gos_SetRenderState(gos_State_TextureMapBlend, gos_BlendModulateAlpha);
	for (int row = 0; row < 3; row++)
		for (int column = 0; column < 3; column++) {
			// corners in the order drawRect uses: top left, bottom left, bottom right, top right
			gos_VERTEX v[4] = {};
			for (int k = 0; k < 4; k++) {
				const int x = column + (k == 2 || k == 3), y = row + (k == 1 || k == 2);
				v[k].x = across.screen[x];
				v[k].y = down.screen[y];
				v[k].u = across.picture[x];
				v[k].v = down.picture[y];
				v[k].rhw = 1.0f;
				v[k].argb = tint;
			}
			if (v[2].x > v[0].x && v[2].y > v[0].y)
				gos_DrawQuads(v, 4);
		}
	gos_SetRenderState(gos_State_Filter, gos_FilterNone);
	gos_SetRenderState(gos_State_Texture, 0);
	return true;
}

void Draw (Element element, const GUI_RECT& box, DWORD tint) {
	if (DrawPicture(element, box, tint))
		return;
	const Look& look = LookOf(element);
	drawRect(box, Multiply(look.fill, tint));
	if (look.border)
		for (long i = 0; i < look.borderWidth; i++)
			drawEmptyRect(GUI_RECT{box.left - i, box.top - i, box.right + i, box.bottom + i}, look.border, look.border);
}

DWORD TextColor (Element element) {
	return LookOf(element).text;
}

} // namespace uiskin
