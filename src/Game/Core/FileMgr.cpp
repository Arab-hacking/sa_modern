#include "FileMgr.h"
#include <rwcore.h>
#include <direct.h>
#include <stdio.h>
#include <string.h>

// InitUserDirectories, the PC's own, which isn't on Android
#include "../win/osw.h"
#include "Directory.h"  // gCommonArchive
#include <stdlib.h>

// The ports' handles (#4849): the FILE pointer shifted right a bit. The original's callers test a handle for failure
// with `<= 0` (LoadDecisionMaker, text.cpp, fxLoad, the bank loader...) or for success with `> 0`, which holds for any
// pointer below 2 GB, where PC's heap is. On 32-bit Linux a FILE can be above it (one from a thread's malloc arena),
// so the bare pointer is a negative s_native and a file that opened is taken as missing: every decision maker came
// out empty, so the player's group never answered the leader getting into a car. A FILE is at least 4-byte aligned,
// so the shift loses nothing, and any pointer becomes a positive number (NULL stays 0)
#define FILE_HANDLE(fp) ((s_native)((u_native)(fp) >> 1))
#define HANDLE_FILE(id) ((FILE *)((u_native)(id) << 1))

// Android defines ms_dualLayer and ms_layerStart after the two names: the .bss has them after the names, which with the
// precompiled header means defined ahead of them (b71b60, b71b64)
uint32 CFileMgr::ms_layerStart;
int32 CFileMgr::ms_dualLayer;
char CFileMgr::ms_rootDirName[FILEMGR_DIR_NAME_SIZE];
char CFileMgr::ms_dirName[FILEMGR_DIR_NAME_SIZE];

// (fix) PC built these folder names with strcpy and strcat, which ran past the buffers into the names after them when the
// user's folder, or the game's with a folder name appended, was longer (FILEMGR_DIR_NAME_SIZE). Here every copy is
// bounded: a name that doesn't fit is cut, and the chdir to it fails as a missing folder's does
static void AppendDirName(char *pDest, const char *pName)
{
    strncat(pDest, pName, FILEMGR_DIR_NAME_SIZE - strlen(pDest) - 1);
}

static void CopyDirName(char *pDest, const char *pName)
{
    strncpy(pDest, pName, FILEMGR_DIR_NAME_SIZE - 1);
    pDest[FILEMGR_DIR_NAME_SIZE - 1] = '\0';
}

void CFileMgr::Initialise()
{
    if (!getcwd(ms_rootDirName, FILEMGR_DIR_NAME_SIZE))
        ms_rootDirName[0] = '\0';
    AppendDirName(ms_rootDirName, "\\");
}

void CFileMgr::ChangeDir(const char *pDirName)
{
    if (*pDirName == '\\')
    {
        CopyDirName(ms_dirName, ms_rootDirName);
        pDirName++;
    }

    if (*pDirName != '\0')
    {
        AppendDirName(ms_dirName, pDirName);
        if (pDirName[strlen(pDirName) - 1] != '\\')
            AppendDirName(ms_dirName, "\\");
    }

    chdir(ms_dirName);
}

void CFileMgr::SetDir(const char *pDirName)
{
    CopyDirName(ms_dirName, ms_rootDirName);
    if (*pDirName != '\0')
    {
        AppendDirName(ms_dirName, pDirName);
        if (pDirName[strlen(pDirName) - 1] != '\\')
            AppendDirName(ms_dirName, "\\");
    }

    chdir(ms_dirName);
}

// (fix) PC didn't say whether the chdir worked. When the user's folder is missing and can't be made (a documents folder
// that isn't there or can't be written; on the ports a user folder whose parent isn't writable, or $GTASA_USER_DIR on
// a drive that isn't mounted), the current folder stayed the one before, the game's own (#4427, roA), and the files
// its callers write by their bare names went there: gta_sa.set, stats.html, replay.rep and the gallery's photos were
// written into the game's data folder, and a cancelled user-tracks scan deleted that folder's sa-ufiles.dat and
// sa-utrax.dat. A read-only data folder (a Linux package, Flatpak, AppImage, Program Files without virtualization)
// failed them all. The writers now check this and write nothing; the folder is still current when it's true
bool CFileMgr::SetDirMyDocuments()
{
    CopyDirName(ms_dirName, InitUserDirectories());
    return chdir(ms_dirName) == 0;
}

int32 CFileMgr::LoadFile(const char *pFilename, uint8 *pBuffer, int32 bufferSize, const char *pReadString)
{
    FILE *fp = fopen(pFilename, pReadString);
    if (fp == NULL)
        return -1;

    int32 total = 0;
    int32 numRead;
    do
    {
        numRead = (int32)fread(&pBuffer[total], 1, FILEMGR_READ_CHUNK_SIZE, fp);
        if (numRead < 0)
            return -1;
        total += numRead;
    } while (numRead == FILEMGR_READ_CHUNK_SIZE);

    pBuffer[total] = 0;
    fclose(fp);
    return total;
}

s_native CFileMgr::OpenFile(const char *pFilename, const char *pReadString)
{
    return FILE_HANDLE(fopen(pFilename, pReadString));
}

