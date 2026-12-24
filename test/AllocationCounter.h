#pragma once

/**
    Counts heap allocations made by the calling thread while a guard is alive.

    macOS:   the malloc_logger hook in libsystem_malloc, which sees every
             malloc, calloc, realloc and operator new.
    Linux:   malloc, calloc and realloc are replaced in AllocationCounter.cpp
             and forward to glibc.
    Other:   only operator new is counted. Raw malloc is not seen.

    Not available in sanitizer builds, which install their own allocator.
*/
namespace alloccounter
{
    /** True if raw malloc is counted, not just operator new. */
    bool seesMalloc();

    struct Guard
    {
        Guard();
        ~Guard();

        /** Allocations on this thread since the guard was made. */
        int count() const;
    };
}
