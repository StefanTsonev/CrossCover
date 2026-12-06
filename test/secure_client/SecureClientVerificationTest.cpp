#include <SecureClient.h>
#include <wolfssl/ssl.h>

#include <cstdio>
#include <cstdlib>

void check(bool ok, const char* label) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", label);
    std::exit(1);
  }
}
int main() {
  using freeink::SecureClient;
  WolfFixture::reset();
  {
    SecureClient client;
    check(!client.connect("api.hardcover.app", 443), "missing trust anchor must fail closed");
    check(WolfFixture::insecure == 0 && WolfFixture::handshakes == 0,
          "missing CA never enters handshake or insecure mode");
    client.setInsecure();
    client.setCACert("trusted-root");
    check(client.connect("api.hardcover.app", 443), "setting a CA re-enables peer and hostname verification");
    client.stop();
    check(!client.connect("wrong-host.test", 443), "hostname mismatch fails both TLS attempts");
    check(WolfFixture::insecure == 0, "failure never downgrades verification");
    client.setCACert("invalid-root");
    const int calls = WolfFixture::handshakes;
    check(!client.connect("api.hardcover.app", 443) && WolfFixture::handshakes == calls,
          "CA parse failure precedes handshake");
    const char* roots[] = {"trusted-root", "invalid-root"};
    client.setCACertBundle(roots, 2);
    check(!client.connect("api.hardcover.app", 443), "partially loaded bundle is refused");
    roots[1] = "trusted-root";
    check(client.connect("api.hardcover.app", 443), "bounded trusted bundle connects");
    client.stop();
    WolfFixture::badHostSetup = true;
    check(!client.connect("api.hardcover.app", 443), "hostname setup failure fails closed");
    WolfFixture::badHostSetup = false;
    WolfFixture::wantRead = true;
    client.setAbortCallback([] { return testTicks >= 10; });
    check(!client.connect("api.hardcover.app", 443) && client.aborted(), "input can abort a waiting handshake");
  }
  check(WolfFixture::sessions == 0 && WolfFixture::contexts == 0,
        "failure and destruction release every TLS allocation");
  std::puts("PASS: SDK verification orchestration, hostname setup, fail-closed CA and cleanup (mock TLS engine)");
}
