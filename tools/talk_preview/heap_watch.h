/*
 * SPDX-FileCopyrightText: 2026 Yunho Ding
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <string>

namespace preview {

/**
 * @brief Counts the allocations made on this thread while one exists, whether through new or malloc.
 */
class HeapWatch {
public:
    HeapWatch();
    ~HeapWatch();
};

// On this thread, since the last call of reset_heap_watch().
int heap_allocations();
// The functions that led to the first of them, one per line.
std::string first_heap_allocation();
void reset_heap_watch();

}  // namespace preview
