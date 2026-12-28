#pragma once

#include "dma.h"

#define DIRECTORY_NAME_SIZE 24  // real name unknown: an image directory entry's name, its terminator included

class CDirectory
{
public:
    struct DirectoryInfo
    {
        uint32 posn;
        uint16 size;
        uint16 realSize;
        char name[DIRECTORY_NAME_SIZE];
    };
private:
    CDirectory::DirectoryInfo *m_pDirInfo;
    int32 m_size;
    int32 m_number;
    bool m_bOwnBuffer;
public:
    CDirectory();
    CDirectory(int32);
    ~CDirectory();
    void Init(int32 size, void *pBuffer);
    void AddItem(const CDirectory::DirectoryInfo &dirInfo);
    void ReadDirFile(const char *pFilename);
    bool WriteDirFile(const char *pFilename);
    bool FindItem(const char *pFilename, uint32 &posn, uint32 &size);
    bool FindItem(uint32 key, uint32 &posn, uint32 &size);
    CDirectory::DirectoryInfo *FindItem(const char *pFilename);
    void Empty() { m_number = 0; }
    bool IsEmpty() { return m_number == 0; }
};

// The BPC archives of a folder of the game's root (mesh/'s models and collisions, textures/' textures), read as one.
// Not PC's: a .bpc is a ZIP file, whose files are stored or deflated. Each file is known by its name without folders,
// case or extension, and the first archive that has a name gives it (ListArchive and Open have the archives' order).
//
// The files also have places in a stream image that doesn't exist on the disk: file after file, each unpacked and
// starting a CdStream sector. So the streaming reads mesh/ as it reads gta3.img, in sectors, and the CD stream's
// readers ask ReadSectors for them (CdStream.h's MESH_IMAGE_NAME).
//
// After Open nothing changes but the archives' file positions, which are under a lock, so any thread may read
class CBpcFolder
{
public:
    // Lists the files called *pFileExt in the folder's archives called *pArchiveExt (both in lower case, with their
    // dots), and those called *pOtherExt if it isn't NULL, whose names keep that extension. False if there's none. A
    // second call does nothing
    bool Open(const char *pFolder, const char *pArchiveExt, const char *pFileExt, const char *pOtherExt = NULL);
    // Before Open: the next archive of the list that says their order (common.bpc's data/config.dat, for mesh/). Those
    // listed come first, in that order; one left out isn't opened. An archive the list doesn't name comes after them
    void ListArchive(const char *pArchive, bool bLeftOut);
    // Lists every file of one archive in the game's root, by its whole path there: any case, either slash. *pKey is
    // what the archive is XORed with (NULL for a plain one). False if it isn't there or can't be read
    bool OpenArchive(const char *pArchive, const char *pKey);
    bool IsOpen() const { return m_pContents != NULL; }
    int32 GetNumFiles() const;
    int32 FindFile(const char *pName) const;  // -1 if no archive has it
    // lower case, no extension (Open's pOtherExt: with it; OpenArchive's: the whole path)
    const char *GetFileName(int32 file) const;
    uint32 GetFileSize(int32 file) const;  // in bytes, unpacked
    uint32 GetFileSector(int32 file) const;
    uint32 GetFileNumSectors(int32 file) const;
    // Unpacks a file into GetFileSize bytes. False if it can't be read or is damaged (said once a file on stderr)
    bool ReadFile(int32 file, void *pBuffer) const;
    // The archives' other files of a name, after the first FindFile gives: a texture kept as several kinds (.astc, a
    // .dxt, plain pixels) in archives of its own has a file per kind, and the reader takes the first it can use
    // (CTxdStore::FindArchiveTexture). *pName is what FindFile is given; 0 if there's no other
    int32 GetNumOtherFiles(const char *pName) const;
    const char *GetOtherFileName(const char *pName, int32 other) const;
    uint32 GetOtherFileSize(const char *pName, int32 other) const;
    bool ReadOtherFile(const char *pName, int32 other, void *pBuffer) const;
    // The image's sectors. False only for a read error: a damaged file reads as zeros, which its loader then refuses,
    // so one bad file doesn't end the game as an unreadable image does
    bool ReadSectors(void *pBuffer, uint32 sector, uint32 numSectors) const;
private:
    struct Contents;
    struct ArchiveList;
    bool SetContents(Contents *pContents, bool bFound);
    Contents *m_pContents;  // NULL for a static one before Open
    // a name's other files' places in Contents' list of them, or -1 (the accessors above)
    int32 FindOtherFileIndex(const char *pName, int32 other) const;
    ArchiveList *m_pList;  // ListArchive's, NULL without
};

extern CBpcFolder gMeshArchives;  // mesh/*.bpc's .mod models and .cls collisions (CStreaming::InitImageList)
extern CBpcFolder gTextureArchives;  // textures/*.bpc's .btx textures (CTxdStore::Initialise)
extern CBpcFolder gTexturePreviews;  // their small copies, textures/*.bpc.tmb's
extern CBpcFolder gCommonArchive;  // common.bpc's data files (CFileMgr::OpenCommonFile)
