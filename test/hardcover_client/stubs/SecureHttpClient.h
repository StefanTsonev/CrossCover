#pragma once
#include <ArduinoJson.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>
namespace freeink {
class SecureHttpClient {
 public:
  struct Reply {
    int status = 200;
    std::string body;
    bool complete = true;
  };
  static inline std::function<Reply(const std::string&)> respond;
  static inline std::vector<std::string> queries;
  static inline std::string ca, token;
  static inline int alive = 0, created = 0;
  SecureHttpClient() {
    ++alive;
    ++created;
  }
  ~SecureHttpClient() { --alive; }
  void setTimeout(unsigned) {}
  void setCACert(const char* value) { ca = value; }
  void setUserAgent(const char*) {}
  bool begin(const char*) { return true; }
  void end() {}
  void addHeader(const std::string& name, const std::string& value) {
    if (name == "Authorization") token = value;
  }
  template <class Callback>
  int sendRequest(const char*, const uint8_t* bytes, size_t size, Callback callback) {
    JsonDocument doc;
    if (deserializeJson(doc, bytes, size)) return -1;
    const std::string query = doc["query"] | "";
    queries.push_back(query);
    const Reply reply = respond(query);
    complete = reply.complete;
    for (size_t at = 0; at < reply.body.size(); at += 83) {
      const size_t count = std::min(size_t(83), reply.body.size() - at);
      if (!callback(reinterpret_cast<const uint8_t*>(reply.body.data() + at), count)) {
        complete = false;
        break;
      }
    }
    return reply.status;
  }
  bool responseComplete() const { return complete; }

 private:
  bool complete = false;
};
}  // namespace freeink
