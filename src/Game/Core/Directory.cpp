#include <windows.h>  // CBpcFolder's files and lock
#include "Directory.h"
#include "FileMgr.h"
#include "KeyGen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "../IOP/cdstream/CdStream.h"  // CDSTREAM_SECTOR_SIZE

#if defined(PLATFORM_MACOS)
typedef unsigned char Byte;  // zconf.h leaves it out there (port/macos/zlib-byte.h)
#endif
#include "../../../thirdparty/zlib-1.1.3/zlib.h"

CDirectory::CDirectory()
{
    m_number = 0;
    m_size = 0;
    m_pDirInfo = NULL;
}

CDirectory::CDirectory(int32 size)
{
    m_size = size;
    m_number = 0;
    m_pDirInfo = new DirectoryInfo[size];
    m_bOwnBuffer = true;
}

CDirectory::~CDirectory()
{
    if (m_pDirInfo && m_bOwnBuffer)
        delete[] m_pDirInfo;
}

void CDirectory::Init(int32 size, void *pBuffer)
{
    m_number = 0;
    m_size = size;
    m_pDirInfo = (DirectoryInfo *)pBuffer;
    m_bOwnBuffer = false;
}

void CDirectory::AddItem(const CDirectory::DirectoryInfo &dirInfo)
{
    if (m_number < m_size)
        m_pDirInfo[m_number++] = dirInfo;
    else
        printf("Too many objects without modelinfo structures\n");
}

// A .dir/.img directory: a 4-byte tag, the entry count, then the entries
void CDirectory::ReadDirFile(const char *pFilename)
{
    s_native fid;
    DirectoryInfo info;

    fid = CFileMgr::OpenFile(pFilename, "rb");

    char tag[5] = "";  // #4452: the 4-byte tag and a terminator
    int32 numEntries;
    CFileMgr::Read(fid, tag, 4);
    CFileMgr::Read(fid, (char *)&numEntries, sizeof(numEntries));
    while (numEntries--)
    {
        CFileMgr::Read(fid, (char *)&info, sizeof(info));
        AddItem(info);
    }
    CFileMgr::CloseFile(fid);
}

bool CDirectory::WriteDirFile(const char *pFilename)
{
    s_native fid;
    int32 size;

    fid = CFileMgr::OpenFileForWriting(pFilename);
    size = CFileMgr::Write(fid, (char *)m_pDirInfo, sizeof(DirectoryInfo) * m_number);
    CFileMgr::CloseFile(fid);
    if (size == sizeof(DirectoryInfo) * m_number)
        return true;
    return false;
}

CDirectory::DirectoryInfo *CDirectory::FindItem(const char *pFilename)
{
    int32 i;
    for (i = 0; i < m_number; i++)
    {
        if (!_stricmp(m_pDirInfo[i].name, pFilename))
            return &m_pDirInfo[i];
    }
    return NULL;
}

bool CDirectory::FindItem(const char *pFilename, uint32 &posn, uint32 &size)
{
    DirectoryInfo *pDirInfo = FindItem(pFilename);
    if (pDirInfo)
    {
        size = pDirInfo->size;
        posn = pDirInfo->posn;
        return true;
    }
    return false;
}

bool CDirectory::FindItem(uint32 key, uint32 &posn, uint32 &size)
{
    int32 i;
    for (i = 0; i < m_number; i++)
    {
        uint32 key2 = CKeyGen::GetUppercaseKey(m_pDirInfo[i].name);
        if (key == key2)
        {
            size = m_pDirInfo[i].size;
            posn = m_pDirInfo[i].posn;
            return true;
        }
    }
    return false;
}

// CBpcFolder (Directory.h). Not PC's code from here on

CBpcFolder gMeshArchives;
CBpcFolder gTextureArchives;
CBpcFolder gTexturePreviews;
CBpcFolder gCommonArchive;

