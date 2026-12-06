#include <Arduino.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <HardcoverClient.h>
#include <HardcoverCredentialStore.h>
#include <SecureHttpClient.h>
#include <WiFi.h>

#include <climits>
#include <cstdio>
#include <cstdlib>

void check(bool ok, const char* label) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", label);
    std::exit(1);
  }
}
int main() {
  using Client = freeink::SecureHttpClient;
  using H = HardcoverClient;
  Storage.reset();
  HARDCOVER_STORE.setApiToken("fixture-token");
  HARDCOVER_STORE.setUserInfo(1, "fixture");
  int status = 2;
  const auto response = [&](const std::string& query) -> Client::Reply {
    if (query.find("GetMe") != std::string::npos) return {200, R"({"data":{"me":[{"id":1,"username":"fixture"}]}})"};
    if (query.rfind("mutation", 0) == 0) {
      const auto position = query.find("status_id: ");
      if (position != std::string::npos) status = std::atoi(query.c_str() + position + 11);
      return {200, R"({"data":{"mutation":{"id":100}}})"};
    }
    return {200, "{\"data\":{\"user_books\":[{\"id\":100,\"status_id\":" + std::to_string(status) +
                     ",\"rating\":4.5,\"edition_id\":9,\"book\":{\"id\":77,\"title\":\"Fixture\",\"pages\":300},"
                     "\"user_book_reads\":[{\"id\":200,\"edition_id\":9,\"progress_pages\":30,\"edition\":{\"pages\":"
                     "300}}]}]}}"};
  };
  Client::respond = response;
  std::vector<HardcoverLibraryBook> books;
  check(H::fetchLibrary(books, 10, 77) == H::OK && books.size() == 1 && books[0].userBookId == 100,
        "scoped remote snapshot includes mutation/read identity");
  ESP.free = 40000;  // TLS already owns memory; second request must reuse it.
  check(H::upsertBookStatus(77, 3) == H::OK && H::updateProgress(77, 42, 9, 300) == H::OK &&
            H::rateBook(77, 4.5f) == H::OK,
        "combined queued changes succeed on the retained session");
  check(Client::queries.size() == 5 && Client::created == 1 && Client::alive == 1,
        "scoped lookup + three mutations + rating verification use five requests and one client");
  check(Client::queries[2].find("progress_pages: 126") != std::string::npos && status == 3,
        "rating preserves selected status and edition progress is rounded correctly");
  check(!Client::ca.empty() && Client::token == "Bearer fixture-token", "verified session carries normalized token");
  HARDCOVER_STORE.setUserInfo(2, "other");
  const auto before = Client::queries.size();
  check(H::upsertBookStatus(77, 2) == H::OK && Client::queries.size() == before + 2 &&
            Client::queries[before].find("user_id: {_eq: 2}") != std::string::npos,
        "account switch cannot reuse another user's snapshot");
  H::shutdownNetwork();
  check(Client::alive == 0, "shutdown releases TLS even before another network operation");
  WiFi.state = WL_CONNECTED;
  WiFi.modeValue = 1;
  check(H::authenticate() == H::LOW_MEMORY, "cold handshake still checks internal free memory");
  ESP.free = 100000;
  halClock.valid = false;
  check(H::authenticate() == H::TIME_ERROR && Client::alive == 0, "missing clock prevents token transmission");
  halClock.valid = true;
  Client::respond = [](const auto&) { return Client::Reply{200, std::string(2000, 'x')}; };
  check(H::authenticate() == H::RESPONSE_TOO_LARGE && Client::alive == 0, "authentication response capped at 1 KiB");
  Client::respond = [](const auto&) {
    return Client::Reply{200, R"({"data":{"me":[{"id":1,"username":"a"}]}})", false};
  };
  check(H::authenticate() == H::NETWORK_ERROR && Client::alive == 0,
        "incomplete transport is not accepted as valid JSON");
  Client::respond = [](const auto&) { return Client::Reply{401, "{}"}; };
  check(H::authenticate() == H::AUTH_FAILED && HARDCOVER_STORE.getUserId() == 0, "expired key clears checked identity");
  Client::respond = response;
  check(H::authenticate() == H::OK, "authentication can recover after a failed request");
  check(H::fetchLibrary(books, 20, INT_MAX, INT_MAX) == H::OK, "worst-case query numbers fit the checked buffer");
  Client::respond = [](const auto&) { return Client::Reply{200, std::string(17000, 'x')}; };
  check(H::fetchLibrary(books) == H::RESPONSE_TOO_LARGE && Client::alive == 0, "library response capped at 16 KiB");
  Client::respond = response;
  check(H::fetchLibrary(books, 1, 77) == H::OK, "new session after oversized response");
  Client::respond = [](const auto&) { return Client::Reply{200, R"({"data":{"update_user_book":null}})"}; };
  check(H::upsertBookStatus(77, 3) == H::API_ERROR, "null mutation acknowledgement cannot clear queued state");
  Client::respond = [](const auto&) { return Client::Reply{429, "{}"}; };
  check(H::upsertBookStatus(77, 3) == H::RATE_LIMITED, "rate limit is explicit");
  WiFi.modeValue = WIFI_OFF;
  H::shutdownNetwork();
  check(Client::alive == 0, "already-off Wi-Fi still frees retained client");
  std::puts(
      "PASS: hardware GraphQL path bounds, session reuse, snapshot/account isolation and response acknowledgement");
}
