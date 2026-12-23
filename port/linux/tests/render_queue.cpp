// The render queue with a command larger than all of it (rq/RenderQueue.h's PrepareFor): rq/RenderQueue.cpp and
// rq/RQBuffer.cpp as they are, with the queue's own thread, and a backend that checks the bytes it gets. A model of
// 1067440 bytes of vertices was written over what's after the 1 MB queue. Run it with -DGTASA_PORT_SANITIZE=ON too.
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "RWMBR/SDK/rq/RQBackend.h"
#include "OSWrapper/OS_BASE/OS/OSSemaphore.h"
#include "OSWrapper/OS_BASE/OS/OSThread.h"

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);                                    \
            __atomic_add_fetch(&failures, 1, __ATOMIC_SEQ_CST);                                                        \
        }                                                                                                              \
    } while (0)

// ---- what the queue takes from the game and the glue ----

bool IsLowSpecDevice() { return false; }
extern "C" { int IsAndroidPaused; }
unsigned long long portRateQueueWait;
unsigned portRateQueueFlushes, portRateQueueFinishes;

OSMutex OS_MutexCreate(const char *)
{
    pthread_mutex_t *mutex = new pthread_mutex_t;
    pthread_mutex_init(mutex, NULL);
    return mutex;
}
void OS_MutexObtain(OSMutex mutex) { pthread_mutex_lock((pthread_mutex_t *)mutex); }
void OS_MutexRelease(OSMutex mutex) { pthread_mutex_unlock((pthread_mutex_t *)mutex); }

OSSemaphore OS_SemaphoreCreate()
{
    sem_t *semaphore = new sem_t;
    sem_init(semaphore, 0, 0);
    return semaphore;
}
void OS_SemaphorePost(OSSemaphore semaphore) { sem_post((sem_t *)semaphore); }
void OS_SemaphoreWait(OSSemaphore semaphore) { sem_wait((sem_t *)semaphore); }

static OSThreadFunction threadFunction;
static void *ThreadMain(void *data) { return (void *)(size_t)threadFunction(data); }
OSThreadHandle OS_ThreadLaunch(OSThreadFunction function, void *data, unsigned int, const char *, int, OSThreadPriority)
{
    pthread_t *thread = new pthread_t;
    threadFunction = function;
    pthread_create(thread, NULL, ThreadMain, data);
    return thread;
}
void OS_ThreadClose(OSThreadHandle thread) { delete (pthread_t *)thread; }
void OS_ThreadWait(OSThreadHandle thread) { pthread_join(*(pthread_t *)thread, NULL); }
void OS_ThreadMakeCurrent() {}
void OS_ThreadUnmakeCurrent() {}
void OS_ThreadSetValue(void *) {}
void OS_ThreadSleep(int uS) { usleep(uS); }

void PortRenderQueueSleep(bool (*hasWork)())
{
    while (!hasWork())
        usleep(20);
}
void PortRenderQueueWake() {}

// ---- the backend ----

RQBackend rqBackend;

// the bytes of an update of a size, from any place in it
static unsigned char Byte(unsigned int size, unsigned int i) { return (unsigned char)(i * 31 + (i >> 8) * 7 + size); }

static bool IsData(const char *data, unsigned int size)
{
    for (unsigned int i = 0; i < size; i++)
        if ((unsigned char)data[i] != Byte(size, i))
            return false;
    return true;
}

class TestVertexBuffer : public RQVertexBuffer
{
public:
    ~TestVertexBuffer() {}
};
class TestIndexBuffer : public RQIndexBuffer
{
public:
    TestIndexBuffer() : RQIndexBuffer((RQIndexBufferFormat)0) {}
    ~TestIndexBuffer() {}
};

static unsigned int updates, draws;
static unsigned long long updatedBytes;
// the client-side vertices: in the queue, then in a copy once the queue is flushed, as the backends keep them
static const char *cpuData;
static unsigned int cpuSize;
static char *safeData;

void RQVertexBuffer::SetSafe()
{
    if (!cpuData)
        return;
    char *copy = (char *)malloc(cpuSize);
    memcpy(copy, cpuData, cpuSize);
    free(safeData);
    cpuData = safeData = copy;
}
void RQIndexBuffer::SetSafe() {}

