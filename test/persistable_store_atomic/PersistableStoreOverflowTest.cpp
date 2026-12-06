#include <Arduino.h>
#include <HalStorage.h>
#include <PersistableStore.h>

#include <cstdio>
#include <cstdlib>

struct FailingAllocator final : ArduinoJson::Allocator {
  bool fail = false;
  void* allocate(size_t n) override { return fail ? nullptr : std::malloc(n); }
  void deallocate(void* p) override { std::free(p); }
  void* reallocate(void* p, size_t n) override { return fail ? nullptr : std::realloc(p, n); }
};
int main() {
  constexpr char path[] = "/.crosspoint/overflow.json";
  Storage.reset();
  Storage.put(path, "{\"value\":\"old\"}");
  FailingAllocator allocator;
  JsonDocument doc(&allocator);
  doc["value"] = "small";
  allocator.fail = true;
  doc["replacement"] = std::string(2048, 'x');
  if (!doc.overflowed()) return 1;
  const auto before = Storage.writeAttempts;
  if (PersistableStoreBase::writeDocToFileAtomically(path, doc) || PersistableStoreBase::writeDocToFile(path, doc) ||
      Storage.writeAttempts != before)
    return 1;
  JsonDocument valid;
  valid["value"] = "new";
  Storage.failNextWrite();
  if (PersistableStoreBase::writeDocToFileAtomically(path, valid)) return 1;
  JsonDocument loaded;
  if (!PersistableStoreBase::readDocFromFile(path, loaded) || std::string(loaded["value"] | "") != "old") return 1;
  std::puts("PASS: JSON allocation/serialization failure preserves the previous file without a write");
}
