#include "SkinScreen.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../renderer/Textures.h"
#include "../../renderer/Tesselator.h"
#include "../../../util/Mth.h"
#include "../../../platform/time.h"

#include <cstdio>
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#ifdef __ANDROID__
#include <SDL.h>
#include <SDL_system.h>
#include <jni.h>
#endif

namespace {

const int SKIN_BYTES = 64 * 32 * 4;
const int OFFSCREEN = -2000;
const int PAGE = 3; // folder files per chooser page

std::string slotFile(int slot) {
	return Textures::skinPath(slot == 0 ? "skin_slot1.rgba" : "skin_slot2.rgba");
}

// Calls SkinPicker.pick(activity, slot), or importFile(activity, path, slot).
void callPicker(const char* path, int slot) {
#ifdef __ANDROID__
	JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
	jobject activity = (jobject)SDL_AndroidGetActivity();
	env->PushLocalFrame(16);

	// Through the activity's class loader, which can see the app's classes
	jobject loader = env->CallObjectMethod(env->GetObjectClass(activity),
		env->GetMethodID(env->FindClass("java/lang/Class"), "getClassLoader",
			"()Ljava/lang/ClassLoader;"));
	jclass picker = (jclass)env->CallObjectMethod(loader,
		env->GetMethodID(env->FindClass("java/lang/ClassLoader"), "loadClass",
			"(Ljava/lang/String;)Ljava/lang/Class;"),
		env->NewStringUTF("io.github.mcpe061.SkinPicker"));

	if (picker && !env->ExceptionCheck()) {
		if (path) {
			jmethodID m = env->GetStaticMethodID(picker, "importFile",
				"(Landroid/app/Activity;Ljava/lang/String;I)V");
			if (m) env->CallStaticVoidMethod(picker, m, activity, env->NewStringUTF(path), slot);
		} else {
			jmethodID m = env->GetStaticMethodID(picker, "pick", "(Landroid/app/Activity;I)V");
			if (m) env->CallStaticVoidMethod(picker, m, activity, slot);
		}
	}
	if (env->ExceptionCheck()) {
		env->ExceptionDescribe();
		env->ExceptionClear();
	}
	env->PopLocalFrame(NULL);
	env->DeleteLocalRef(activity);
#endif
}

void place(::Button& b, int x, int y, int w, int h) {
	b.x = x; b.y = y; b.width = w; b.height = h;
	b.active = true;
}

void hide(::Button& b) {
	b.x = b.y = OFFSCREEN;
	b.active = false;
}

// One box of the classic model. Units are skin pixels, y grows downwards.
// (u, v) is the box's corner in the 64x32 skin.
void addBox(float cx, float top, int w, int h, int d, int u, int v, bool mirror) {
	Tesselator& t = Tesselator::instance;
	const float m = mirror ? -1.0f : 1.0f;
	const float l = cx - m * w * 0.5f, r = cx + m * w * 0.5f;
	const float b = top + h, f = d * 0.5f, k = -d * 0.5f;

	// Corners in order: top-left, bottom-left, bottom-right, top-right
	struct Face { float p[4][3]; int u, v, w, h; int shade; };
	const Face faces[6] = {
		{ { {l,top,f}, {l,b,f}, {r,b,f}, {r,top,f} }, u + d,         v + d, w, h, 255 }, // front
		{ { {l,top,k}, {l,b,k}, {l,b,f}, {l,top,f} }, u,             v + d, d, h, 185 }, // right
		{ { {r,top,f}, {r,b,f}, {r,b,k}, {r,top,k} }, u + d + w,     v + d, d, h, 185 }, // left
		{ { {r,top,k}, {r,b,k}, {l,b,k}, {l,top,k} }, u + 2 * d + w, v + d, w, h, 160 }, // back
		{ { {l,top,k}, {l,top,f}, {r,top,f}, {r,top,k} }, u + d,     v,     w, d, 240 }, // top
		{ { {l,b,f}, {l,b,k}, {r,b,k}, {r,b,f} },     u + d + w,     v,     w, d, 140 }, // bottom
	};
	for (int i = 0; i < 6; ++i) {
		const Face& q = faces[i];
		const float u0 = q.u / 64.0f, u1 = (q.u + q.w) / 64.0f;
		const float v0 = q.v / 32.0f, v1 = (q.v + q.h) / 32.0f;
		t.color(q.shade, q.shade, q.shade);
		t.vertexUV(q.p[0][0], q.p[0][1], q.p[0][2], u0, v0);
		t.vertexUV(q.p[1][0], q.p[1][1], q.p[1][2], u0, v1);
		t.vertexUV(q.p[2][0], q.p[2][1], q.p[2][2], u1, v1);
		t.vertexUV(q.p[3][0], q.p[3][1], q.p[3][2], u1, v0);
	}
}

}