namespace
{
// the ZIP records read: their signatures, fixed sizes and the fields' places in them
const uint32 ZIP_LOCAL_HEADER = 0x04034b50;
const uint32 ZIP_DIRECTORY_ENTRY = 0x02014b50;
const uint32 ZIP_DIRECTORY_END = 0x06054b50;
const uint32 ZIP_LOCAL_HEADER_SIZE = 30;
const uint32 ZIP_DIRECTORY_ENTRY_SIZE = 46;
const uint32 ZIP_DIRECTORY_END_SIZE = 22;
const uint32 ZIP_MAX_COMMENT = 0xffff;
const uint32 ZIP_ENCRYPTED = 1;  // an entry's flag
enum
{
    ZIP_STORED = 0,
    ZIP_DEFLATED = 8
};

// a bigger file isn't a game file: a damaged directory's size mustn't be allocated
const uint32 BPC_MAX_FILE_SIZE = 128 * 1024 * 1024;

// zlib 1.1.3's inflate takes a window of 32 KB, its code tables (1440 entries of 8 bytes, 16 on some builds) and its state
const uint32 INFLATE_ARENA_SIZE = 80 * 1024;

uint32 Get16(const uint8 *p)
{
    return p[0] | p[1] << 8;
}

uint32 Get32(const uint8 *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32)p[3] << 24;
}

std::string LowerCase(std::string text)
{
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] >= 'A' && text[i] <= 'Z')
            text[i] += 'a' - 'A';
    return text;
}

