/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#include "heap_watch.h"
#include <execinfo.h>
#include <malloc/malloc.h>
#include <cstdlib>
#include <new>

namespace {

constexpr int MaxDepth = 16;

thread_local bool watching = false;
thread_local int count     = 0;
thread_local int depth     = 0;
thread_local void* callers[MaxDepth];

void note()
{
    if (!watching) return;
    watching = false;  // backtrace() may allocate.
    if (count++ == 0) depth = backtrace(callers, MaxDepth);
    watching = true;
}

void* allocate(std::size_t size)
{
    note();
    return malloc_zone_malloc(malloc_default_zone(), size);
}

void* allocate_or_throw(std::size_t size)
{
    void* memory = allocate(size);
    if (memory == nullptr) throw std::bad_alloc();
    return memory;
}

}  // namespace

// Everything that is linked into the tool, so also the components and the renderer, uses these.
extern "C" {
void* malloc(std::size_t size)
{
    return allocate(size);
}
void* calloc(std::size_t number, std::size_t size)
{
    note();
    return malloc_zone_calloc(malloc_default_zone(), number, size);
}
void* realloc(void* memory, std::size_t size)
{
    note();
    return malloc_zone_realloc(malloc_default_zone(), memory, size);
}
}

void* operator new(std::size_t size)
{
    return allocate_or_throw(size);
}
void* operator new[](std::size_t size)
{
    return allocate_or_throw(size);
}
void* operator new(std::size_t size, std::align_val_t alignment)
{
    note();
    void* memory = malloc_zone_memalign(malloc_default_zone(), std::size_t(alignment), size);
    if (memory == nullptr) throw std::bad_alloc();
    return memory;
}
void operator delete(void* memory) noexcept
{
    std::free(memory);
}
void operator delete[](void* memory) noexcept
{
    std::free(memory);
}
void operator delete(void* memory, std::size_t) noexcept
{
    std::free(memory);
}
void operator delete[](void* memory, std::size_t) noexcept
{
    std::free(memory);
}
void operator delete(void* memory, std::align_val_t) noexcept
{
    std::free(memory);
}

namespace preview {

HeapWatch::HeapWatch()
{
    watching = true;
}

HeapWatch::~HeapWatch()
{
    watching = false;
}

int heap_allocations()
{
    return count;
}

void reset_heap_watch()
{
    count = depth = 0;
}

std::string first_heap_allocation()
{
    std::string text;
    char** names = backtrace_symbols(callers, depth);
    for (int i = 0; names != nullptr && i < depth; ++i) text += std::string("      ") + names[i] + "\n";
    std::free(names);
    return text;
}

}  // namespace preview
