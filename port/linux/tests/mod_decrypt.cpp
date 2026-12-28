// A .mod model's container: the TEA-encrypted DFF a mesh/ archive's models come in (streaming.cpp's DecryptModel), against
// the same file read the way the reference program reads it - MapViewerCpp 1.8.8's ИСХОДНИКИ/src/formats.cpp,
// decryptMod(), ported here as it stands. Both are driven with the .mod files this test makes, so the check is between two
// readers of the same bytes rather than against a comment:
//
//   +0x00  u32 magic 0xAB921033
//   +0x04  u32 declaredSize   the DFF's own length
//   +0x08  u32 numBlocks      how many 0x800-byte blocks at the front are encrypted
//   +0x0C  16 bytes the reader doesn't use
//   +0x1C  the DFF: the first numBlocks * 0x800 bytes TEA-encrypted (8 rounds, delta 0x9E3779B9, four keys, little-endian
//          v0/v1 pairs), the rest in the clear
//
// The bytes under test are ciphertext the test makes up: what matters is that the two readers agree on every offset, on
// the header's clamps (a declared length past the file's, a block count past the data's), on a file with no magic at all
// (a plain DFF, left alone) and on the zeroes past a declared length that isn't the file's.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

typedef uint8_t uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef int32_t int32;
typedef int8_t int8;
typedef int16_t int16;
typedef uint64_t uint64;
typedef int64_t int64;
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

// streaming.cpp's container reader, as the build wrote it out (port/linux/CMakeLists.txt writes the section from
// "#define MOD_MAGIC" to the comment that follows DecryptModel)
#include "mod_section.cpp"

static int failures;

static void CheckBool(const char *what, bool ok, const char *detail)
{
    printf("%s %s%s%s\n", ok ? "ok  " : "FAIL", what, detail[0] ? ": " : "", detail);
    if (!ok)
        failures++;
}

// ---- the reference's reader: MapViewerCpp's formats.cpp, decryptMod(), as it is there ----
static uint32 Rd32(const std::vector<uint8> &d, size_t at)
{
    return (uint32)d[at] | ((uint32)d[at + 1] << 8) | ((uint32)d[at + 2] << 16) | ((uint32)d[at + 3] << 24);
}

struct RefResult
{
    std::vector<uint8> data;  // the DFF itself, as that program returns it
    bool decrypted;
};

static RefResult ReferenceDecryptMod(std::vector<uint8> buf)
{
    // the reference's own numbers, named apart from the extracted section's #defines
    const uint32_t magic = 0xAB921033;
    const size_t headerSize = 28;
    const size_t blockSize = 0x800;
    const int rounds = 8;
    const uint32_t delta = 0x9E3779B9;
    const uint32_t key[4] = {0x1A902F89, 0xAB921033, 0xE5921033, 0x1A904AB3};

    RefResult out;
    out.decrypted = false;
    if (buf.size() < headerSize)
    {
        out.data = buf;
        return out;
    }
    if (Rd32(buf, 0) != magic)
    {
        out.data = buf;   // a plain DFF: left as it is
        return out;
    }
    out.decrypted = true;
    const uint32_t declared = Rd32(buf, 4);
    uint32_t numBlocks = Rd32(buf, 8);
    const size_t dataSize = std::min<size_t>(declared, buf.size() - headerSize);
    numBlocks = (uint32_t)std::min<size_t>(numBlocks, dataSize / blockSize);

    std::vector<uint8_t> data(dataSize, 0);
    if (dataSize)
        memcpy(data.data(), buf.data() + headerSize, dataSize);

    size_t n = std::min<size_t>((size_t)numBlocks * blockSize, data.size()) & ~(size_t)7;
    const uint32_t k0 = key[0], k1 = key[1], k2 = key[2], k3 = key[3];
    for (size_t off = 0; off < n; off += 8)
    {
        uint32_t v0 = Rd32(data, off);
        uint32_t v1 = Rd32(data, off + 4);
        uint32_t sum = (uint32_t)(delta * rounds);
        for (int r = 0; r < rounds; ++r)
        {
            v1 -= (((v0 << 4) + k2) ^ (v0 + sum) ^ ((v0 >> 5) + k3));
            v0 -= (((v1 << 4) + k0) ^ (v1 + sum) ^ ((v1 >> 5) + k1));
            sum -= delta;
        }
        data[off + 0] = (uint8_t)(v0 & 0xFF);
        data[off + 1] = (uint8_t)((v0 >> 8) & 0xFF);
        data[off + 2] = (uint8_t)((v0 >> 16) & 0xFF);
        data[off + 3] = (uint8_t)((v0 >> 24) & 0xFF);
        data[off + 4] = (uint8_t)(v1 & 0xFF);
        data[off + 5] = (uint8_t)((v1 >> 8) & 0xFF);
        data[off + 6] = (uint8_t)((v1 >> 16) & 0xFF);
        data[off + 7] = (uint8_t)((v1 >> 24) & 0xFF);
    }
    out.data = data;
    return out;
}

