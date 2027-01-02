#include "BrickPyramidFeature.h"

#include "../../tile/Tile.h"
#include "../../tile/LeafTile.h"
#include "../../tile/entity/ChestTileEntity.h"
#include "../../material/Material.h"
#include "../../../item/Item.h"
#include "../../../item/ItemInstance.h"
#include "../../../entity/monster/Zombie.h"
#include "../../../entity/monster/Skeleton.h"
#include "../../../../util/Random.h"

#include <cstdlib>

namespace {

enum CellType { MAIN, DEAD, LAND, TREASURE };
struct Cell { int level, gi, gj, type, parent; };

// Maze template on a 5x5 grid, two underground levels.
// Every MAIN room has exactly 3 exits besides the way in: 2 dead ends + 1 onward.
// LAND is a small room with a ladder down to the MAIN room right below it.
const Cell CELLS[] = {
	{0,1,1,MAIN,-1}, {0,0,1,DEAD,0}, {0,1,0,DEAD,0},      // room 1
	{0,1,2,MAIN,0},  {0,0,2,DEAD,3}, {0,1,3,DEAD,3},      // room 2
	{0,2,2,MAIN,3},  {0,2,1,DEAD,6}, {0,2,3,DEAD,6},      // room 3
	{0,3,2,MAIN,6},  {0,3,1,DEAD,9}, {0,4,2,DEAD,9},      // room 4
	{0,3,3,LAND,9},
	{1,3,3,MAIN,-1}, {1,4,3,DEAD,13}, {1,3,4,DEAD,13},    // room 5
	{1,2,3,MAIN,13}, {1,1,3,DEAD,16}, {1,2,4,DEAD,16},    // room 6
	{1,2,2,MAIN,16}, {1,1,2,DEAD,19}, {1,3,2,DEAD,19},    // room 7
	{1,2,1,TREASURE,19}                                   // room 8
};
const int CELL_COUNT = sizeof(CELLS) / sizeof(CELLS[0]);

int halfOf(int type) { return (type == MAIN || type == TREASURE) ? 3 : 2; }

}

/*static*/
void BrickPyramidFeature::tryGenerate(Level* level, int xt, int zt)
{
	// Own Random: does not disturb the vanilla decoration sequence
	// and stays deterministic if chunk generation re-enters.
	Random r;
	r.setSeed(level->getSeed() ^ (long)(xt * 318279123L + zt * 919871L) ^ 0x50595241L);
	if (r.nextInt(400) != 0) return;

	int x = xt * 16 + 16;
	int z = zt * 16 + 16;

	Pos spawn = level->getSharedSpawnPos();
	long sx = x - spawn.x;
	long sz = z - spawn.z;
	if (sx * sx + sz * sz < 128L * 128L) return;

	BrickPyramidFeature feature;
	feature.place(level, &r, x, 0, z);
}

bool BrickPyramidFeature::findBaseY(Level* level, int cx, int cz, int dx, int dz, int& y0)
{
	int minY = 127, maxY = 0;
	for (int ox = -15; ox <= 15; ox += 5) {
		for (int oz = -15; oz <= 15; oz += 5) {
			int y = level->getTopSolidBlock(cx + ox, cz + oz) - 1;
			if (y < 62) return false;
			int t = level->getTile(cx + ox, y, cz + oz);
			int sea = level->getTile(cx + ox, 63, cz + oz);
			if (t == Tile::ice->id || t == Tile::water->id || t == Tile::calmWater->id) return false;
			if (sea == Tile::ice->id || sea == Tile::water->id || sea == Tile::calmWater->id) return false;
			if (y < minY) minY = y;
			if (y > maxY) maxY = y;
		}
	}
	if (maxY - minY > 8) return false;

	// Base level = ground right in front of the portal
	y0 = level->getTopSolidBlock(cx + dx * 21, cz + dz * 21) - 1;
	return y0 >= 62 && y0 <= 100;
}

void BrickPyramidFeature::set(Level* level, int x, int y, int z, int tile, int data)
{
	placeBlock(level, x, y, z, tile, data);
}

void BrickPyramidFeature::fill(Level* level, int x0, int y0, int z0, int x1, int y1, int z1, int tile)
{
	for (int x = x0; x <= x1; x++)
		for (int z = z0; z <= z1; z++)
			for (int y = y0; y <= y1; y++)
				set(level, x, y, z, tile);
}

void BrickPyramidFeature::torch(Level* level, int x, int y, int z, int supportX, int supportZ)
{
	int data = 5;
	if      (supportX < x) data = 1;
	else if (supportX > x) data = 2;
	else if (supportZ < z) data = 3;
	else if (supportZ > z) data = 4;
	set(level, x, y, z, Tile::torch->id, data);
	// onPlace() may pick another wall, so force the orientation
	level->setDataNoUpdate(x, y, z, data);
}

