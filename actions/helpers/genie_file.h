#pragma once

#include <storage/storage.h>

// The recorder's "last sent" field is actually the index to transmit NEXT.
typedef struct {
    uint64_t key;
    uint16_t next;
} GenieCode;

// The caller holds the same read/write handle until the reservation completes.
const char* genie_file_read_code(File* file, GenieCode* code);
// Persist and verify the next position before any signal is emitted.
bool genie_file_reserve(File* file, const GenieCode* code);
