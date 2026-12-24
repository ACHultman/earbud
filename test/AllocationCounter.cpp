#include "AllocationCounter.h"

#if ! defined(EARBUD_SANITIZER_BUILD)

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <thread>

namespace
{
    // No thread_local here: first use of a thread-local can itself allocate.
    std::atomic<bool> counting { false };
    std::atomic<std::thread::id> countedThread {};
    std::atomic<int> allocations { 0 };

    inline void noteAllocation()
    {
        if (counting.load(std::memory_order_relaxed) && std::this_thread::get_id() == countedThread.load())
            allocations.fetch_add(1, std::memory_order_relaxed);
    }
}

//==============================================================================
#if defined(__APPLE__)

extern "C"
{
    using malloc_logger_t = void (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3,
                                  uintptr_t result, uint32_t numHotFramesToSkip);
    extern malloc_logger_t* malloc_logger;
}

namespace
{
    constexpr uint32_t kAllocate = 2;   // MALLOC_LOG_TYPE_ALLOCATE; realloc sets it too

    void logger(uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
    {
        if ((type & kAllocate) != 0)
            noteAllocation();
    }
}

bool alloccounter::seesMalloc() { return true; }
static void installHook() { malloc_logger = logger; }
static void removeHook() { malloc_logger = nullptr; }

//==============================================================================
#elif defined(__GLIBC__)

extern "C"
{
    void* __libc_malloc(size_t);
    void* __libc_calloc(size_t, size_t);
    void* __libc_realloc(void*, size_t);
    void __libc_free(void*);

    void* malloc(size_t size) { noteAllocation(); return __libc_malloc(size); }
    void* calloc(size_t count, size_t size) { noteAllocation(); return __libc_calloc(count, size); }
    void* realloc(void* p, size_t size) { noteAllocation(); return __libc_realloc(p, size); }
    void free(void* p) { __libc_free(p); }
}

bool alloccounter::seesMalloc() { return true; }
static void installHook() {}
static void removeHook() {}

//==============================================================================
#else

namespace
{
    void* countedNew(std::size_t size)
    {
        noteAllocation();

        if (void* p = std::malloc(size == 0 ? 1 : size))
            return p;

        throw std::bad_alloc();
    }
}

void* operator new(std::size_t size) { return countedNew(size); }
void* operator new[](std::size_t size) { return countedNew(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

bool alloccounter::seesMalloc() { return false; }
static void installHook() {}
static void removeHook() {}

#endif

//==============================================================================
alloccounter::Guard::Guard()
{
    countedThread.store(std::this_thread::get_id());
    allocations.store(0);
    installHook();
    counting.store(true);
}

alloccounter::Guard::~Guard()
{
    counting.store(false);
    removeHook();
}

int alloccounter::Guard::count() const { return allocations.load(); }

#endif