// r = interior half size, fy = floor y (air starts at fy+1)
void BrickPyramidFeature::decorate(Level* level, Random* random, int cx, int fy, int cz, int r, bool hasShaft)
{
	const int LEAF_PERSISTENT = 4; // otherwise leaves decay without a log
	for (int x = -r; x <= r; x++) {
		for (int z = -r; z <= r; z++) {
			bool wallX = std::abs(x) == r;
			bool wallZ = std::abs(z) == r;
			if (!wallX && !wallZ) continue;
			if (x == 0 || z == 0) continue;            // doorways
			if (hasShaft && x > 0 && z > 0) continue;  // keep the ladder free
			bool corner = wallX && wallZ;
			if (random->nextInt(corner ? 4 : 5) < (corner ? 3 : 1)) {
				set(level, cx + x, fy + 1, cz + z, Tile::leaves->id, LEAF_PERSISTENT);
				if (corner && random->nextInt(2) == 0)
					set(level, cx + x, fy + 2, cz + z, Tile::leaves->id, LEAF_PERSISTENT);
			}
		}
	}

	// One sparse wall torch at eye height, never in a doorway
	int side = random->nextBoolean() ? 1 : -1;
	if (random->nextBoolean())
		torch(level, cx + side * r, fy + 3, cz - 1, cx + side * (r + 1), cz - 1);
	else
		torch(level, cx - 1, fy + 3, cz + side * r, cx - 1, cz + side * (r + 1));
}

void BrickPyramidFeature::spawnMonster(Level* level, Random* random, int x, int y, int z)
{
	if (level->isClientSide) return;

	Mob* mob;
	if (random->nextBoolean()) mob = new Zombie(level);
	else                       mob = new Skeleton(level);

	mob->moveTo(x + 0.5f, (float)y, z + 0.5f, random->nextFloat() * 360.0f, 0);
	// The chunk is loaded (we have just written blocks here)
	level->addEntity(mob);
}

void BrickPyramidFeature::placeTreasure(Level* level, Random* random, int cx, int fy, int cz, int doorX, int doorZ)
{
	static const int POS[9][2] = {
		{-2,-2}, {0,-2}, {2,-2}, {-2,0}, {0,0}, {2,0}, {-2,2}, {0,2}, {2,2}
	};

	std::vector<ChestTileEntity*> chests;
	int wanted = 6 + random->nextInt(3); // 6..8

	for (int i = 0; i < 9 && (int)chests.size() < wanted; i++) {
		int ox = POS[i][0], oz = POS[i][1];
		if (ox == doorX * 2 && oz == doorZ * 2) continue; // keep the entrance clear

		int x = cx + ox, y = fy + 1, z = cz + oz;
		int facing = 3;
		if (oz > 0) facing = 2;
		else if (oz == 0 && ox < 0) facing = 5;
		else if (oz == 0 && ox > 0) facing = 4;

		set(level, x, y, z, Tile::chest->id, facing);
		level->setDataNoUpdate(x, y, z, facing);

		TileEntity* te = level->getTileEntity(x, y, z);
		if (te == NULL) {
			te = new ChestTileEntity();
			level->setTileEntity(x, y, z, te);
		}
		chests.push_back(static_cast<ChestTileEntity*>(te));
	}
	if (chests.empty()) return;

	// Collect all stacks first, then scatter them over random free slots
	std::vector<ItemInstance> loot;

	struct Add {
		static void item(std::vector<ItemInstance>& out, Item* it, int total) {
			int max = it->getMaxStackSize();
			while (total > 0) {
				int n = total < max ? total : max;
				if (n > 16 && max > 1) n = 16; // spread over several slots
				out.push_back(ItemInstance(it, n));
				total -= n;
			}
		}
		static void blocks(std::vector<ItemInstance>& out, Random* rnd, Tile* t, int stacks) {
			for (int i = 0; i < stacks; i++)
				out.push_back(ItemInstance(t, 32 + rnd->nextInt(33)));
		}
	};

	Add::item(loot, Item::emerald,   4 + random->nextInt(22));  // emerald == diamond in 0.6.1
	Add::item(loot, Item::ironIngot, 6 + random->nextInt(35));
	Add::item(loot, Item::goldIngot, 6 + random->nextInt(35));
	Add::item(loot, Item::string,    10 + random->nextInt(61));

	int food = 10 + random->nextInt(61);                        // pork + beef together
	int pork = random->nextInt(food + 1);
	Add::item(loot, Item::porkChop_raw, pork);
	Add::item(loot, Item::beef_raw, food - pork);

	Add::item(loot, Item::sulphur,   30 + random->nextInt(61));
	Add::item(loot, Item::bed,       2 + random->nextInt(3));

	Add::blocks(loot, random, Tile::stoneBrick, 3);             // cobblestone
	Add::blocks(loot, random, Tile::redBrick,   3);
	Add::blocks(loot, random, Tile::wood,       3);             // planks
	Add::blocks(loot, random, Tile::glass,      2);
	Add::blocks(loot, random, Tile::obsidian,   2);

	int reactors = 2 + random->nextInt(3);
	loot.push_back(ItemInstance(Tile::netherReactor, reactors));

	for (size_t i = 0; i < loot.size(); i++) {
		ChestTileEntity* chest = chests[i % chests.size()];
		int size = chest->getContainerSize();
		int slot = random->nextInt(size);
		for (int n = 0; n < size; n++, slot = (slot + 1) % size) {
			ItemInstance* cur = chest->getItem(slot);
			if (cur != NULL && cur->count > 0) continue;
			ItemInstance* stack = new ItemInstance(loot[i]);
			chest->setItem(slot, stack);
			// setItem may copy or take ownership: free only if copied
			if (chest->getItem(slot) != stack) delete stack;
			break;
		}
	}
}

