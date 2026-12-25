#include <Arduino.h>
#include <esp_partition.h>

#include "board/board.h"
#include "core/journal.h"

// The part of the flash that is meant for files. This firmware has none.
static const esp_partition_t *partition() {
    static const esp_partition_t *found = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    return found;
}

static const JournalFlash FLASH = {
    [](int at, void *to, int size) { return partition() && !esp_partition_read(partition(), at, to, size); },
    [](int at, const void *from, int size) { return !esp_partition_write(partition(), at, from, size); },
    [](int at) { return !esp_partition_erase_range(partition(), at, JournalFlash::SECTOR); }};

void Journal::write(Incident event, int a, int b) {
    addEntry(FLASH, Board::clock(), event, a, b);
    log_i("%s", describe({0, 0, event, 0, (int16_t)a, b}).c_str());
}

std::vector<Entry> Journal::read(size_t most) { return lastEntries(FLASH, most); }

void Journal::clear() {
    if (partition()) esp_partition_erase_range(partition(), 0, JournalFlash::SECTOR * JournalFlash::SECTORS);
}