bool EndsWith(const std::string &text, const std::string &end)
{
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

// The archives' order, which decides whose file a name gives. The game these archives come from lists them in its
// common.bpc (data/config.dat and texdb.dat). mesh/'s come in that order (CBpcFolder::ListArchive), but mesh/ and
// textures/ can be here without that file, and texdb.dat isn't read, so an order like it is made here: the fixes, the
// events, the archives it adds with time, then the base ones, the oldest last. The winter cars' textures, which it
// doesn't list, only count for a name no other archive has. By name within each
int32 ArchiveRank(const std::string &name)
{
    static const char *const starts[] = {"bugfix", "hotfix", "revert", "event"};
    static const char *const base[] = {"br_common",   "br_map_02",     "br_map_01", "br_event_ny",
                                       "br_skins_01", "br_legacy_smp", "br_map_00", "br_tex_cars_winter"};
    const int32 numStarts = sizeof(starts) / sizeof(starts[0]);

    const std::string stem = name.substr(0, name.find('.'));
    for (int32 i = 0; i < (int32)(sizeof(base) / sizeof(base[0])); i++)
        if (stem == base[i])
            return numStarts + 1 + i;
    for (int32 i = 0; i < numStarts; i++)
        if (name.compare(0, strlen(starts[i]), starts[i]) == 0 || name.find("_" + std::string(starts[i])) != std::string::npos)
            return i;
    return numStarts;
}

struct ArchiveBefore
{
    bool operator()(const std::string &a, const std::string &b) const
    {
        int32 rankA = ArchiveRank(a), rankB = ArchiveRank(b);
        return rankA != rankB ? rankA < rankB : a < b;
    }
};

// the places in the list, by name in lower case
typedef std::map<std::string, int32> ArchivePlaces;

struct ListedArchiveBefore
{
    const ArchivePlaces *pPlaces;
    bool operator()(const std::string &a, const std::string &b) const
    {
        ArchivePlaces::const_iterator itA = pPlaces->find(a), itB = pPlaces->find(b);
        if (itA == pPlaces->end() && itB == pPlaces->end())
            return ArchiveBefore()(a, b);
        if (itA == pPlaces->end() || itB == pPlaces->end())
            return itB == pPlaces->end();
        return itA->second < itB->second;
    }
};

struct BpcArchive
{
    std::string name;
    HANDLE hFile;
    const char *pKey;  // what the whole file is XORed with, by each byte's place in it, or NULL
};

struct BpcFile
{
    std::string name;
    int32 archive;
    uint32 method;
    uint32 headerPosn;
    uint32 packedSize;
    uint32 size;
    uint32 crc;
    uint32 sector;
    mutable bool bReported;
};

// inflate's memory: one block taken for a whole stream, with a free list in it, because zlib 1.1.3 frees its decode
// tables at each block's end and a stream of any length has many blocks: without the list the 80 KB are gone in a few
// blocks, and every larger entry reads as damaged. zlib 1.1.3 can free the same block twice when its input is damaged
// (CVE-2002-0059): the block then stands in the list twice and may be given out twice to one stream, which only garbles
// that stream - the entry's CRC says so - and can't reach the heap outside the block; the search is bounded anyway
struct InflateArena
{
    double memory[INFLATE_ARENA_SIZE / sizeof(double)];
    uint32 used;
    uint32 freeHead;  // offset in memory of the free list's first block, 0 for none
};

// a block's header, in its first 16 bytes: its size (with the header) and the next free one's offset
static uint32 *ArenaHeader(InflateArena *pArena, uint32 offset)
{
    return (uint32 *)((char *)pArena->memory + offset);
}

voidpf ArenaAlloc(voidpf pOpaque, uInt items, uInt size)
{
    InflateArena *pArena = (InflateArena *)pOpaque;
    const uint32 bytes = ((items * size + 15) & ~15u) + 16;
    uint32 offset = pArena->freeHead;
    uint32 previous = 0;
    uint32 steps = 0;

    while (offset && steps++ <= INFLATE_ARENA_SIZE / 16)
    {
        uint32 *pHeader = ArenaHeader(pArena, offset);
        if (pHeader[0] >= bytes)
        {
            if (previous)
                ArenaHeader(pArena, previous)[1] = pHeader[1];
            else
                pArena->freeHead = pHeader[1];
            return (voidpf)(pHeader + 4);
        }
        previous = offset;
        offset = pHeader[1];
    }

    if (bytes > sizeof(pArena->memory) - pArena->used)
        return Z_NULL;
    uint32 *pHeader = ArenaHeader(pArena, pArena->used);
    pHeader[0] = bytes;
    pHeader[1] = 0;
    pArena->used += bytes;
    return (voidpf)(pHeader + 4);
}

void ArenaFree(voidpf pOpaque, voidpf pBlock)
{
    if (pBlock == NULL)
        return;

    InflateArena *pArena = (InflateArena *)pOpaque;
    char *pBase = (char *)pArena->memory;
    char *pChar = (char *)pBlock - 16;

    if (pChar < pBase || pChar >= pBase + sizeof(pArena->memory))
        return;

    uint32 *pHeader = (uint32 *)pChar;
    pHeader[1] = pArena->freeHead;
    pArena->freeHead = (uint32)(pChar - pBase);
}

// A raw deflate stream (a ZIP's has no zlib header) that must give exactly `size` bytes
bool Inflate(uint8 *pPacked, uint32 packedSize, uint8 *pOut, uint32 size)
{
    InflateArena *pArena = (InflateArena *)malloc(sizeof(InflateArena));
    if (pArena == NULL)
        return false;
    pArena->used = 0;
    pArena->freeHead = 0;
    z_stream stream;
    memset(&stream, 0, sizeof(stream));
    stream.zalloc = ArenaAlloc;
    stream.zfree = ArenaFree;
    stream.opaque = (voidpf)pArena;
    stream.next_in = pPacked;
    stream.avail_in = packedSize;
    stream.next_out = pOut;
    stream.avail_out = size;
    bool bOk = false;
    if (inflateInit2(&stream, -MAX_WBITS) == Z_OK)
    {
        // without a header zlib 1.1.3 may want a byte after the stream's end to see the end: `pPacked` has one more
        stream.avail_in++;
        int result = inflate(&stream, Z_FINISH);
        bOk = result == Z_STREAM_END && stream.total_out == size;
        inflateEnd(&stream);
    }
    free(pArena);
    return bOk;
}

// The bytes at a 32-bit place of an archive (a ZIP without ZIP64's records is under 4 GB). The caller holds the lock
bool ReadAt(const BpcArchive &archive, uint32 posn, void *pBuffer, uint32 size)
{
    LONG high = 0;
    DWORD got = 0;
    SetFilePointer(archive.hFile, (LONG)posn, &high, FILE_BEGIN);
    if (!::ReadFile(archive.hFile, pBuffer, size, &got, NULL) || got != size)
        return false;
    if (archive.pKey)
    {
        const uint32 keySize = (uint32)strlen(archive.pKey);
        for (uint32 i = 0, k = posn % keySize; i < size; i++)
        {
            ((uint8 *)pBuffer)[i] ^= (uint8)archive.pKey[k];
            if (++k == keySize)
                k = 0;
        }
    }
    return true;
}

// a path in an archive as FindFile looks for it
std::string PathInArchive(const std::string &path)
{
    std::string text = LowerCase(path);
    std::replace(text.begin(), text.end(), '\\', '/');
    return text;
}

struct FileSectorBefore
{
    bool operator()(uint32 sector, const BpcFile &file) const { return sector < file.sector; }
};
}

