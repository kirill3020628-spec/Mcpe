#include <vector>
#include <zlib.h>
#include "RegionFile.h"
#include "../../../platform/log.h"

const int SECTOR_BYTES = 4096;
const int HEADER_SECTORS = 16;
const int SECTOR_INTS = (SECTOR_BYTES * HEADER_SECTORS) / 4;
const int SECTOR_COLS = 128;

static const char* const REGION_DAT_NAME = "chunks.dat";

static void logAssert(int actual, int expected) {
	if (actual != expected) {
		LOGI("ERROR: I/O operation failed (%d vs %d)\n", actual, expected);
	}
}

RegionFile::RegionFile(const std::string& basePath)
:	file(NULL)
{
	filename = basePath;
	filename += "/";
	filename += REGION_DAT_NAME;

	offsets = new int[SECTOR_INTS];

	emptyChunk = new int[SECTOR_INTS];
	memset(emptyChunk, 0, SECTOR_INTS * sizeof(int));
}

RegionFile::~RegionFile()
{
	close();
	delete [] offsets;
	delete [] emptyChunk;
}

bool RegionFile::open()
{
	close();

	memset(offsets, 0, SECTOR_INTS * sizeof(int));

	// attempt to open file
	file = fopen(filename.c_str(), "r+b");
	if (file)
	{
		// read offset table
		logAssert(fread(offsets, sizeof(int), SECTOR_INTS, file), SECTOR_INTS);

		// mark initial sector as blocked
		for (int h = 0; h < HEADER_SECTORS; h++) sectorFree[h] = false;

		// setup blocked sectors
		for (int sector = 0; sector < SECTOR_INTS; sector++)
		{
			int offset = offsets[sector];
			if (offset)
			{
				int base = offset >> 8;
				int count = offset & 0xff;

				for (int i = 0; i < count; i++)
				{
					sectorFree[base + i] = false;
				}
			}
		}
	}
	else
	{
		// new world
		file = fopen(filename.c_str(), "w+b");
		if (!file)
		{
			LOGI("Failed to create chunk file %s\n", filename.c_str());
			return false;
		}

		// write sector header (all zeroes)
		logAssert(fwrite(offsets, sizeof(int), SECTOR_INTS, file), SECTOR_INTS);

		// mark initial sector as blocked
		for (int h = 0; h < HEADER_SECTORS; h++) sectorFree[h] = false;
	}

	return file != NULL;
}

void RegionFile::close()
{
	if (file)
	{
		fclose(file);
		file = NULL;
	}
}

bool RegionFile::readChunk(int x, int z, RakNet::BitStream** destChunkData)
{
	int offset = offsets[x + z * SECTOR_COLS];
	if (offset == 0) return false;

	int sector = offset >> 8;
	int count = offset & 0xff;

	fseek(file, sector * SECTOR_BYTES, SEEK_SET);
	int rawSize = 0;
	if (fread(&rawSize, sizeof(int), 1, file) != 1) return false;

	bool isCompressed = (rawSize < 0);
	int payloadSize = (isCompressed ? -rawSize : rawSize) - sizeof(int);
	if (payloadSize <= 0 || payloadSize > count * SECTOR_BYTES) return false;

	unsigned char* buf = new unsigned char[payloadSize];
	if ((int)fread(buf, 1, payloadSize, file) != payloadSize) {
		delete [] buf;
		return false;
	}

	if (isCompressed) {
		uLongf uncompLen = 256 * 1024;
		unsigned char* uncompBuf = new unsigned char[uncompLen];
		if (uncompress(uncompBuf, &uncompLen, buf, payloadSize) != Z_OK) {
			delete [] buf;
			delete [] uncompBuf;
			return false;
		}
		delete [] buf;
		*destChunkData = new RakNet::BitStream(uncompBuf, (unsigned int)uncompLen, false);
		delete [] uncompBuf;
	} else {
		*destChunkData = new RakNet::BitStream(buf, payloadSize, false);
		delete [] buf;
	}
	return true;
}

bool RegionFile::writeChunk(int x, int z, RakNet::BitStream& chunkData)
{
	uLongf compBound = compressBound(chunkData.GetNumberOfBytesUsed());
	static std::vector<unsigned char> compCache;
	compCache.resize(compBound);
	uLongf compLen = compBound;
	bool useZlib = (compress2(compCache.data(), &compLen, chunkData.GetData(), chunkData.GetNumberOfBytesUsed(), 1) == Z_OK && (int)compLen < chunkData.GetNumberOfBytesUsed());
	int payloadBytes = useZlib ? (int)compLen : chunkData.GetNumberOfBytesUsed();
	int size = payloadBytes + sizeof(int);

	int offset = offsets[x + z * SECTOR_COLS];
	int sectorNum = offset >> 8;
	int sectorCount = offset & 0xff;
	int sectorsNeeded = (size / SECTOR_BYTES) + 1;

	if (sectorsNeeded > 256)
	{
		LOGI("ERROR: Chunk is too big to be saved to file\n");
		return false;
	}

	if (sectorNum != 0 && sectorCount == sectorsNeeded) {
		// the sector can be written on top of its old data
		write(sectorNum, chunkData);
	}
	else
	{
		// we need a new location

		// mark old sectors as free
		for (int i = 0; i < sectorCount; i++)
		{
			sectorFree[sectorNum + i] = true;
		}

		// find an available slot with enough run length
		int slot = 0;
		int runLength = 0;
		bool extendFile = false;
		while (runLength < sectorsNeeded)
		{
			if (sectorFree.find(slot + runLength) == sectorFree.end())
			{
				extendFile = true;
				break;
			}
			if (sectorFree[slot + runLength] == true)
			{
				runLength++;
			}
			else
			{
				slot = slot + runLength + 1;
				runLength = 0;
			}
		}

		if (extendFile)
		{
			fseek(file, 0, SEEK_END);
			for (int i = 0; i < (sectorsNeeded - runLength); i++)
			{
				fwrite(emptyChunk, sizeof(int), SECTOR_BYTES / 4, file);
				sectorFree[bool RegionFile::write(int sector, RakNet::BitStream& chunkData)
{
	fseek(file, sector * SECTOR_BYTES, SEEK_SET);
	uLongf compBound = compressBound(chunkData.GetNumberOfBytesUsed());
	std::vector<unsigned char> compBuf(compBound);
	uLongf compLen = compBound;
	bool useZlib = (compress2(compBuf.data(), &compLen, chunkData.GetData(), chunkData.GetNumberOfBytesUsed(), 1) == Z_OK && (int)compLen < chunkData.GetNumberOfBytesUsed());
	if (useZlib) {
		int negSize = -((int)compLen + (int)sizeof(int));
		fwrite(&negSize, sizeof(int), 1, file);
		fwrite(compBuf.data(), 1, compLen, file);
	} else {
		int size = chunkData.GetNumberOfBytesUsed() + sizeof(int);
		fwrite(&size, sizeof(int), 1, file);
		fwrite(chunkData.GetData(), 1, chunkData.GetNumberOfBytesUsed(), file);
	}
	return true;
}
