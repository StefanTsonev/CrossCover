#pragma once
#include <cstring>
#include <string>

constexpr int WOLFSSL_SUCCESS = 1, WOLFSSL_VERIFY_NONE = 0, WOLFSSL_VERIFY_PEER = 1;
constexpr int WOLFSSL_FILETYPE_PEM = 1, WOLFSSL_SNI_HOST_NAME = 0;
constexpr int WOLFSSL_CBIO_ERR_CONN_CLOSE = -1, WOLFSSL_CBIO_ERR_WANT_READ = -2, WOLFSSL_CBIO_ERR_WANT_WRITE = -3;
constexpr int WOLFSSL_ERROR_WANT_READ = 2, WOLFSSL_ERROR_WANT_WRITE = 3, WOLFSSL_ERROR_ZERO_RETURN = 6;
struct WOLFSSL_METHOD {};
struct WOLFSSL_CTX {
  int verify = -1;
  int roots = 0;
};
struct WOLFSSL {
  WOLFSSL_CTX* ctx;
  std::string host;
};
namespace WolfFixture {
inline int contexts = 0, sessions = 0, peer = 0, insecure = 0, handshakes = 0;
inline bool badHostSetup = false, wantRead = false;
inline std::string expectedHost = "api.hardcover.app";
inline void reset() {
  peer = insecure = handshakes = 0;
  badHostSetup = wantRead = false;
  expectedHost = "api.hardcover.app";
}
}  // namespace WolfFixture
inline WOLFSSL_METHOD* wolfSSLv23_client_method() {
  static WOLFSSL_METHOD method;
  return &method;
}
inline WOLFSSL_METHOD* wolfTLSv1_2_client_method() { return wolfSSLv23_client_method(); }
inline WOLFSSL_CTX* wolfSSL_CTX_new(WOLFSSL_METHOD*) {
  ++WolfFixture::contexts;
  return new WOLFSSL_CTX;
}
inline void wolfSSL_CTX_free(WOLFSSL_CTX* ctx) {
  --WolfFixture::contexts;
  delete ctx;
}
inline void wolfSSL_CTX_set_verify(WOLFSSL_CTX* ctx, int verify, void*) {
  ctx->verify = verify;
  if (verify == WOLFSSL_VERIFY_PEER)
    ++WolfFixture::peer;
  else
    ++WolfFixture::insecure;
}
inline int wolfSSL_CTX_load_verify_buffer(WOLFSSL_CTX* ctx, const unsigned char* data, long, int) {
  if (std::strcmp(reinterpret_cast<const char*>(data), "trusted-root")) return 0;
  ++ctx->roots;
  return WOLFSSL_SUCCESS;
}
inline void wolfSSL_SetIORecv(WOLFSSL_CTX*, int (*)(WOLFSSL*, char*, int, void*)) {}
inline void wolfSSL_SetIOSend(WOLFSSL_CTX*, int (*)(WOLFSSL*, char*, int, void*)) {}
inline WOLFSSL* wolfSSL_new(WOLFSSL_CTX* ctx) {
  ++WolfFixture::sessions;
  return new WOLFSSL{ctx, {}};
}
inline void wolfSSL_free(WOLFSSL* ssl) {
  --WolfFixture::sessions;
  delete ssl;
}
inline int wolfSSL_check_domain_name(WOLFSSL* ssl, const char* host) {
  ssl->host = host;
  return WolfFixture::badHostSetup ? 0 : WOLFSSL_SUCCESS;
}
inline void wolfSSL_SetIOReadCtx(WOLFSSL*, void*) {}
inline void wolfSSL_SetIOWriteCtx(WOLFSSL*, void*) {}
inline int wolfSSL_UseSNI(WOLFSSL*, int, const char*, size_t) { return 1; }
inline int wolfSSL_connect(WOLFSSL* ssl) {
  ++WolfFixture::handshakes;
  if (WolfFixture::wantRead) return -1;
  if (ssl->ctx->verify == WOLFSSL_VERIFY_NONE) return WOLFSSL_SUCCESS;
  return ssl->ctx->roots && ssl->host == WolfFixture::expectedHost ? WOLFSSL_SUCCESS : -1;
}
inline int wolfSSL_get_error(WOLFSSL*, int) { return WolfFixture::wantRead ? WOLFSSL_ERROR_WANT_READ : -188; }
inline const char* wolfSSL_get_version(WOLFSSL*) { return "TLS fixture"; }
inline const char* wolfSSL_get_cipher(WOLFSSL*) { return "fixture"; }
inline int wolfSSL_write(WOLFSSL*, const uint8_t*, size_t size) { return static_cast<int>(size); }
inline int wolfSSL_read(WOLFSSL*, uint8_t*, size_t) { return -1; }
inline int wolfSSL_pending(WOLFSSL*) { return 0; }
