// The CD stream's reads of no sectors: a file the game's IDEs name and no image has is asked for with a size of 0. Such
// reads, however many in a row, must not lose a later read of the channels, which CdStreamSync then waited on for good
// (the hang on a new game or a load), nor give it another read's data. The readers as they are (cdstream_linux.cpp), on
// an image made here whose every sector holds its number
#include "Game/Core/Directory.h"
#include "IOP/cdstream/CdStream.h"
#include "../platform/platform.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SECTORS 512
#define CHANNELS 5
#define MOST 8  // sectors a read

static int failures;

#define CHECK(condition, ...) \
    do { \
        if (!(condition)) { \
            failures++; \
            printf("FAIL: "); \
            printf(__VA_ARGS__); \
            printf("\n"); \
        } \
    } while (0)

// mesh/'s archives, which this test hasn't
CBpcFolder gMeshArchives;
bool CBpcFolder::ReadSectors(void *, uint32, uint32) const { return false; }

// the platform's parts the reader uses
bool portRateTrace;
unsigned long long portRateCdWait, portRateCdBytes;
unsigned portRateCdReads;
unsigned long long PortNanoseconds() { return 0; }
void PortWaitNote(const char *, const void *) {}

static char folder[] = "/tmp/cdstream-test-XXXXXX";

static void RemoveFolder()
{
    unlink("MODELS/GTA3.IMG");
    rmdir("MODELS");
    if (chdir("/") == 0)
        rmdir(folder);
}

static const char *volatile waiting = "";

static void Hung(int)
{
    ssize_t written = write(1, "FAIL: a read never ended: ", 26);
    written += write(1, waiting, strlen(waiting));
    written += write(1, "\n", 1);
    RemoveFolder();
    _exit(written > 0 ? 1 : 2);
}

static int Sync(int channel)
{
    waiting = "CdStreamSync";
    int error = CdStreamSync(channel);
    waiting = "";
    return error;
}

static void WaitForIdle(int channel)
{
    waiting = "CdStreamGetStatus";
    while (CdStreamGetStatus(channel) != 0)
        ;
    waiting = "";
}

static unsigned buffers[CHANNELS][MOST * CDSTREAM_SECTOR_SIZE / 4];

static void CheckRead(int channel, unsigned sector, unsigned count, int round)
{
    for (unsigned i = 0; i < count; i++)
        if (buffers[channel][i * CDSTREAM_SECTOR_SIZE / 4] != sector + i) {
            CHECK(false, "round %d: channel %d has sector %u's data for %u's", round, channel,
                  buffers[channel][i * CDSTREAM_SECTOR_SIZE / 4], sector + i);
            return;
        }
}

int main()
{
    if (!mkdtemp(folder) || chdir(folder) != 0 || mkdir("MODELS", 0755) != 0)
        return 2;
    FILE *image = fopen("MODELS/GTA3.IMG", "wb");
    static unsigned sector[CDSTREAM_SECTOR_SIZE / 4];
    for (unsigned i = 0; i < SECTORS; i++) {
        for (unsigned j = 0; j < CDSTREAM_SECTOR_SIZE / 4; j++)
            sector[j] = i;
        fwrite(sector, sizeof(sector), 1, image);
    }
    fclose(image);

    signal(SIGALRM, Hung);
    alarm(10);

    CdStreamInit(CHANNELS);
    int handle = CdStreamOpen("MODELS\\GTA3.IMG", true);
    CHECK(handle >= 0, "the image doesn't open");

    unsigned next = 1;
    for (int round = 0; round < 20000 && failures < 5; round++) {
        // as CStreaming does on its two channels for models with no file: the last read's result, then the next read
        int empty = round % 23;
        for (int i = 0; i < empty; i++) {
            int channel = i & 1;
            Sync(channel);
            WaitForIdle(channel);
            CHECK(CdStreamRead(channel, buffers[channel], handle, 0) == 1, "round %d: a read of nothing is refused",
                  round);
        }
        // then a read on each of some channels, the audio's (the last) among them
        static const int channels[3] = {CHANNELS - 1, 0, 1};
        unsigned start[3], count[3];
        for (int i = 0; i < 3; i++) {
            next = next * 1103515245 + 12345;
            count[i] = 1 + (next >> 16) % MOST;
            start[i] = (next >> 8) % (SECTORS - MOST);
            WaitForIdle(channels[i]);
            CHECK(CdStreamRead(channels[i], buffers[channels[i]], handle | start[i], count[i]) == 1,
                  "round %d: channel %d is idle and refuses a read", round, channels[i]);
        }
        for (int i = 0; i < 3; i++) {
            if (round & 1)
                CdStreamWait(channels[i], 5);
            CHECK(Sync(channels[i]) == 0, "round %d: channel %d has an error", round, channels[i]);
            CheckRead(channels[i], start[i], count[i], round);
        }
    }

    // a file that isn't there still ends, with its error
    CdStreamRead(0, buffers[0], 100u << CDSTREAM_IMAGE_SHIFT, 1);
    CHECK(Sync(0) == CDSTREAM_STATUS_READ_ERROR, "a read of no image has no error");

    CdStreamRemoveImages();
    CdStreamShutdown();
    RemoveFolder();
    if (failures == 0)
        printf("cdstream: ok\n");
    return failures != 0;
}