struct CBpcFolder::Contents
{
    std::string folder;
    std::vector<BpcArchive> archives;
    std::vector<BpcFile> files;  // by sector
    std::map<std::string, int32> names;
    // the files of a name from the archives after the first that has it (a texture's other kinds), and by name
    std::vector<BpcFile> otherFiles;
    std::map<std::string, std::vector<int32> > otherByName;
    uint32 numSectors;
    bool bPaths;  // the files are known by their whole paths, not by their names (OpenArchive)
    CRITICAL_SECTION lock;  // the archives' file positions

    enum Result
    {
        READ_OK,
        READ_DAMAGED,
        READ_ERROR
    };

    bool Open(const std::vector<std::string> &archiveNames, const char *pFileExt, const char *pOtherExt,
              const char *pKey);
    bool AddArchive(const std::string &name, const std::string &fileExt, const char *pOtherExt, const char *pKey);
    Result Read(const BpcFile &file, void *pBuffer);
};

// False if the archives have no such file
bool CBpcFolder::Contents::Open(const std::vector<std::string> &archiveNames, const char *pFileExt,
                                const char *pOtherExt, const char *pKey)
{
    numSectors = 0;
    InitializeCriticalSection(&lock);
    for (size_t i = 0; i < archiveNames.size(); i++)
        AddArchive(archiveNames[i], pFileExt, pOtherExt, pKey);
    if (files.empty())
    {
        for (size_t i = 0; i < archives.size(); i++)
            CloseHandle(archives[i].hFile);
        DeleteCriticalSection(&lock);
        return false;
    }
    if (bPaths)
        printf("bpc: %d files in %s\n", (int32)files.size(), archives[0].name.c_str());
    else
    {
        int32 numOther = 0;
        for (size_t i = 0; pOtherExt && i < files.size(); i++)
            if (EndsWith(files[i].name, pOtherExt))
                numOther++;
        printf("bpc: %d %s files", (int32)files.size() - numOther, pFileExt);
        if (pOtherExt)
            printf(" and %d %s files", numOther, pOtherExt);
        printf(" in %d archives of %s\n", (int32)archives.size(), folder.c_str());
    }
    return true;
}