static void Update(char *&data)
{
    RQ_PopFromQueue<void *>(data);
    unsigned int size = RQ_PopFromQueue<unsigned int>(data);
    if (size)
        CHECK(IsData(RQ_GetDataQueue(data, size), size));
    updates++;
    updatedBytes += size;
}
static void Select(char *&data)
{
    if (RQ_PopFromQueue<void *>(data))
        cpuData = NULL;
}
static void SelectIndices(char *&data) { RQ_PopFromQueue<void *>(data); }
static void CPUVertices(char *&data)
{
    cpuSize = RQ_PopFromQueue<unsigned int>(data);
    cpuData = RQ_GetDataQueue(data, cpuSize);
}
static void Draw(char *&data)
{
    unsigned int size = RQ_PopFromQueue<unsigned int>(data);
    CHECK(cpuData != NULL && cpuSize == size && IsData(cpuData, size));
    draws++;
}

const char *RQSelectedBackend()
{
    rqBackend.commands[rqVertexBufferSelect] = Select;
    rqBackend.commands[rqVertexBufferUpdate] = Update;
    rqBackend.commands[rqVertexBufferCPU] = CPUVertices;
    rqBackend.commands[rqIndexBufferSelect] = SelectIndices;
    rqBackend.commands[rqIndexBufferUpdate] = Update;
    rqBackend.commands[rqDrawNonIndexed] = Draw;
    return "test";
}

// ---- the test ----

extern bool KillGraphicsThread;  // RenderQueue.cpp's

static char *MakeData(unsigned int size)
{
    char *data = (char *)malloc(size + 4);
    for (unsigned int i = 0; i < size; i++)
        data[i] = (char)Byte(size, i);
    return data;
}

int main()
{
    // the queue's own size is 0x100000; 1067440 is the crash's
    static const unsigned int sizes[] = {64,       4096,     300000,  900000, 0x100000 - 128, 0x100000 - 64, 0x100000 - 8,
                                         0x100000, 1067440,  4,       500000, 1067440,        3000000,       12,
                                         2999996,  20000000, 1067440, 0,      7000000};
    const unsigned int numSizes = sizeof(sizes) / sizeof(sizes[0]), numRounds = 20;

    RenderQueue::Initialize();
    TestVertexBuffer vertices;
    TestIndexBuffer indices;
    unsigned long long bytes = 0;
    unsigned int queuedDraws = 0;

    for (unsigned int round = 0; round < numRounds; round++)
        for (unsigned int i = 0; i < numSizes; i++)
        {
            const unsigned int size = sizes[(i * (round + 1)) % numSizes];
            char *data = MakeData(size);
            vertices.Update(data, size);
            indices.Update(data, size);
            bytes += 2 * (unsigned long long)size;
            if (size)
            {
                // the draw comes after another flush, which the vertices must outlive
                RQVertexBuffer::Set(data, size, NULL);
                if (i & 1)
                    renderQueue->PrepareFor((unsigned int)(renderQueue->queueEnd - renderQueue->queueStart) + 1);
                queuedDraws++;
                renderQueue->QueueCommand(rqDrawNonIndexed);
                renderQueue->QueueData(&size, sizeof(size));
                renderQueue->ApplyQueued();
            }
            memset(data, 0xee, size);  // the queue has its own copy
            free(data);
            CHECK(renderQueue->mainPointer <= renderQueue->queueEnd);
            // it only grows: back to a new one of 1 MB
            if (renderQueue->queueEnd - renderQueue->queueStart > 64 << 20)
            {
                renderQueue->Finish();
                RenderQueue::Kill();
                KillGraphicsThread = false;
                RenderQueue::Initialize();
            }
        }
    renderQueue->Finish();

    CHECK(updates == 2 * numSizes * numRounds);
    CHECK(updatedBytes == bytes);
    CHECK(draws == queuedDraws);
    RenderQueue::Kill();
    free(safeData);
    if (failures == 0)
        printf("render queue: ok, %u updates, %llu MB\n", updates, updatedBytes >> 20);
    return failures != 0;
}
