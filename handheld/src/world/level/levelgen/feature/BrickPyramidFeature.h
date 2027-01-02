#ifndef NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_FEATURE__BrickPyramidFeature_H__
#define NET_MINECRAFT_WORLD_LEVEL_LEVELGEN_FEATURE__BrickPyramidFeature_H__

#include "Feature.h"
#include <vector>

class ItemInstance;

// Rare step pyramid (35x35x18) with a two-level maze of 7 rooms and a treasury.
class BrickPyramidFeature: public Feature
{
public:
	// Rarity / distance check for one chunk. Call from postProcess.
	static void tryGenerate(Level* level, int xt, int zt);

	// x, z = pyramid centre; y is ignored (taken from the terrain).
	virtual bool place(Level* level, Random* random, int x, int y, int z);

private:
	static const int HALF = 17;      // 35x35
	static const int HEIGHT = 18;
	static const int PITCH = 6;      // maze grid step, rooms share walls

	bool findBaseY(Level* level, int cx, int cz, int dx, int dz, int& y0);
	void set(Level* level, int x, int y, int z, int tile, int data = 0);
	void fill(Level* level, int x0, int y0, int z0, int x1, int y1, int z1, int tile);
	void torch(Level* level, int x, int y, int z, int supportX, int supportZ);
	void decorate(Level* level, Random* random, int cx, int fy, int cz, int r, bool hasShaft);
	void spawnMonster(Level* level, Random* random, int x, int y, int z);
	void placeTreasure(Level* level, Random* random, int cx, int fy, int cz, int doorX, int doorZ);
};

#endif