// An archive's directory: its end record is in the file's last 64 KB (a comment may follow it)
bool CBpcFolder::Contents::AddArchive(const std::string &name, const std::string &fileExt, const char *pOtherExt,
                                      const char *pKey)
{
    BpcArchive archive;
    archive.name = name;
    archive.pKey = NULL;
    archive.hFile = CreateFileA((folder + "\\" + name).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (archive.hFile == INVALID_HANDLE_VALUE)
    {
        fprintf(stderr, "bpc: can't open %s\\%s\n", folder.c_str(), name.c_str());
        return false;
    }

    // a plain ZIP does too where a XORed one is expected
    uint8 start[4];
    if (pKey && ReadAt(archive, 0, start, sizeof(start)) && Get32(start) != ZIP_LOCAL_HEADER)
        archive.pKey = pKey;

    std::vector<uint8> directory;
    uint32 numEntries = 0;
    const uint32 archiveSize = ::GetFileSize(archive.hFile, NULL);
    const uint32 tailSize = MIN(archiveSize, ZIP_DIRECTORY_END_SIZE + ZIP_MAX_COMMENT);
    std::vector<uint8> tail(tailSize + 1);
    if (archiveSize >= ZIP_DIRECTORY_END_SIZE && ReadAt(archive, archiveSize - tailSize, &tail[0], tailSize))
    {
        for (int32 i = (int32)(tailSize - ZIP_DIRECTORY_END_SIZE); i >= 0; i--)
        {
            const uint8 *pEnd = &tail[i];
            if (Get32(pEnd) != ZIP_DIRECTORY_END)
                continue;
            const uint32 size = Get32(pEnd + 12), posn = Get32(pEnd + 16);
            if (size > archiveSize || posn > archiveSize - size)
                continue;
            directory.resize(size + 1);
            if (ReadAt(archive, posn, &directory[0], size))
            {
                directory.resize(size);
                numEntries = Get16(pEnd + 10);
            }
            else
                directory.clear();
            break;
        }
    }
    if (directory.empty())
    {
        fprintf(stderr, "bpc: %s\\%s isn't a ZIP archive, is damaged or is empty\n", folder.c_str(), name.c_str());
        CloseHandle(archive.hFile);
        return false;
    }

    // the entry count is 16 bits: an archive with more has the rest of its entries too, so the directory's size ends it
    const size_t filesBefore = files.size();
    std::string firstPassedOver;
    uint32 posn = 0, listed = 0, skipped = 0;
    while (directory.size() - posn >= ZIP_DIRECTORY_ENTRY_SIZE && Get32(&directory[posn]) == ZIP_DIRECTORY_ENTRY)
    {
        const uint8 *pEntry = &directory[posn];
        const uint32 nameSize = Get16(pEntry + 28);
        const uint32 entrySize = ZIP_DIRECTORY_ENTRY_SIZE + nameSize + Get16(pEntry + 30) + Get16(pEntry + 32);
        if (entrySize > directory.size() - posn)
            break;
        posn += entrySize;
        listed++;

        std::string path = LowerCase(std::string((const char *)pEntry + ZIP_DIRECTORY_ENTRY_SIZE, nameSize));
        if (bPaths)
            path = PathInArchive(path);
        else
        {
            size_t slash = path.find_last_of("/\\");
            if (slash != std::string::npos)
                path.erase(0, slash + 1);
        }
        const bool bOther = pOtherExt && path.size() > strlen(pOtherExt) && EndsWith(path, pOtherExt);
        // Ours: an entry may name its file with the kind's extension or with none at all - a set whose entries are plain
        // names ("t_lnd_x") had every one of them passed over here, and the folder came out with no textures to find
        const bool bNoExtension = path.find('.') == std::string::npos;
        if (bPaths ? EndsWith(path, "/")
                   : !bOther && !bNoExtension && (path.size() <= fileExt.size() || !EndsWith(path, fileExt)))
        {
            if (firstPassedOver.empty())
                firstPassedOver = path;
            continue;  // a folder, or another kind of file
        }

        BpcFile file;
        file.name = bOther || bNoExtension ? path : path.substr(0, path.size() - fileExt.size());
        file.archive = (int32)archives.size();
        file.method = Get16(pEntry + 10);
        file.crc = Get32(pEntry + 16);
        file.packedSize = Get32(pEntry + 20);
        file.size = Get32(pEntry + 24);
        file.headerPosn = Get32(pEntry + 42);
        file.sector = numSectors;
        file.bReported = false;
        if ((Get16(pEntry + 8) & ZIP_ENCRYPTED) || (file.method != ZIP_STORED && file.method != ZIP_DEFLATED) ||
            (file.method == ZIP_STORED && file.packedSize != file.size) || file.size == 0 ||
            file.size > BPC_MAX_FILE_SIZE || file.packedSize > archiveSize)
        {
            skipped++;
            continue;
        }
        // The first archive that has a name is the one the streaming's images and the models are made of. The other
        // kinds of a name are kept aside: a texture's archives hold the same name as a .astc, a .dxt and plain pixels,
        // and the reader takes the first of them it can use (CTxdStore::FindArchiveTexture), as the map viewer's own
        // loader walks its own copies of a name until its graphics card takes one
        if (!names.insert(std::make_pair(file.name, (int32)files.size())).second)
        {
            otherByName[file.name].push_back((int32)otherFiles.size());
            otherFiles.push_back(file);
            continue;
        }
        numSectors += (file.size + CDSTREAM_SECTOR_SIZE - 1) / CDSTREAM_SECTOR_SIZE;
        files.push_back(file);
    }
    if (skipped != 0)
        fprintf(stderr, "bpc: %u of %s\\%s's files can't be read (encrypted, empty, or packed in an unknown way)\n",
                skipped, folder.c_str(), name.c_str());
    if ((listed & 0xffff) != numEntries)
        fprintf(stderr, "bpc: %s\\%s's directory is damaged: %u entries read of %u\n", folder.c_str(), name.c_str(),
                listed, numEntries);
    // an archive that gave nothing says so, with the first entry it passed over: its name tells which kind of file the
    // entries really carry
    if (files.size() == filesBefore)
        fprintf(stderr, "bpc: %s\\%s gave no files of kind %s (its entries look like \"%s\")\n", folder.c_str(),
                name.c_str(), fileExt.c_str(), firstPassedOver.empty() ? "?" : firstPassedOver.c_str());
    archives.push_back(archive);
    return true;
}

CBpcFolder::Contents::Result CBpcFolder::Contents::Read(const BpcFile &file, void *pBuffer)
{
    const BpcArchive &archive = archives[file.archive];
    uint8 *pPacked = file.method == ZIP_STORED ? (uint8 *)pBuffer : (uint8 *)malloc(file.packedSize + 1);
    if (pPacked == NULL)
        return READ_ERROR;

    // the data follows the file's own header, whose name and extra field needn't be the directory's
    uint8 header[ZIP_LOCAL_HEADER_SIZE];
    Result result = READ_ERROR;
    EnterCriticalSection(&lock);
    if (ReadAt(archive, file.headerPosn, header, sizeof(header)))
    {
        if (Get32(header) != ZIP_LOCAL_HEADER)
            result = READ_DAMAGED;
        else if (ReadAt(archive, file.headerPosn + sizeof(header) + Get16(header + 26) + Get16(header + 28), pPacked,
                        file.packedSize))
            result = READ_OK;
    }
    LeaveCriticalSection(&lock);

    if (file.method == ZIP_DEFLATED)
    {
        pPacked[file.packedSize] = 0;
        if (result == READ_OK && !Inflate(pPacked, file.packedSize, (uint8 *)pBuffer, file.size))
            result = READ_DAMAGED;
        free(pPacked);
    }
    if (result == READ_OK && (uint32)crc32(0, (const Bytef *)pBuffer, file.size) != file.crc)
        result = READ_DAMAGED;
    if (result != READ_OK && !file.bReported)
    {
        file.bReported = true;
        fprintf(stderr, "bpc: %s in %s\\%s %s\n", file.name.c_str(), folder.c_str(), archives[file.archive].name.c_str(),
                result == READ_DAMAGED ? "is damaged" : "can't be read");
    }
    return result;
}

struct CBpcFolder::ArchiveList
{
    ArchivePlaces places;
    ArchivePlaces leftOut;
};

void CBpcFolder::ListArchive(const char *pArchive, bool bLeftOut)
{
    if (m_pList == NULL)
        m_pList = new ArchiveList;
    ArchivePlaces &names = bLeftOut ? m_pList->leftOut : m_pList->places;
    names.insert(std::make_pair(LowerCase(pArchive), (int32)names.size()));  // named twice: the first counts
}

bool CBpcFolder::Open(const char *pFolder, const char *pArchiveExt, const char *pFileExt, const char *pOtherExt)
{
    if (m_pContents)
        return true;

    std::vector<std::string> names;
    WIN32_FIND_DATAA found;
    HANDLE hFind = FindFirstFileA((std::string(pFolder) + "\\*.*").c_str(), &found);
    if (hFind == INVALID_HANDLE_VALUE)
    {
        fprintf(stderr, "bpc: the folder %s isn't there, so it has no %s archives\n", pFolder, pArchiveExt);
        return false;
    }
    do
    {
        const std::string name = LowerCase(found.cFileName);
        if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && EndsWith(name, pArchiveExt))
        {
            if (m_pList && m_pList->leftOut.count(name) && !m_pList->places.count(name))
                printf("bpc: %s\\%s is left out (data/config.dat)\n", pFolder, name.c_str());
            else
                names.push_back(name);
        }
    } while (FindNextFileA(hFind, &found));
    FindClose(hFind);
    if (m_pList)
    {
        ListedArchiveBefore before;
        before.pPlaces = &m_pList->places;
        std::sort(names.begin(), names.end(), before);
        for (size_t i = 0; i < names.size(); i++)
            if (!m_pList->places.count(names[i]))
                printf("bpc: %s\\%s isn't in data/config.dat, and comes after those that are\n", pFolder,
                       names[i].c_str());
    }
    else
        std::sort(names.begin(), names.end(), ArchiveBefore());

    if (names.empty())
    {
        fprintf(stderr, "bpc: %s has no %s archives\n", pFolder, pArchiveExt);
        return false;
    }

    Contents *pContents = new Contents;
    pContents->folder = pFolder;
    pContents->bPaths = false;
    return SetContents(pContents, pContents->Open(names, pFileExt, pOtherExt, NULL));
}