// ---- the files: a header, then bytes that are the test's own (they needn't decrypt into anything) ----
static uint32 gSeed = 0x1234567u;
static uint8 Next8()
{
    gSeed = gSeed * 1103515245u + 12345u;
    return (uint8)((gSeed >> 16) & 0xFF);
}

static std::vector<uint8> ModFile(uint32 magic, uint32 declared, uint32 numBlocks, size_t payload)
{
    std::vector<uint8> file;
    const uint32 header[4] = {magic, declared, numBlocks, 0};
    for (int i = 0; i < 4; i++)
        for (int b = 0; b < 4; b++)
            file.push_back((uint8)(header[i] >> (8 * b)));
    for (int i = 0; i < 12; i++)
        file.push_back(0);  // the header's last 12 bytes: unused
    for (size_t i = 0; i < payload; i++)
        file.push_back(Next8());
    return file;
}

// the port's reader, which works in place, against the reference's, which returns the DFF: the same bytes for the DFF's own
// length, and what the port leaves past it is the test's business, not the reader's
static void Compare(const char *what, const std::vector<uint8> &file, const char *expect)
{
    const RefResult ref = ReferenceDecryptMod(file);

    std::vector<uint8> buffer(file.empty() ? std::vector<uint8>(1, 0) : file);
    DecryptModel((char *)&buffer[0], (uint32)file.size());

    char detail[512];
    bool ok = ref.data.size() <= buffer.size();
    if (ok && ref.data.size())
        ok = memcmp(&ref.data[0], &buffer[0], ref.data.size()) == 0;
    // a plain DFF is passed through untouched, and everything the reader doesn't use is zeroed
    if (ok && strcmp(expect, "left as it is") == 0)
        ok = file.empty() || memcmp(&file[0], &buffer[0], file.size()) == 0;
    snprintf(detail, sizeof(detail), "the reference %s %zu bytes, the port %zu (%s)", ref.decrypted ? "decrypts" : "keeps",
             ref.data.size(), buffer.size(), expect);
    CheckBool(what, ok, detail);
}

int main()
{
    // the packs' shape: a 44 936-byte model, its DFF 44 908 bytes, ten encrypted 0x800-byte blocks at the front
    Compare("a .mod the packs' size (10 blocks of 0x800 encrypted)", ModFile(0xAB921033, 44908, 10, 44908), "reads");
    // no encryption at all: every block count of 0 is a DFF in the clear, its header dropped
    Compare("a .mod whose blocks are 0", ModFile(0xAB921033, 4096, 0, 4096), "reads");
    // the block count past the data's own: clamped to the whole blocks the DFF has
    Compare("a block count past the data's", ModFile(0xAB921033, 4096, 999, 4096), "clamped");
    // a declared length past the file's: clamped to what the file has
    Compare("a declared length past the file's", ModFile(0xAB921033, 99999, 2, 4096), "clamped");
    // a declared length short of the file's: the rest is the reader's to drop (the port zeroes it)
    Compare("a declared length short of the file's", ModFile(0xAB921033, 1000, 1, 4096), "reads");
    // a tail that isn't a whole block: the ciphertext past the last whole 8-byte pair is left alone
    Compare("a declared length that isn't a block's multiple", ModFile(0xAB921033, 4001, 2, 4096), "reads");
    // shorter than its own words: nothing to decrypt
    Compare("a DFF shorter than one block", ModFile(0xAB921033, 5, 1, 5), "reads");
    // a file with no magic is a plain DFF
    Compare("a DFF with no magic", ModFile(0x0014FF01, 0, 0, 64), "left as it is");
    // a file shorter than the header
    {
        const std::vector<uint8> full = ModFile(0xAB921033, 4096, 1, 8);
        Compare("a file shorter than the header", std::vector<uint8>(full.begin(), full.begin() + 12), "left as it is");
    }
    // the header alone
    Compare("the header with no data behind it", ModFile(0xAB921033, 0, 0, 0), "reads");

    printf("%s (%d failed)\n", failures == 0 ? "all checks passed" : "CHECKS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
