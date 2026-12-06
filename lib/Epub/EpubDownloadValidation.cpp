#include "EpubDownloadValidation.h"

#include <FsHelpers.h>
#include <Logging.h>
#include <Memory.h>
#include <Print.h>
#include <ZipFile.h>
#include <expat.h>

#include <cstdio>
#include <cstring>

namespace {
constexpr size_t MAX_METADATA = 1024 * 1024;
const char* local(const char* name) {
  const char* colon = std::strrchr(name, ':');
  return colon ? colon + 1 : name;
}
const char* attribute(const char** attrs, const char* key) {
  for (size_t i = 0; attrs && attrs[i]; i += 2)
    if (strcmp(local(attrs[i]), key) == 0) return attrs[i + 1];
  return "";
}

class Scan final : public Print {
 public:
  enum Mode { Container, Package, FindItem } mode = Container;
  XML_Parser parser = nullptr;
  char package[513] = {};
  char firstId[129] = {};
  char firstHref[513] = {};
  bool rootValid = false, inSpine = false, inManifest = false, invalid = false;
  int depth = 0;
  unsigned items = 0, references = 0;
  ~Scan() override {
    if (parser) XML_ParserFree(parser);
  }
  bool begin(Mode next) {
    mode = next;
    rootValid = inSpine = inManifest = invalid = false;
    depth = 0;
    items = references = 0;
    if (parser) XML_ParserFree(parser);
    parser = XML_ParserCreate(nullptr);
    if (!parser) {
      LOG_ERR("EPV", "Could not allocate package validation parser");
      return false;
    }
    XML_SetUserData(parser, this);
    XML_SetElementHandler(parser, start, end);
    XML_SetStartDoctypeDeclHandler(parser, [](void* p, const char*, const char*, const char*, int subset) {
      if (subset) static_cast<Scan*>(p)->reject();
    });
    XML_SetEntityDeclHandler(parser, [](void* p, const char*, int, const char*, int, const char*, const char*,
                                        const char*, const char*) { static_cast<Scan*>(p)->reject(); });
    return true;
  }
  void reject() {
    invalid = true;
    XML_StopParser(parser, XML_FALSE);
  }
  bool copy(char* target, size_t capacity, const char* value) {
    if (!value[0] || strlen(value) >= capacity) {
      reject();
      return false;
    }
    snprintf(target, capacity, "%s", value);
    return true;
  }
  static void start(void* context, const char* name, const char** attrs) {
    auto& s = *static_cast<Scan*>(context);
    const char* tag = local(name);
    if (s.depth++ == 0) s.rootValid = strcmp(tag, s.mode == Container ? "container" : "package") == 0;
    if (!s.rootValid) {
      s.reject();
      return;
    }
    if (s.mode == Container) {
      if (strcmp(tag, "rootfile") == 0 && !s.package[0])
        s.copy(s.package, sizeof(s.package), attribute(attrs, "full-path"));
      return;
    }
    if (strcmp(tag, "manifest") == 0) s.inManifest = true;
    if (strcmp(tag, "spine") == 0) s.inSpine = true;
    if (s.inManifest && strcmp(tag, "item") == 0) {
      ++s.items;
      if (s.mode == FindItem && strcmp(attribute(attrs, "id"), s.firstId) == 0) {
        if (strcmp(attribute(attrs, "media-type"), "application/xhtml+xml") != 0) {
          s.reject();
          return;
        }
        s.copy(s.firstHref, sizeof(s.firstHref), attribute(attrs, "href"));
      }
    }
    if (s.inSpine && strcmp(tag, "itemref") == 0) {
      ++s.references;
      if (s.mode == Package && !s.firstId[0]) s.copy(s.firstId, sizeof(s.firstId), attribute(attrs, "idref"));
    }
  }
  static void end(void* context, const char* name) {
    auto& s = *static_cast<Scan*>(context);
    if (strcmp(local(name), "spine") == 0) s.inSpine = false;
    if (strcmp(local(name), "manifest") == 0) s.inManifest = false;
    --s.depth;
  }
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t* data, size_t count) override {
    return !invalid && XML_Parse(parser, reinterpret_cast<const char*>(data), static_cast<int>(count), XML_FALSE) ==
                           XML_STATUS_OK
               ? count
               : 0;
  }
  bool finish() { return !invalid && rootValid && XML_Parse(parser, "", 0, XML_TRUE) == XML_STATUS_OK; }
};
}  // namespace

bool EpubDownloadValidation::validate(const std::string& path) {
  // About 1.3 KiB of bounded path/parser state, allocated for this validation
  // only. It cannot live on the small network task stack. TLS has closed before
  // the downloader invokes this hook; no layout, CSS or cover buffers are used.
  auto scan = makeUniqueNoThrow<Scan>();
  if (!scan) {
    LOG_ERR("EPV", "Could not allocate EPUB validation state");
    return false;
  }
  ZipFile zip(path);
  const auto parse = [&](const char* member, Scan::Mode mode) {
    size_t size = 0;
    return zip.getInflatedFileSize(member, &size) && size > 0 && size <= MAX_METADATA && scan->begin(mode) &&
           zip.readFileToStream(member, *scan, 512) && scan->finish();
  };
  const bool valid = [&] {
    if (!parse("META-INF/container.xml", Scan::Container) || !scan->package[0]) return false;
    const std::string package = FsHelpers::normalisePath(FsHelpers::decodeUriEscapes(scan->package));
    if (package.empty() || package[0] == '/' || !parse(package.c_str(), Scan::Package) || !scan->items ||
        !scan->references || !scan->firstId[0] || !parse(package.c_str(), Scan::FindItem) || !scan->firstHref[0])
      return false;
    const std::string href = scan->firstHref;
    if (href.find_first_of(":#?\\") != std::string::npos) return false;
    const auto slash = package.rfind('/');
    const std::string first = FsHelpers::normalisePath(
        FsHelpers::decodeUriEscapes((slash == std::string::npos ? "" : package.substr(0, slash + 1)) + href));
    size_t size = 0;
    return !first.empty() && first[0] != '/' && zip.getInflatedFileSize(first.c_str(), &size) && size > 0;
  }();
  zip.close();
  if (!valid) LOG_ERR("EPV", "Downloaded file is not a readable EPUB package");
  return valid;
}