// The game's root is the current folder whenever the game opens a data file by its path
bool CBpcFolder::OpenArchive(const char *pArchive, const char *pKey)
{
    if (m_pContents)
        return true;

    WIN32_FIND_DATAA found;
    HANDLE hFind = FindFirstFileA(pArchive, &found);
    if (hFind == INVALID_HANDLE_VALUE)
        return false;
    FindClose(hFind);

    Contents *pContents = new Contents;
    pContents->folder = ".";
    pContents->bPaths = true;
    return SetContents(pContents, pContents->Open(std::vector<std::string>(1, found.cFileName), "", NULL, pKey));
}

bool CBpcFolder::SetContents(Contents *pContents, bool bFound)
{
    if (bFound)
        m_pContents = pContents;
    else
        delete pContents;
    return bFound;
}

int32 CBpcFolder::GetNumFiles() const
{
    return m_pContents ? (int32)m_pContents->files.size() : 0;
}

int32 CBpcFolder::FindFile(const char *pName) const
{
    if (m_pContents == NULL)
        return -1;
    std::map<std::string, int32>::const_iterator it =
        m_pContents->names.find(m_pContents->bPaths ? PathInArchive(pName) : LowerCase(pName));
    return it != m_pContents->names.end() ? it->second : -1;
}

const char *CBpcFolder::GetFileName(int32 file) const
{
    return m_pContents->files[file].name.c_str();
}