// Not PC's: the data files of common.bpc, an archive in the game's folder (CBpcFolder), each unpacked whole when it's
// opened. A handle is made from the place in aCommonFiles, which no FILE has. Real names unknown
#define COMMON_ARCHIVE_NAME "common.bpc"  // real name unknown
#define COMMON_ARCHIVE_KEY "1cK1a5UF2tU8*G2lW#&%"  // real name unknown: the file is XORed with it, over and over
#define MAX_OPEN_COMMON_FILES 4  // real name unknown

struct CommonFile
{
    char *pText;  // NULL: not in use
    int32 posn;
    int32 size;
};
static CommonFile aCommonFiles[MAX_OPEN_COMMON_FILES];

static CommonFile *GetCommonFile(s_native id)
{
    for (int32 i = 0; i < MAX_OPEN_COMMON_FILES; i++)
    {
        if (id == FILE_HANDLE(&aCommonFiles[i]))
            return &aCommonFiles[i];
    }
    return NULL;
}

s_native CFileMgr::OpenCommonFile(const char *pFilename)
{
    static bool bLookedFor = false;
    if (!bLookedFor)
    {
        bLookedFor = true;
        gCommonArchive.OpenArchive(COMMON_ARCHIVE_NAME, COMMON_ARCHIVE_KEY);
    }

    const int32 file = gCommonArchive.FindFile(pFilename);
    if (file == -1)
        return 0;

    for (int32 i = 0; i < MAX_OPEN_COMMON_FILES; i++)
    {
        CommonFile &common = aCommonFiles[i];
        if (common.pText)
            continue;
        common.posn = 0;
        common.size = (int32)gCommonArchive.GetFileSize(file);
        common.pText = (char *)malloc(common.size + 1);
        if (common.pText == NULL)
            return 0;
        if (!gCommonArchive.ReadFile(file, common.pText))
        {
            fprintf(stderr, "bpc: can't read %s of " COMMON_ARCHIVE_NAME "\n", pFilename);
            free(common.pText);
            common.pText = NULL;
            return 0;
        }
        if (common.size >= 3 && !memcmp(common.pText, "\xef\xbb\xbf", 3))
            common.posn = 3;  // UTF-8's byte order mark, which some of them start with
        return FILE_HANDLE(&common);
    }
    return 0;
}

// a line without its end; what's past the buffer is dropped, not read as another line
static bool ReadCommonLine(CommonFile &common, char *pLine, int32 maxLen)
{
    if (common.posn >= common.size)
        return false;

    int32 len = 0;
    while (common.posn < common.size)
    {
        const char c = common.pText[common.posn++];
        if (c == '\n')
            break;
        if (c != '\r' && len < maxLen - 1)
            pLine[len++] = c == '\0' ? ' ' : c;
    }
    pLine[len] = '\0';
    return true;
}

s_native CFileMgr::OpenFileForWriting(const char *pFilename)
{
    return OpenFile(pFilename, "wb");
}

s_native CFileMgr::OpenFileForAppending(const char *pFilename)
{
    return OpenFile(pFilename, "a");
}

int32 CFileMgr::Read(s_native id, char *pData, int32 size)
{
    return (int32)fread(pData, 1, size, HANDLE_FILE(id));
}

int32 CFileMgr::Write(s_native id, char *pData, int32 size)
{
    return (int32)fwrite(pData, 1, size, HANDLE_FILE(id));
}

bool CFileMgr::Seek(s_native id, int32 offset, int32 origin)
{
    return fseek(HANDLE_FILE(id), offset, origin);
}

bool CFileMgr::ReadLine(s_native id, char *pLine, int32 maxLen)
{
    CommonFile *pCommon = GetCommonFile(id);
    if (pCommon)
        return ReadCommonLine(*pCommon, pLine, maxLen);

    return fgets(pLine, maxLen, HANDLE_FILE(id));
}

int32 CFileMgr::CloseFile(s_native id)
{
    CommonFile *pCommon = GetCommonFile(id);
    if (pCommon)
    {
        free(pCommon->pText);
        pCommon->pText = NULL;
        return 0;
    }

    return fclose(HANDLE_FILE(id));
}

int32 CFileMgr::GetTotalSize(s_native id)
{
    int32 pos = RwOsGetFileInterface()->rwftell(HANDLE_FILE(id));
    RwOsGetFileInterface()->rwfseek(HANDLE_FILE(id), 0, SEEK_END);
    int32 size = RwOsGetFileInterface()->rwftell(HANDLE_FILE(id));
    RwOsGetFileInterface()->rwfseek(HANDLE_FILE(id), pos, SEEK_SET);
    return size;
}

int32 CFileMgr::Tell(s_native id)
{
    return RwOsGetFileInterface()->rwftell(HANDLE_FILE(id));
}

int CFileMgr::GetErrorReadWrite(s_native FileHandle)
{
    return ferror(HANDLE_FILE(FileHandle));
}

int32 CFileMgr::GetCdError()
{
    return 0;
}

const char *CFileMgr::GetCdErrorString(int32 err)
{
    return NULL;
}

bool CFileMgr::GetCdFile(const char *pFilename, uint32 &posn, uint32 &size)
{
    return false;
}

int32 CFileMgr::ReadCd(uint32 sector, char *pData, uint32 size)
{
    return 0;
}

bool CFileMgr::SyncCd()
{
    return false;
}