bool BrickPyramidFeature::place(Level* level, Random* random, int cx, int, int cz)
{
	// Which face gets the portal
	static const int DIRS[4][2] = { {0,1}, {1,0}, {0,-1}, {-1,0} };
	int face = random->nextInt(4);
	int dx = DIRS[face][0], dz = DIRS[face][1];
	int sx = -dz, sz = dx;

	int y0;
	if (!findBaseY(level, cx, cz, dx, dz, y0)) return false;

	const int brick = Tile::redBrick->id;

	// --- foundation down to the ground ---
	for (int x = cx - HALF; x <= cx + HALF; x++) {
		for (int z = cz - HALF; z <= cz + HALF; z++) {
			for (int y = y0 - 1; y > 50; y--) {
				int t = level->getTile(x, y, z);
				if (t != 0 && t != Tile::leaves->id && Tile::tiles[t]->material->isSolid()) break;
				set(level, x, y, z, brick);
			}
		}
	}

	// --- solid step pyramid ---
	for (int k = 0; k < HEIGHT; k++) {
		int h = HALF - k;
		fill(level, cx - h, y0 + k, cz - h, cx + h, y0 + k, cz + h, brick);
	}

	// local (a = across, b = outwards) -> world
	#define WX(a, b) (cx + (a) * sx + (b) * dx)
	#define WZ(a, b) (cz + (a) * sz + (b) * dz)

	// --- portal, protrudes 2 blocks beyond the base edge ---
	for (int b = 15; b <= HALF + 2; b++) {
		for (int a = -1; a <= 1; a++) {
			for (int y = y0; y <= y0 + 4; y++)
				set(level, WX(a, b), y, WZ(a, b), brick);
			for (int y = y0 - 1; y > 50; y--) {
				int t = level->getTile(WX(a, b), y, WZ(a, b));
				if (t != 0 && t != Tile::leaves->id && Tile::tiles[t]->material->isSolid()) break;
				set(level, WX(a, b), y, WZ(a, b), brick);
			}
		}
	}
	// clear the approach
	for (int b = HALF + 3; b <= HALF + 4; b++) {
		for (int a = -1; a <= 1; a++) {
			set(level, WX(a, b), y0, WZ(a, b), brick);
			for (int y = y0 + 1; y <= y0 + 3; y++)
				set(level, WX(a, b), y, WZ(a, b), 0);
		}
	}

	// --- maze position (8 symmetries of the grid) ---
	bool swapAxes = random->nextBoolean();
	int mirrorX = random->nextBoolean() ? 1 : -1;
	int mirrorZ = random->nextBoolean() ? 1 : -1;

	int px[CELL_COUNT], pz[CELL_COUNT], py[CELL_COUNT];
	for (int i = 0; i < CELL_COUNT; i++) {
		int u = (CELLS[i].gi - 2) * PITCH;
		int v = (CELLS[i].gj - 2) * PITCH;
		if (swapAxes) { int t = u; u = v; v = t; }
		px[i] = cx + u * mirrorX;
		pz[i] = cz + v * mirrorZ;
		py[i] = y0 - 6 * (CELLS[i].level + 1); // floor y
	}

	// --- shells, then interiors, then doorways ---
	for (int i = 0; i < CELL_COUNT; i++) {
		int h = halfOf(CELLS[i].type);
		fill(level, px[i] - h, py[i], pz[i] - h, px[i] + h, py[i] + 4, pz[i] + h, brick);
	}
	for (int i = 0; i < CELL_COUNT; i++) {
		int r = halfOf(CELLS[i].type) - 1;
		fill(level, px[i] - r, py[i] + 1, pz[i] - r, px[i] + r, py[i] + 3, pz[i] + r, 0);
	}
	for (int i = 0; i < CELL_COUNT; i++) {
		int p = CELLS[i].parent;
		if (p < 0) continue;
		int ux = (px[i] - px[p]) / PITCH;
		int uz = (pz[i] - pz[p]) / PITCH;
		for (int t = 3; t <= 4; t++)
			fill(level, px[p] + ux * t, py[p] + 1, pz[p] + uz * t,
			            px[p] + ux * t, py[p] + 2, pz[p] + uz * t, 0);
	}

	// --- room contents (monsters last, after all blocks) ---
	int landing = -1, room5 = -1;
	for (int i = 0; i < CELL_COUNT; i++) {
		int type = CELLS[i].type;
		int x = px[i], y = py[i], z = pz[i];
		if (type == LAND) landing = i;
		if (type == MAIN && CELLS[i].level == 1 && CELLS[i].parent < 0) room5 = i;

		bool hasShaft = (type == LAND) || (type == MAIN && CELLS[i].parent < 0);
		decorate(level, random, x, y, z, halfOf(type) - 1, hasShaft);

		if (type == MAIN) {
			if (i >= CELL_COUNT - 5) {
				set(level, x, y,     z, Tile::lightGem->id);
				set(level, x, y + 1, z, Tile::glass->id);
				set(level, x, y + 2, z, Tile::netherReactor->id);
			} else {
				set(level, x, y,     z, Tile::mossStone->id);
				set(level, x, y + 1, z, Tile::torch->id);
			}
		}
	}

	// --- ladder: room 4 side -> room 5 ---
	{
		int x = px[landing] + 1, z = pz[landing] + 1;
		int bottom = py[room5] + 1;
		int top = py[landing] + 1;
		for (int y = bottom; y <= top; y++) {
			set(level, x + 1, y, z, brick);   // support
			set(level, x, y, z, Tile::ladder->id, 4);
			level->setDataNoUpdate(x, y, z, 4);
		}
	}

	// --- ladder: entrance corridor -> room 1 ---
	int shaftX = px[0] + 2, shaftZ = pz[0] + 2;
	for (int y = py[0] + 1; y <= y0; y++) {
		set(level, shaftX + 1, y, shaftZ, brick);
		set(level, shaftX, y, shaftZ, Tile::ladder->id, 4);
		level->setDataNoUpdate(shaftX, y, shaftZ, 4);
	}

	// --- 1 wide corridor from the portal to the shaft ---
	int sa = (shaftX - cx) * sx + (shaftZ - cz) * sz;
	int sb = (shaftX - cx) * dx + (shaftZ - cz) * dz;
	for (int b = sb; b <= HALF + 2; b++) {
		set(level, WX(0, b), y0 + 1, WZ(0, b), 0);
		set(level, WX(0, b), y0 + 2, WZ(0, b), 0);
	}
	for (int a = (sa < 0 ? sa : 0); a <= (sa > 0 ? sa : 0); a++) {
		set(level, WX(a, sb), y0 + 1, WZ(a, sb), 0);
		set(level, WX(a, sb), y0 + 2, WZ(a, sb), 0);
	}

	// --- portal opening 1x3 and 6 torches (3 per post) ---
	for (int y = y0 + 1; y <= y0 + 3; y++) {
		set(level, WX(0, HALF + 2), y, WZ(0, HALF + 2), 0);
		for (int a = -1; a <= 1; a += 2)
			torch(level, WX(a, HALF + 3), y, WZ(a, HALF + 3), WX(a, HALF + 2), WZ(a, HALF + 2));
	}
	#undef WX
	#undef WZ

	// --- treasury ---
	for (int i = 0; i < CELL_COUNT; i++) {
		if (CELLS[i].type != TREASURE) continue;
		int p = CELLS[i].parent;
		placeTreasure(level, random, px[i], py[i], pz[i],
		              (px[p] - px[i]) / PITCH, (pz[p] - pz[i]) / PITCH);
	}

	// --- monsters ---
	static const int SPOTS[4][2] = { {-1,-1}, {1,-1}, {-1,1}, {-2,0} };
	for (int i = 0; i < CELL_COUNT; i++) {
		if (CELLS[i].type == MAIN) {
			int count = 2 + random->nextInt(3); // 2..4
			for (int m = 0; m < count; m++)
				spawnMonster(level, random, px[i] + SPOTS[m][0], py[i] + 1, pz[i] + SPOTS[m][1]);
		} else if (CELLS[i].type == DEAD) {
			spawnMonster(level, random, px[i], py[i] + 1, pz[i]);
		}
	}

	return true;
}
