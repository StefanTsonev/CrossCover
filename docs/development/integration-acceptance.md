# CrossCover integration acceptance checks

The native checks use local fixtures. They do not send book text or credentials
to live services and do not measure ESP32 memory, flash use or TLS timing.

## Automated checks

```sh
python scripts/test_build_identity.py
cmake -S test -B .cache/native-integration -DCMAKE_BUILD_TYPE=Release -DCROSSCOVER_INTEGRATION_TESTS_ONLY=ON
cmake --build .cache/native-integration --parallel 4
ctest --test-dir .cache/native-integration --output-on-failure
cd recap-worker
npm ci
npm test
npx wrangler deploy --dry-run
```

The focused CMake suite covers OTA channel/versions, ISBN checksums, real
Hardcover client/store/credential code with fake transport/storage, allocation
failure, atomic file recovery, account isolation, 10/100/500-record queues,
HTTP streaming/cancellation and recap connection reuse. The SDK verification
test uses a **mock TLS engine**: it checks the peer/hostname/CA configuration
and cleanup, not real certificate cryptography.

For desktop UI work use the firmware's `simulator` profile, or `simulator.cmd
--build` on Windows. Use `sticky-simulator` / `x4-pro-simulator` for touch
runtime acceptance. Match the device's orientation and UI text size. Isolate
the virtual SD contents; a metadata fixture must use the actual prepared recap
`cacheKey` to test offline display rather than accidentally testing consent.

## X3/X4 hardware

1. From a cold boot without a hardware clock, check Hardcover connection,
   refresh a linked book, send its queued changes, and open LibGen. Logs should
   show time synchronization only when the system time is invalid, followed
   by a verified TLS handshake. Block NTP on a fresh cold boot: the request must
   report a clock error before transmitting the Hardcover key. A wrong CA or
   hostname must fail verification; there is no insecure fallback.
2. Check internal free heap, largest allocatable block and minimum free heap
   during these operations. A native success cannot rule out a C3 allocation
   failure. Test a weak Wi-Fi connection, Retry after a drop and returning to
   the reader. Reused TLS skips the cold-handshake memory guard only while the
   client already exists; closing the flow releases it.
3. Queue status, progress and a half-star rating. Send changes should show
   the outcome first, then completed/pending change counts. A failed field
   remains queued; Retry sends only what remains. A successful result has
   Back as its sole action. Refresh from Hardcover must send **no mutations**.
4. Change the same book on Hardcover externally and refresh. Remove it from
   the account and refresh again: stale status/rating must disappear while
   local queued intentions remain. Import another key: its account is checked
   again and old account snapshots are unknown until refreshed. The plaintext
   import file is removed only after a successful save.
5. In LibGen, inspect full edition details, download a valid EPUB, open it and
   return. Try an HTML 200 response, a truncated ZIP, a ZIP without a container,
   full/read-only SD and cancellation. No invalid completed EPUB should appear.
   Cover requests should yield to navigation; interrupted JPEGs are disposable.
6. In Story So Far, finish a chapter, check the named cutoff in the single
   confirmation, cancel during upload and return during generation. Reopen
   and Retry: a completed server result should be reused. Test minute/daily
   quotas and an SD write failure. No automatic generation loop should run.
7. Open a saved recap offline, change UI size/orientation, page forward/back,
   then Recreate and cancel/confirm. The old recap survives an unsuccessful
   replacement; Retry of a submitted recreation retains its request nonce.
   Replace the EPUB normally at the same path: prepare must use a new recap
   identity, without resetting reader progress.
8. Spend 60 seconds in the Hardcover menu and a cached recap. Returning must
   restore the reader, without adding that time to the page's reading time.

No EPUB binary layout changed in this work, so reader-cache deletion is not
required. Legacy Hardcover records migrate lazily; keep the old aggregate as
the recovery source. New recap identities deliberately invalidate old results,
not reading progress.

## Touch devices and release gate

On Sticky and X4 Pro, complete every flow using taps/swipes alone: header Back,
list selection, Details/Download/Open, match confirmation, Retry, recap pages
and Recreate. Check portrait/landscape and large UI text. S3 testing must also
record **internal** heap/largest block; available PSRAM does not guarantee a
successful TLS allocation.

Public integration downloads use a small set of public roots (ISRG X1,
GlobalSign, GTS R1/R4), not the full desktop trust store. An endpoint using a
different/private root will be refused; validate the actual configured OPDS
and mirror endpoints before release.

The last pre-audit C3 artifact had about 83.5 KiB of application-slot margin.
After the user builds the updated firmware, check the actual new binary against
`partitions.csv`; this change does not enlarge the OTA partition. Include the
SDK TLS commit in the parent submodule pin before sharing a clean checkout.
