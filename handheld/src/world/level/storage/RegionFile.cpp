#include <zlib.h>
#include <vector>
#include "RegionFile.h"
#include "../../../platform/log.h"

const int SECTOR_BYTES = 4096;
const int HEADER_SECTORS = 16;
const int SECTOR_INTS = (SECTOR_BYTES * HEADER_SECTORS) / 4;
const int SECTOR_COLS = 128;
const int SECTOR_INTS_PER_SECTOR = SECTOR_BYTES / 4;

const char* const REGION_DAT_NAME = "chunks.dat";

RegionFile::RegionFile(const std::string& basePath)
{
filename = basePath;
filename += "/";
filename += REGION_DAT_NAME;

offsets = new int[SECTOR_INTS];
emptyChunk = new int[SECTOR_INTS_PER_SECTOR];
memset(emptyChunk, 0, SECTOR_BYTES);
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

file = fopen(filename.c_str(), "r+b");
if (file)
{
logAssert(fread(offsets, sizeof(int), SECTOR_INTS, file), SECTOR_INTS);
for (int h = 0; h < HEADER_SECTORS; h++) sectorFree[h] = false;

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
file = fopen(filename.c_str(), "w+b");
if (!file)
{
LOGI("Failed to create chunk file %s\n", filename.c_str());
return false;
}
for (int h = 0; h < HEADER_SECTORS; h++)
{
logAssert(fwrite(emptyChunk, sizeof(int), SECTOR_INTS_PER_SECTOR, file), SECTOR_INTS_PER_SECTOR);
sectorFree[h] = false;
}
}
return true;
}

void RegionFile::close()
{
if (file)
{
fclose(file);
file = 0;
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
if ((int)fread(buf, 1, payloadSize, file) != payloadSize)
{
delete [] buf;
return false;
}

if (isCompressed)
{
uLongf uncompLen = 256 * 1024;
unsigned char* uncompBuf = new unsigned char[uncompLen];
if (uncompress(uncompBuf, &uncompLen, buf, payloadSize) != Z_OK)
{
delete [] buf;
delete [] uncompBuf;
return false;
}
delete [] buf;
*destChunkData = new RakNet::BitStream(uncompBuf, (unsigned int)uncompLen, false);
delete [] uncompBuf;
}
else
{
*destChunkData = new RakNet::BitStream(buf, payloadSize, false);
delete [] buf;
}
return true;
}

bool RegionFile::writeChunk(int x, int z, RakNet::BitStream& chunkData)
{
uLongf compBound = compressBound(chunkData.GetNumberOfBytesUsed());
std::vector<unsigned char> compBuf(compBound);
uLongf compLen = compBound;
bool useZlib = (compress2(compBuf.data(), &compLen, chunkData.GetData(), chunkData.GetNumberOfBytesUsed(), 1) == Z_OK && (int)compLen < chunkData.GetNumberOfBytesUsed());

int payloadBytes = useZlib ? (int)compLen : chunkData.GetNumberOfBytesUsed();
int size = payloadBytes + sizeof(int);
int sectorsNeeded = (size / SECTOR_BYTES) + 1;

if (sectorsNeeded > 256)
{
LOGI("ERROR: Chunk is too big to be saved to file\n");
return false;
}

int offset = offsets[x + z * SECTOR_COLS];
int sectorNumber = offset >> 8;
int sectorsAllocated = offset & 0xff;

if (sectorNumber != 0 && sectorsAllocated == sectorsNeeded)
{
write(sectorNumber, chunkData);
}
else
{
for (int i = 0; i < sectorsAllocated; i++)
{
sectorFree[sectorNumber + i] = true;
}

int runStart = 0;
int runLength = 0;
bool extendFile = false;
while (runLength < sectorsNeeded)
{
if (sectorFree.find(runStart + runLength) == sectorFree.end())
{
extendFile = true;
break;
}
if (sectorFree[runStart + runLength] == true)
{
runLength++;
}
else
{
runStart = runStart + runLength + 1;
runLength = 0;
}
}

if (extendFile)
{
fseek(file, 0, SEEK_END);
for (int i = 0; i < (sectorsNeeded - runLength); i++)
{
fwrite(emptyChunk, sizeof(int), SECTOR_INTS_PER_SECTOR, file);
sectorFree[runStart + i] = true;
}
}

offsets[x + z * SECTOR_COLS] = (runStart << 8) | sectorsNeeded;
for (int i = 0; i < sectorsNeeded; i++)
{
sectorFree[runStart + i] = false;
}

write(runStart, chunkData);

fseek(file, (x + z * SECTOR_COLS) * sizeof(int), SEEK_SET);
fwrite(&offsets[x + z * SECTOR_COLS], sizeof(int), 1, file);
}

return true;
}

bool RegionFile::write(int sector, RakNet::BitStream& chunkData)
{
fseek(file, sector * SECTOR_BYTES, SEEK_SET);
uLongf compBound = compressBound(chunkData.GetNumberOfBytesUsed());
std::vector<unsigned char> compBuf(compBound);
uLongf compLen = compBound;
bool useZlib = (compress2(compBuf.data(), &compLen, chunkData.GetData(), chunkData.GetNumberOfBytesUsed(), 1) == Z_OK && (int)compLen < chunkData.GetNumberOfBytesUsed());

if (useZlib)
{
int negSize = -((int)compLen + (int)sizeof(int));
logAssert(fwrite(&negSize, sizeof(int), 1, file), 1);
logAssert(fwrite(compBuf.data(), 1, compLen, file), compLen);
}
else
{
int size = chunkData.GetNumberOfBytesUsed() + sizeof(int);
logAssert(fwrite(&size, sizeof(int), 1, file), 1);
logAssert(fwrite(chunkData.GetData(), 1, chunkData.GetNumberOfBytesUsed(), file), chunkData.GetNumberOfBytesUsed());
}
return true;
}
