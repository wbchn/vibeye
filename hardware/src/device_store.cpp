#include <LittleFS.h>
#include "device_store.h"

struct CacheHeader { uint32_t magic; uint32_t generation; uint32_t length; uint32_t crc; };
static constexpr uint32_t CACHE_MAGIC = 0x56494232;

static uint32_t crc32(const uint8_t *data, size_t length) {
  uint32_t crc = 0xFFFFFFFF;
  while (length--) {
    crc ^= *data++;
    for (uint8_t i = 0; i < 8; ++i) crc = (crc >> 1) ^ (0xEDB88320 & (-(int32_t)(crc & 1)));
  }
  return ~crc;
}

static uint32_t generationOf(const char *path) {
  File file = LittleFS.open(path, "r");
  CacheHeader header{};
  bool valid = file && file.read(reinterpret_cast<uint8_t *>(&header), sizeof(header)) == sizeof(header) &&
               header.magic == CACHE_MAGIC && header.length <= 8192 && file.size() == sizeof(header) + header.length;
  file.close();
  return valid ? header.generation : 0;
}

static bool readCache(const char *path, String &payload, uint32_t &generation) {
  File file = LittleFS.open(path, "r");
  if (!file) return false;
  CacheHeader header{};
  if (file.read(reinterpret_cast<uint8_t *>(&header), sizeof(header)) != sizeof(header) ||
      header.magic != CACHE_MAGIC || header.length > 8192 || file.size() != sizeof(header) + header.length) {
    file.close(); return false;
  }
  String candidate; candidate.reserve(header.length);
  while (file.available()) candidate += static_cast<char>(file.read());
  file.close();
  if (candidate.length() != header.length || crc32(reinterpret_cast<const uint8_t *>(candidate.c_str()), candidate.length()) != header.crc) return false;
  payload = candidate; generation = header.generation; return true;
}

bool DeviceStore::begin() { return LittleFS.begin(true); }

bool DeviceStore::load(String &payload) {
  String first, second; uint32_t a = 0, b = 0;
  bool validA = readCache("/snapshot.a", first, a);
  bool validB = readCache("/snapshot.b", second, b);
  if (!validA && !validB) return false;
  payload = validB && (!validA || b > a) ? second : first;
  return true;
}

bool DeviceStore::save(const uint8_t *payload, size_t length) {
  if (!payload || !length || length > 8192) return false;
  uint32_t a = generationOf("/snapshot.a"), b = generationOf("/snapshot.b");
  const char *target = a <= b ? "/snapshot.a" : "/snapshot.b";
  const char *temporary = a <= b ? "/snapshot.a.tmp" : "/snapshot.b.tmp";
  File file = LittleFS.open(temporary, "w");
  if (!file) return false;
  CacheHeader header{CACHE_MAGIC, max(a, b) + 1, static_cast<uint32_t>(length), crc32(payload, length)};
  bool ok = file.write(reinterpret_cast<const uint8_t *>(&header), sizeof(header)) == sizeof(header) && file.write(payload, length) == length;
  file.flush(); file.close();
  if (!ok) { LittleFS.remove(temporary); return false; }
  // The other slot is never removed, so power loss during replacement still
  // leaves one CRC-valid generation for boot recovery.
  LittleFS.remove(target);
  return LittleFS.rename(temporary, target);
}
