#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS_CRAFT_PaneCraftingScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS_CRAFT_PaneCraftingScreen_H__

#include "../../Screen.h"
#include "../../../../world/item/crafting/Recipes.h"
#include "../../../../world/item/ItemInstance.h"

#include "../../components/ScrollingPane.h"
#include "../../components/Button.h"
#include "../../components/ImageButton.h"
#include "../../components/ItemPane.h"

class Font;
class CItem;
class Textures;
class NinePatchLayer;

class CraftButton:	public ImageButton
{
	typedef ImageButton super;
public:
	CraftButton(int id);
	~CraftButton();

	void init(Textures*);
	void setSize(float w, float h);

	void setNumItems(int i) { numItems = i; }
	IntRectangle getItemPos(int i);
	void renderBg(Minecraft* minecraft, int xm, int ym);
private:
	NinePatchLayer* bg;
	NinePatchLayer* bgSelected;
	int numItems;
};

class PaneCraftingScreen:	public Screen
{
	typedef Screen super;
	typedef std::vector<CItem*> ItemList;
public:
	PaneCraftingScreen(int craftingSize);
	~PaneCraftingScreen();

	void init();
	void setupPositions();
	void removed();

	void render(int xm, int ym, float a);
	bool renderGameBehind();
	bool closeOnPlayerHurt();
	bool handleBackEvent(bool isDown);
	void buttonClicked(Button* button);
	void keyPressed( int eventKey );
protected:
	void setSingleCategoryAndIcon(int categoryBitmask, int categoryIcon);
	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);
private:
	/// Filter out non craftable recipes.
	/// The default implementation calls bool filterRecipe(r) for every
	/// Recipe r and keeps the ones that returned true.
	/// A crafting size filter has already been applied.
	virtual void filterRecipes(RecipeList& recipes);
	virtual bool filterRecipe(const Recipe& recipe) = 0;

	void addItem(Recipe* recipe);
	void recheckRecipes();
	void craftSelectedItem();
	int gridSize() const;
	void drawBox(int x, int y, int w, int h, int color);
	void drawItem(const ItemInstance& item, int x, int y);

	ItemList _items;  // owns every entry
	ItemList _list;   // what "Available" shows, craftable first
	CItem* currentItem;

	Touch::TButton btnInv, btnCraftTab, btnClose, btnCraft;

	int craftingSize;
	int numCategories;
	int categoryMask;

	int _winX, _winY, _winW, _winH;
	int _listX, _listY, _listW, _rows;
	int _gridX, _gridY, _cell;
	int _scroll, _pressScroll, _pressY;
	bool _pressed, _scrolled;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS_CRAFT_PaneCraftingScreen_H__*/