SkinScreen::SkinScreen()
:	bBack(1, "Back"),
	bUpload1(2, "Upload"),
	bUpload2(3, "Upload"),
	bDefault(4, "Default"),
	bGallery(5, "From gallery"),
	bMore(6, "More"),
	bCancel(7, "Cancel"),
	_choosing(-1),
	_page(0)
{
	_slots[0].time = _slots[1].time = 0;
}

void SkinScreen::init()
{
	::Button* all[] = { &bBack, &bUpload1, &bUpload2, &bDefault, &bGallery, &bMore, &bCancel };
	for (int i = 0; i < 7; ++i) buttons.push_back(all[i]);
	refreshSlot(0);
	refreshSlot(1);
}

void SkinScreen::setupPositions()
{
	::Button* all[] = { &bBack, &bUpload1, &bUpload2, &bDefault, &bGallery, &bMore, &bCancel };
	for (int i = 0; i < 7; ++i) hide(*all[i]);

	if (_choosing >= 0) {
		const int w = Mth::Min(220, width - 16), x = (width - w) / 2;
		place(bGallery, x, 30, w, 22);
		const int half = (w - 6) / 2;
		if ((int)_files.size() > PAGE) {
			place(bMore,   x,            height - 26, half, 22);
			place(bCancel, x + half + 6, height - 26, half, 22);
		} else {
			place(bCancel, x, height - 26, w, 22);
		}
		return;
	}

	place(bBack, 4, 3, 60, 22);
	const int x = width * 36 / 100;
	const int w = (width - x - 12) / 2;
	const int y = height / 2 + 20;
	place(bUpload1, x,         y, w, 24);
	place(bUpload2, x + w + 6, y, w, 24);
	place(bDefault, width - 74, height - 26, 70, 22);
}

// True if the slot's file appeared or changed since the last look.
bool SkinScreen::refreshSlot(int slot)
{
	const std::string path = slotFile(slot);
	struct stat st;
	if (stat(path.c_str(), &st) != 0 || st.st_size != SKIN_BYTES) return false;
	Slot& s = _slots[slot];
	if (!s.pixels.empty() && s.time == st.st_mtime) return false;

	std::vector<unsigned char> pixels(SKIN_BYTES);
	FILE* f = fopen(path.c_str(), "rb");
	if (!f) return false;
	const bool ok = fread(&pixels[0], 1, SKIN_BYTES, f) == (size_t)SKIN_BYTES;
	fclose(f);
	if (!ok) return false;
	s.pixels.swap(pixels);
	s.time = st.st_mtime;
	return true;
}

void SkinScreen::apply(int slot)
{
	if (_slots[slot].pixels.empty()) return;
	const std::string path = Textures::skinPath("skin_active.rgba");
	FILE* f = fopen(path.c_str(), "wb");
	if (!f) return;
	const bool ok = fwrite(&_slots[slot].pixels[0], 1, SKIN_BYTES, f) == (size_t)SKIN_BYTES;
	fclose(f);
	if (!ok) remove(path.c_str());
	minecraft->textures->reloadSkin();
}

void SkinScreen::tick()
{
	// A finished import is put on at once
	for (int i = 0; i < 2; ++i)
		if (refreshSlot(i)) apply(i);
}

void SkinScreen::scanFolders()
{
	_files.clear();
	std::vector<std::string> dirs;
	dirs.push_back("/sdcard/games/com.mojang/skins");
	dirs.push_back(minecraft->externalStoragePath + "/games/com.mojang/skins");

	for (unsigned int i = 0; i < dirs.size(); ++i) {
		DIR* dir = opendir(dirs[i].c_str());
		if (!dir) continue;
		while (dirent* e = readdir(dir)) {
			const std::string name = e->d_name;
			if (name.length() > 4 && strcasecmp(name.c_str() + name.length() - 4, ".png") == 0)
				_files.push_back(dirs[i] + "/" + name);
		}
		closedir(dir);
	}
}

void SkinScreen::openChooser(int slot)
{
	_choosing = slot;
	_page = 0;
	scanFolders();
	setupPositions();
}

void SkinScreen::buttonClicked(Button* button)
{
	if (button->id == bBack.id) {
		leave();
		return;
	}
	if (button->id == bUpload1.id) openChooser(0);
	else if (button->id == bUpload2.id) openChooser(1);
	else if (button->id == bDefault.id) {
		remove(Textures::skinPath("skin_active.rgba").c_str());
		minecraft->textures->reloadSkin();
	}
	else if (button->id == bGallery.id) {
		callPicker(NULL, _choosing + 1);
		_choosing = -1;
	}
	else if (button->id == bCancel.id) _choosing = -1;
	else if (button->id == bMore.id)
		_page = (_page + 1) % (((int)_files.size() + PAGE - 1) / PAGE);
	setupPositions();
}

void SkinScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) {
		if (_choosing >= 0) {
			// A folder file in the chooser
			const int row = (y - 56) / 18;
			const int index = _page * PAGE + row;
			if (y >= 56 && row < PAGE && y < height - 28 && index < (int)_files.size()) {
				callPicker(_files[index].c_str(), _choosing + 1);
				_choosing = -1;
				setupPositions();
				return;
			}
		} else {
			// A tap on a slot's picture puts that skin on
			const ::Button* under[2] = { &bUpload1, &bUpload2 };
			for (int i = 0; i < 2; ++i)
				if (x >= under[i]->x && x < under[i]->x + under[i]->width
						&& y >= under[i]->y - 48 && y < under[i]->y)
					apply(i);
		}
	}
	Screen::mouseReleased(x, y, buttonNum);
}

void SkinScreen::renderModel(float cx, float feetY, float scale)
{
	minecraft->textures->loadAndBindTexture("mob/char.png");

	glClear(GL_DEPTH_BUFFER_BIT);
	glEnable2(GL_DEPTH_TEST);
	glEnable2(GL_ALPHA_TEST);
	glDisable2(GL_CULL_FACE);
	glColor4f2(1, 1, 1, 1);

	glPushMatrix();
	glTranslatef(cx, feetY, -200);
	glScalef(scale, scale, scale);
	glRotatef(30.0f * Mth::sin(getTimeS()), 0, 1, 0); // turns left and right

	Tesselator& t = Tesselator::instance;
	t.begin();
		addBox( 0, -32, 8,  8, 8,  0,  0, false); // head
		addBox( 0, -24, 8, 12, 4, 16, 16, false); // body
		addBox(-6, -24, 4, 12, 4, 40, 16, false); // arms
		addBox( 6, -24, 4, 12, 4, 40, 16, true);
		addBox(-2, -12, 4, 12, 4,  0, 16, false); // legs
		addBox( 2, -12, 4, 12, 4,  0, 16, true);
	t.draw();

	glPopMatrix();
	glEnable2(GL_CULL_FACE);
	glDisable2(GL_DEPTH_TEST);
}

void SkinScreen::render(int xm, int ym, float a)
{
	renderBackground();

	if (_choosing >= 0) {
		drawCenteredString(font, _choosing == 0 ? "Skin for slot 1" : "Skin for slot 2",
			width / 2, 12, 0xffffffff);
		if (_files.empty())
			drawCenteredString(font, "No PNG files in games/com.mojang/skins",
				width / 2, 64, 0xffa0a0a0);
		for (int i = 0; i < PAGE; ++i) {
			const int index = _page * PAGE + i;
			const int y = 56 + i * 18;
			if (index >= (int)_files.size() || y + 16 > height - 28) break;
			const std::string name = _files[index].substr(_files[index].rfind('/') + 1);
			fill(width / 2 - 110, y, width / 2 + 110, y + 16, 0xc0202020);
			drawCenteredString(font, name, width / 2, y + 4, 0xffffffff);
		}
		Screen::render(xm, ym, a);
		return;
	}

	drawCenteredString(font, "Skins", width / 2, 10, 0xffffffff);
	fill(0, 28, width, 29, 0xff808080);

	// Name above the model
	const float cx = width * 0.18f;
	const float scale = (height - 52) / 34.0f;
	const float feet = height - 6.0f;
	drawCenteredString(font, minecraft->options.username.empty()
		? "Steve" : minecraft->options.username, (int)cx, 34, 0xffffffff);
	renderModel(cx, feet, scale);

	// Slot pictures: the face of each stored skin
	const ::Button* under[2] = { &bUpload1, &bUpload2 };
	for (int i = 0; i < 2; ++i) {
		const int mid = under[i]->x + under[i]->width / 2;
		const int top = under[i]->y - 40;
		drawCenteredString(font, i == 0 ? "Slot 1" : "Slot 2", mid, top - 12, 0xffc0c0c0);
		fill(mid - 18, top, mid + 18, top + 36, 0xff808080);
		fill(mid - 17, top + 1, mid + 17, top + 35, 0xff202020);
		const std::vector<unsigned char>& p = _slots[i].pixels;
		if (p.empty()) {
			drawCenteredString(font, "empty", mid, top + 14, 0xff808080);
			continue;
		}
		for (int py = 0; py < 8; ++py)
			for (int px = 0; px < 8; ++px) {
				const unsigned char* c = &p[((8 + py) * 64 + 8 + px) * 4];
				const int color = 0xff000000 | (c[0] << 16) | (c[1] << 8) | c[2];
				const int x = mid - 16 + px * 4, y = top + 2 + py * 4;
				fill(x, y, x + 4, y + 4, color);
			}
	}

	Screen::render(xm, ym, a);
}

void SkinScreen::leave()
{
	minecraft->screenChooser.setScreen(SCREEN_STARTMENU);
}

bool SkinScreen::handleBackEvent(bool isDown)
{
	if (!isDown) {
		if (_choosing >= 0) {
			_choosing = -1;
			setupPositions();
		} else {
			leave();
		}
	}
	return true;
}
