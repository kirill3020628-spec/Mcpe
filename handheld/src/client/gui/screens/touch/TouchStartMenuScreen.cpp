#include "TouchStartMenuScreen.h"
#include "../ProgressScreen.h"
#include "../OptionsScreen.h"
#include "../PauseScreen.h"
#include "../InvalidLicenseScreen.h"
//#include "BuyGameScreen.h"

#include "../../Font.h"
#include "../../components/SmallButton.h"
#include "../../components/ScrolledSelectionList.h"
#include "../../components/GuiElement.h"

#include "../../../Minecraft.h"
#include "../../../renderer/Tesselator.h"
#include "../../../renderer/Textures.h"
#include "../../../renderer/TextureData.h"
#include "../../../../SharedConstants.h"
#include "../../../../AppPlatform.h"
#include "../../../../LicenseCodes.h"
#include "../../../../util/Mth.h"

#include "../DialogDefinitions.h"
#include "../SimpleChooseLevelScreen.h"
#include "../AccountScreen.h"
#include "../CreateServerScreen.h"
#include "../SkinScreen.h"

#include <cstdio>
#include <vector>
#include <sys/stat.h>
#ifdef __ANDROID__
#include <SDL.h>
#include <SDL_system.h>
#include <jni.h>
#endif

// Custom menu background: MainActivity writes raw RGBA pixels of this size
// into the game directory (the native working directory).
namespace {
const int BG_W = 1024, BG_H = 512;
std::string getBgFile() {
#ifdef __ANDROID__
    const char* ext = SDL_AndroidGetExternalStoragePath();
    if (ext && ext[0]) return std::string(ext) + "/custom_bg.rgba";
#endif
    return "custom_bg.rgba";
}
GLuint bgTexture = 0;
time_t bgTime = 0;

void refreshBackground() {
        std::string bgPath = getBgFile();
	struct stat st;
	if (stat(bgPath.c_str(), &st) != 0 || st.st_size != BG_W * BG_H * 4) {
		if (bgTexture) glDeleteTextures(1, &bgTexture);
		bgTexture = 0;
		return;
	}
	if (bgTexture && st.st_mtime == bgTime && glIsTexture(bgTexture)) return;

	std::vector<unsigned char> pixels(BG_W * BG_H * 4);
	FILE* f = fopen(bgPath.c_str(), "rb");
	if (!f) return;
	bool ok = fread(&pixels[0], 1, pixels.size(), f) == pixels.size();
	fclose(f);
	if (!ok) return;

	GLint previous = 0; // restored, so the game's texture cache stays valid
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
	if (!bgTexture || !glIsTexture(bgTexture)) glGenTextures(1, &bgTexture);
	glBindTexture(GL_TEXTURE_2D, bgTexture);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, BG_W, BG_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
	glBindTexture(GL_TEXTURE_2D, previous);
	bgTime = st.st_mtime;
}

void pickBackground() {
#ifdef __ANDROID__
	JNIEnv* env = (JNIEnv*)SDL_AndroidGetJNIEnv();
	jobject activity = (jobject)SDL_AndroidGetActivity();
	jclass cls = env->GetObjectClass(activity);
	jmethodID method = env->GetMethodID(cls, "pickBackground", "()V");
	if (method) env->CallVoidMethod(activity, method);
	else env->ExceptionClear();
	env->DeleteLocalRef(cls);
	env->DeleteLocalRef(activity);
#endif
}
}

//
// Buy Button implementation
//
BuyButton::BuyButton(int id)
:	super(id, "")
{
	ImageDef def;
	// Setup the source rectangle
	def.setSrc(IntRectangle(64, 182, 190, 55));
	def.width = 75;//rc.w / 3;
	def.height = 75 * (55.0f / 190.0f);//rc.h / 3;
	def.name = "gui/gui.png";

	setImageDef(def, true);
}

void BuyButton::render(Minecraft* minecraft, int xm, int ym) {
	glColor4f2(1, 1, 1, 1);
	bool hovered = active && (minecraft->useTouchscreen()? (xm >= x && ym >= y && xm < x + width && ym < y + height) : false);
	renderBg(minecraft, xm, ym);
	TextureId texId = (_imageDef.name.length() > 0)? minecraft->textures->loadAndBindTexture(_imageDef.name) : Textures::InvalidId;
	if ( Textures::isTextureIdValid(texId) ) {
		const ImageDef& d = _imageDef;
		Tesselator& t = Tesselator::instance;
		
		t.begin();
			if (!active)				t.color(0xff808080);
			else if (hovered||selected) t.color(0xffcccccc);
			//else						t.color(0xffe0e0e0);
			else t.color(0xffffffff);

			float hx = ((float) d.width) * 0.5f;
			float hy = ((float) d.height) * 0.5f;
			const float cx = ((float)x+d.x) + hx;
			const float cy = ((float)y+d.y) + hy;
			if (hovered) {
				hx *= 0.95f;
				hy *= 0.95f;
			}

			const TextureData* td = minecraft->textures->getTemporaryTextureData(texId);
			const IntRectangle* src = _imageDef.getSrc();
			if (td != NULL && src != NULL) {
				float u0 = (src->x) / (float)td->w;
				float u1 = (src->x+src->w) / (float)td->w;
				float v0 = (src->y) / (float)td->h;
				float v1 = (src->y+src->h) / (float)td->h;
				t.vertexUV(cx-hx, cy-hy, blitOffset, u0, v0);
				t.vertexUV(cx-hx, cy+hy, blitOffset, u0, v1);
				t.vertexUV(cx+hx, cy+hy, blitOffset, u1, v1);
				t.vertexUV(cx+hx, cy-hy, blitOffset, u1, v0);
			}
		t.draw();
	}
}

