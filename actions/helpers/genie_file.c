#include "genie_file.h"

#define GENIE_HEADER_SIZE 16U
#define GENIE_CODE_COUNT 65536U
#define GENIE_FILE_SIZE (GENIE_HEADER_SIZE + 4U * GENIE_CODE_COUNT)

static uint16_t genie_be16(const uint8_t* p) { return ((uint16_t)p[0] << 8) | p[1]; }

static uint32_t genie_be32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

const char* genie_file_read_code(File* file, GenieCode* code) {
    uint8_t header[GENIE_HEADER_SIZE];
    if(storage_file_size(file) != GENIE_FILE_SIZE || !storage_file_seek(file, 0, true)
        || storage_file_read(file, header, sizeof(header)) != sizeof(header)) {
        return "Genie: Invalid file size or read error";
    }
    if(header[0] != 0x47 || header[1] != 0x2A || header[2] != 2) {
        return "Genie: Unsupported file header/version";
    }

    const uint16_t index = genie_be16(header + 8);
    const uint16_t recorded = genie_be16(header + 10);
    uint8_t dynamic[4];
    // For partial captures, recorded is an exclusive bound. At 0xFFFF the last
    // slot distinguishes 65,535 captured codes from a full 65,536-code table.
    if(index > recorded || (index == recorded && recorded != UINT16_MAX)) {
        return "Genie: Capture exhausted; use Genie Recorder";
    }
    if(!storage_file_seek(file, GENIE_HEADER_SIZE + (uint32_t)index * 4U, true)
        || storage_file_read(file, dynamic, sizeof(dynamic)) != sizeof(dynamic)) {
        return "Genie: Could not read code";
    }
    const uint32_t high = genie_be32(dynamic);
    if(!high)
        return "Genie: Missing recorded code; use Genie Recorder";

    code->key = ((uint64_t)high << 32) | genie_be32(header + 4);
    code->next = (uint16_t)(index + 1U);
    return NULL;
}

bool genie_file_reserve(File* file, const GenieCode* code) {
    const uint8_t next[2] = { code->next >> 8, code->next & 0xFF };
    uint8_t check[2];
    return storage_file_seek(file, 8, true)
        && storage_file_write(file, next, sizeof(next)) == sizeof(next) && storage_file_sync(file)
        && storage_file_seek(file, 8, true)
        && storage_file_read(file, check, sizeof(check)) == sizeof(check) && check[0] == next[0]
        && check[1] == next[1];
}
