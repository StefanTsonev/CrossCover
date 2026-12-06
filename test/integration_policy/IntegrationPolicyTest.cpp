#include <cstdio>
#include <cstring>

#include "lib/Hardcover/Isbn.h"
#include "src/network/CrossCoverRelease.h"

int main() {
  int failures = 0;
  const auto check = [&](bool ok, const char* label) {
    if (!ok) {
      std::fprintf(stderr, "FAIL: %s\n", label);
      ++failures;
    }
  };
  using namespace CrossCoverRelease;
  check(compare("v1.6.1-crosscover.3", "1.6.1-crosscover.2") > 0, "fork revision update");
  check(compare("v1.6.1-crosscover.2", "1.6.1-crosscover.3") < 0, "no downgrade");
  check(compare("v1.6.1-crosscover.3", "1.6.1-crosscover.3") == 0, "same release");
  check(compare("v1.6.2-crosscover.1", "1.6.1-crosscover.9") > 0, "base version takes precedence");
  check(compare("v1.6.1-crosscover.3", "1.6.1-crosscover.3-rc.2") > 0, "release supersedes candidate");
  check(compare("v1.6.1-crosscover.3-rc.3", "1.6.1-crosscover.3-rc.2") > 0, "candidate ordering");
  check(compare("v1.6.1-crosscover.3-rc.1", "1.6.1-crosscover.3-dev") > 0, "dev ordering");
  for (const char* tag : {"v1.6.2", "v1.6.1-crosscover.", "1.6.1-crosscover.0", "1.6.1-crosscover.3-junk",
                          "1.6.1-crosscover.2147483648", "1.6-crosscover.2", "1.2.3.4.5-crosscover.1"})
    check(!parse(tag).valid, tag);
  const char* url =
      "https://github.com/StefanTsonev/CrossCover/releases/download/v1.6.1-crosscover.3/firmware-x3-x4.bin";
  check(assetBelongsToRelease(url, "v1.6.1-crosscover.3"), "own tagged asset");
  check(!assetBelongsToRelease(url, "v1.6.1-crosscover.2"), "asset from another tag rejected");
  check(!assetBelongsToRelease(
            "https://github.com/crosspoint-reader/crosspoint-reader/releases/download/v1.6.1-crosscover.3/a.bin",
            "v1.6.1-crosscover.3"),
        "upstream asset rejected");
  char isbn[14];
  check(HardcoverIsbn::normalize("0-8044-2957-x", isbn) && !std::strcmp(isbn, "080442957X"), "ISBN10 X normalization");
  check(HardcoverIsbn::normalize("978 0 306 40615 7", isbn) && !std::strcmp(isbn, "9780306406157"),
        "ISBN13 normalization");
  for (const char* invalid : {"", "12345", "9780306406158", "08044295X7", "978030640615X", "0804429579"})
    check(!HardcoverIsbn::valid(invalid), invalid);
  if (!failures) std::puts("PASS: CrossCover OTA ownership/version and ISBN checksum policy");
  return failures ? 1 : 0;
}
