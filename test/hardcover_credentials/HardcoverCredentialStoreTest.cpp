#include <HalStorage.h>
#include <HardcoverCredentialStore.h>
#include <PersistableStore.h>

#include <cstdio>
#include <cstdlib>

void check(bool ok, const char* label) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", label);
    std::exit(1);
  }
}
int main() {
  auto& store = HARDCOVER_STORE;
  using Error = HardcoverCredentialStore::ImportError;
  constexpr char source[] = "/.crosspoint/hardcover_token.txt";
  Storage.reset();
  check(store.saveApiToken("old-key"), "initial key");
  store.setUserInfo(123, "original");
  check(store.saveToFile(), "original identity");
  Storage.put(source, "  new-key\r\n");
  check(store.importTokenFile() && store.getApiToken() == "Bearer new-key" && store.getUserId() == 0 &&
            store.getUsername().empty() && !Storage.exists(source),
        "import resets identity and removes plaintext after saving");
  store.setUserInfo(456, "new-account");
  check(store.saveToFile(), "new identity");
  Storage.put(source, "Bearer new-key");
  const auto writes = Storage.writeAttempts;
  check(store.importTokenFile() && store.getUserId() == 456 && Storage.writeAttempts == writes,
        "same normalized key preserves checked identity without redundant write");
  Storage.put(source, "replacement-key");
  Storage.failNextWrite();
  check(!store.importTokenFile() && store.getImportError() == Error::SaveFailed &&
            store.getApiToken() == "Bearer new-key" && store.getUserId() == 456 && Storage.exists(source),
        "failed import preserves old identity and source");
  Storage.failNextWrite();
  check(!store.clearApiToken() && store.getUserId() == 456 && store.hasApiToken(), "failed removal rolls back memory");
  Storage.failRemove = source;
  check(store.importTokenFile() && store.getImportError() == Error::SourceRetained && Storage.exists(source),
        "successful import reports plaintext cleanup failure");
  check(!store.clearApiToken() && !store.hasApiToken(), "failed plaintext cleanup is not reported as complete removal");
  Storage.failRemove.clear();
  check(store.clearApiToken() && !Storage.exists(source), "removal can be retried");
  Storage.put(source, std::string(3000, 'x'));
  check(!store.importTokenFile() && store.getImportError() == Error::TooLarge && !store.hasApiToken(),
        "oversized token rejected");
  Storage.put(source, " \n\t ");
  check(!store.importTokenFile() && store.getImportError() == Error::Invalid && !store.hasApiToken(),
        "empty token rejected");
  std::puts("PASS: real credential import/removal and identity rollback on storage failures");
}