namespace Touch {

// 
// Start menu screen implementation
//

StartMenuScreen::StartMenuScreen()
:	bHost(      2, "Singleplayer"),
	bJoin(      3, "Multiplayer"),
	bOptions(   4, "Settings"),
	bAccount(   6, "@"),
	bMods(      7, "Mods"),
	bSkin(      8, "Skins"),
	bExit(     10, "Quit"),
	bBackground(11, "Background"),
	bBuy(       5),
	titleW(0),
	titleH(0)
{
}

StartMenuScreen::~StartMenuScreen()
{
}

void StartMenuScreen::init()
{
	::Button* all[] = { &bHost, &bAccount, &bJoin, &bMods, &bSkin, &bExit, &bBackground, &bOptions };
	for (int i = 0; i < 8; ++i) {
		buttons.push_back(all[i]);
		tabButtons.push_back(all[i]);
	}

	#ifdef DEMO_MODE
		buttons.push_back(&bBuy);
		tabButtons.push_back(&bBuy);
	#endif

	copyright = "\xffMojang AB";//. Do not distribute!";

	#ifdef PRE_ANDROID23
		std::string versionString = Common::getGameVersionString("j");
	#else
		std::string versionString = Common::getGameVersionString();
	#endif

	#ifdef DEMO_MODE
        #ifdef __APPLE__
            version = versionString + " (Lite)";
        #else
            version = versionString + " (Demo)";
        #endif
	#else
		version = versionString;
	#endif
    
    #ifdef APPLE_DEMO_PROMOTION
        version = versionString + " (Demo)";
    #endif

	signedInAs.clear();
	if (minecraft->platform()->canCreateServers()) {
		if (minecraft->platform()->hasAccounts()) {
			std::string acc = minecraft->platform()->accountName();
			if (!acc.empty()) signedInAs = "Signed in as " + acc;
		}
	}
	bMods.active = false; // 0.6.1 has no mods
	bAccount.active = minecraft->platform()->hasAccounts();
	bJoin.active = bHost.active = bOptions.active = false;
	refreshBackground();
}

void StartMenuScreen::setupPositions() {
	// Title: wide and centred, but never taller than 28% of the screen.
	titleW = Mth::Min((int)(width * 0.7f), 320);
	titleH = titleW * 44 / 256;
	TextureId id = minecraft->textures->loadTexture("gui/title.png");
	const TextureData* data = minecraft->textures->getTemporaryTextureData(id);
	if (data) titleH = titleW * data->h / data->w;
	const int maxH = (int)(height * 0.28f);
	if (titleH > maxH) {
		titleW = titleW * maxH / titleH;
		titleH = maxH;
	}

	const int gap = 4;
	const int top = 4 + titleH + 16;
	const int rowW = Mth::Min((int)(width * 0.4f), 180);
	const int rowH = Mth::Min(26, (height - top - 6 - 3 * gap) / 4);
	const int left = (width - rowW) / 2;

	::Button* all[] = { &bHost, &bAccount, &bJoin, &bMods, &bSkin, &bExit };
	for (int i = 0; i < 6; ++i) all[i]->height = rowH;

	bHost.x = left;                  bHost.y = top;    bHost.width = rowW - rowH - gap;
	bAccount.x = left + rowW - rowH; bAccount.y = top; bAccount.width = rowH;
	bJoin.x = left; bJoin.y = top + (rowH + gap);      bJoin.width = rowW;
	bMods.x = left; bMods.y = top + 2 * (rowH + gap);  bMods.width = (rowW - gap) / 2;
	bSkin.width = bMods.width; bSkin.x = left + rowW - bSkin.width; bSkin.y = bMods.y;
	bExit.x = left; bExit.y = top + 3 * (rowH + gap);  bExit.width = rowW;

	const int sideW = Mth::Min(90, left - 8);
	bBackground.width = bOptions.width = sideW;
	bBackground.height = bOptions.height = 26;
	bBackground.x = 4;
	bOptions.x = width - sideW - 4;
	bBackground.y = bOptions.y = height - 26 - 13;

	bBuy.x = width - bBuy.width - 3;
	bBuy.y = 3;

	copyrightPosX = width - minecraft->font->width(copyright) - 1;
}

void StartMenuScreen::tick() {
	refreshBackground(); // picks up a new image from the gallery
	_updateLicense();
}

void StartMenuScreen::buttonClicked(::Button* button) {

	//if (button->id == bTest.id) {
	//	minecraft->selectLevel("Broken", "Broken", 1317199248);
	//	minecraft->hostMultiplayer();
	//	minecraft->setScreen(new ProgressScreen());
	//}
	if (button->id == bHost.id)
	{
		if (minecraft->platform()->canCreateServers()) {
			minecraft->locateMultiplayer();
			minecraft->screenChooser.setScreen(SCREEN_JOINGAME);
		} else {
		#if defined(DEMO_MODE) || defined(APPLE_DEMO_PROMOTION)
			minecraft->setScreen( new SimpleChooseLevelScreen("_DemoLevel") );
		#else
			minecraft->screenChooser.setScreen(SCREEN_SELECTWORLD);
		#endif
		}
	}
	if (button->id == bJoin.id)
	{
		if (minecraft->platform()->canCreateServers()) {
			minecraft->screenChooser.setScreen(SCREEN_PLAYERS);
		} else {
        #ifdef APPLE_DEMO_PROMOTION
            minecraft->platform()->createUserInput(DialogDefinitions::DIALOG_DEMO_FEATURE_DISABLED);
        #else
            minecraft->locateMultiplayer();
            minecraft->screenChooser.setScreen(SCREEN_JOINGAME);
        #endif
		}
	}
	if (button->id == bOptions.id)
	{
		minecraft->setScreen(new OptionsScreen());
	}
	if (button->id == bAccount.id)
	{
		minecraft->setScreen(new AccountScreen(SCREEN_STARTMENU, SCREEN_STARTMENU));
	}
	if (button->id == bSkin.id)
	{
		minecraft->setScreen(new SkinScreen());
	}
	if (button->id == bExit.id)
	{
		minecraft->quit();
	}
	if (button->id == bBackground.id)
	{
		pickBackground();
	}
	if (button->id == bBuy.id)
	{
		minecraft->platform()->buyGame();
		//minecraft->setScreen(new BuyGameScreen());
	}
}

bool StartMenuScreen::isInGameScreen() { return false; }

void StartMenuScreen::render( int xm, int ym, float a )
{
	if (bgTexture) {
		GLint previous = 0;
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
		glBindTexture(GL_TEXTURE_2D, bgTexture);
		glColor4f2(1, 1, 1, 1);
		Tesselator& b = Tesselator::instance;
		b.begin();
			b.vertexUV(0, (float)height, 0, 0, 1);
			b.vertexUV((float)width, (float)height, 0, 1, 1);
			b.vertexUV((float)width, 0, 0, 1, 0);
			b.vertexUV(0, 0, 0, 0, 0);
		b.draw();
		glBindTexture(GL_TEXTURE_2D, previous);
	} else {
		renderBackground();
	}

    glEnable2(GL_BLEND);

#if defined(RPI)
	TextureId id = minecraft->textures->loadTexture("gui/pi_title.png");
#else
	TextureId id = minecraft->textures->loadTexture("gui/title.png");
#endif
	const TextureData* data = minecraft->textures->getTemporaryTextureData(id);

	if (data) {
		minecraft->textures->bind(id);

		const float x = (float)width / 2;
		const float y = 4;
		const float wh = titleW * 0.5f;
		const float h = (float)titleH;

		// Render title text
		Tesselator& t = Tesselator::instance;
		glColor4f2(1, 1, 1, 1);
		t.begin();
			t.vertexUV(x-wh, y+h, blitOffset, 0, 1);
			t.vertexUV(x+wh, y+h, blitOffset, 1, 1);
			t.vertexUV(x+wh, y+0, blitOffset, 1, 0);
			t.vertexUV(x-wh, y+0, blitOffset, 0, 0);
		t.draw();

		// "Better Edition" plate under the right half of the title
		const std::string edition = "BETTER EDITION";
		const int ew = font->width(edition) + 10;
		const int ex = Mth::Min((int)(x + wh) - ew + 8, width - ew - 2);
		const int ey = (int)(y + h) - 1;
		fill(ex - 1, ey - 1, ex + ew + 1, ey + 13, 0xff000000);
		fill(ex, ey, ex + ew, ey + 12, 0xff4a4a4a);
		drawString(font, edition, ex + 5, ey + 2, 0xffffff55);

		drawString(font, version, 2, 2, 0xffcccccc);
		if (!signedInAs.empty())
			drawString(font, signedInAs, 4, height - 10, 0xffcccccc);
		drawString(font, copyright, copyrightPosX, height - 10, 0xffffff);
		//patch->draw(t, 0, 20);
	}
	Screen::render(xm, ym, a);
    glDisable2(GL_BLEND);
}

void StartMenuScreen::_updateLicense()
{
	int id = minecraft->getLicenseId();
	if (LicenseCodes::isReady(id))
	{
		if (LicenseCodes::isOk(id))
			bJoin.active = bHost.active = bOptions.active = true;
		else
		{
			bool hasBuyButton = minecraft->platform()->hasBuyButtonWhenInvalidLicense();
			minecraft->setScreen(new InvalidLicenseScreen(id, hasBuyButton));
		}
	} else {
		bJoin.active = bHost.active = bOptions.active = false;
	}
}

bool StartMenuScreen::handleBackEvent( bool isDown ) {
	minecraft->quit();
	return true;
}

};