uint32 CBpcFolder::GetFileSize(int32 file) const
{
    return m_pContents->files[file].size;
}

uint32 CBpcFolder::GetFileSector(int32 file) const
{
    return m_pContents->files[file].sector;
}

uint32 CBpcFolder::GetFileNumSectors(int32 file) const
{
    return (GetFileSize(file) + CDSTREAM_SECTOR_SIZE - 1) / CDSTREAM_SECTOR_SIZE;
}

bool CBpcFolder::ReadFile(int32 file, void *pBuffer) const
{
    return m_pContents->Read(m_pContents->files[file], pBuffer) == Contents::READ_OK;
}

// the other file's place in the folder's list of them, or -1: no folder, no name, or no other archive has it
int32 CBpcFolder::FindOtherFileIndex(const char *pName, int32 other) const
{
    if (m_pContents == NULL || pName == NULL || other < 0)
        return -1;

    std::map<std::string, std::vector<int32> >::const_iterator it =
        m_pContents->otherByName.find(m_pContents->bPaths ? PathInArchive(pName) : LowerCase(pName));
    if (it == m_pContents->otherByName.end() || other >= (int32)it->second.size())
        return -1;

    return it->second[other];
}

int32 CBpcFolder::GetNumOtherFiles(const char *pName) const
{
    if (m_pContents == NULL || pName == NULL)
        return 0;

    std::map<std::string, std::vector<int32> >::const_iterator it =
        m_pContents->otherByName.find(m_pContents->bPaths ? PathInArchive(pName) : LowerCase(pName));
    return it != m_pContents->otherByName.end() ? (int32)it->second.size() : 0;
}

const char *CBpcFolder::GetOtherFileName(const char *pName, int32 other) const
{
    const int32 index = FindOtherFileIndex(pName, other);
    return index == -1 ? "" : m_pContents->otherFiles[index].name.c_str();
}

uint32 CBpcFolder::GetOtherFileSize(const char *pName, int32 other) const
{
    const int32 index = FindOtherFileIndex(pName, other);
    return index == -1 ? 0 : m_pContents->otherFiles[index].size;
}

bool CBpcFolder::ReadOtherFile(const char *pName, int32 other, void *pBuffer) const
{
    const int32 index = FindOtherFileIndex(pName, other);
    return index != -1 && m_pContents->Read(m_pContents->otherFiles[index], pBuffer) == Contents::READ_OK;
}

// The streaming asks for whole files, one or several in a row, so each is unpacked straight into the buffer; a part of
// one goes through a copy
bool CBpcFolder::ReadSectors(void *pBuffer, uint32 sector, uint32 numSectors) const
{
    if (m_pContents == NULL || sector + numSectors > m_pContents->numSectors)
        return false;

    const std::vector<BpcFile> &files = m_pContents->files;
    uint8 *pOut = (uint8 *)pBuffer;
    const uint32 end = sector + numSectors;
    int32 i = (int32)(std::upper_bound(files.begin(), files.end(), sector, FileSectorBefore()) - files.begin()) - 1;
    for (; sector < end; i++)
    {
        const BpcFile &file = files[i];
        const uint32 fileSectors = GetFileNumSectors(i);
        const uint32 first = sector - file.sector;
        const uint32 count = MIN(end - sector, fileSectors - first);
        const uint32 bytes = count * CDSTREAM_SECTOR_SIZE;
        uint8 *pFile = count == fileSectors ? pOut : (uint8 *)malloc(fileSectors * CDSTREAM_SECTOR_SIZE);
        if (pFile == NULL)
            return false;
        const Contents::Result result = m_pContents->Read(file, pFile);
        if (result == Contents::READ_OK)
            memset(pFile + file.size, 0, fileSectors * CDSTREAM_SECTOR_SIZE - file.size);
        else
            memset(pFile, 0, fileSectors * CDSTREAM_SECTOR_SIZE);
        if (pFile != pOut)
        {
            memcpy(pOut, pFile + first * CDSTREAM_SECTOR_SIZE, bytes);
            free(pFile);
        }
        if (result == Contents::READ_ERROR)
            return false;
        pOut += bytes;
        sector += count;
    }
    return true;
}
