## [v2.0.0-crosscover.1] - 2026-12-06

Integrated CrossInk 2.0.0 with CrossCover's Hardcover, Story So Far and LibGen features.

### Added

- Refresh from Hardcover reads the latest account state without sending queued changes, and the book menu shows when it was last checked.
- Saved Story So Far recaps can be recreated explicitly and display their creation date.
- LibGen edition details show full titles and authors before downloading.

### Changed

- Integration screens reuse the firmware's themed headers, touch controls and safe area; recap text follows the UI text size.
- Hardcover stores each book separately and sends large queues in bounded batches, reusing its secure connection and current book lookup.
- LibGen loads one cancellable cover at a time and bounds the disposable thumbnail cache.
- Legacy and current Story So Far uploads share the server cache budget; cleanup retains the earliest scheduled alarm.

### Fixed

- Story So Far can retry immediately when Gemini explicitly rejects generation with a temporary error.

- Story So Far accepts long chapter titles and reports failed restarts. Long reading sections require fuller recaps.
- LibGen skips oversized cover links, and Hardcover key setup reports the device IP when required.

- LibGen cover loading recognizes both front and side navigation buttons, defers thumbnails while browsing and retries interrupted covers after navigation settles.
- Fixed a device-build linker error caused by an optional wolfSSL diagnostic API; TLS peer and hostname verification remain enabled.
- OTA checks the CrossCover release channel, compares fork revision numbers and refuses foreign release assets.
- Failed or incomplete JSON writes preserve queued reading updates and the previous saved recap.
- Importing a replacement Hardcover key resets the checked account; account changes invalidate old remote snapshots while preserving queued intentions.
- ISBN-10 searches accept a final X and both ISBN formats validate their checksums.
- Story So Far handles quota waits, cancellation, repeated retries, XHTML entities and languages without spaces, and invalidates saved recaps after normal book replacements.
- LibGen rejects invalid EPUB downloads and reports SD storage and free-space failures separately.
- Time spent in Hardcover or Story So Far screens is excluded from reading time.

### Security

- Hardcover and public integration downloads verify TLS peers and hostnames against bounded public trust anchors. Secure requests synchronize the system clock only when needed and fail if verification cannot be completed.
- Hardcover response bodies have operation-specific memory limits; replacing or disconnecting a key reports storage/cleanup failures instead of claiming success.

## [v2.0.0] - 2026-11-24

### Added

- Support BOOX Picco and EEGO Reader A4 with touch, frontlight controls, and USB Drive support. Picco also supports its slide switch and tilt page turns.
- Connect a reader to a computer running a compatible version of Inky to sync reading progress over USB. Reading stats and clippings can also sync using the computer’s internet connection.
- Sync a selected EPUB’s progress or XTC’s reading stats from Library or File Browser. Sync Books under File Transfer covers the entire SD card. Both folder and whole-card sync include XTC stats, and compatible servers batch folder requests.
- Use `Sync Reading Stats` or `Sync Clippings` to sync those independently of reading progress. After the initial catch-up, stats uploads send only changed books. Clippings sync both ways across local EPUBs.
- Configure the sync server type and custom authentication headers. Compatible servers can receive ISBN, ASIN, and series metadata when sharing is enabled.
- Track active reading time by local day and see today’s total and a 7-day average under This Device. CrossPoint Sync can combine daily reading and streaks from multiple devices while keeping local totals separate.
- Browse OPDS 2 JSON catalogs, groups, facets, descriptions, and indirect EPUB links alongside Atom feeds. OAuth and LCP fulfillment are outside the supported subset (CrossPoint #3629).
- Preview scrollable OPDS book descriptions before downloading and discover searches through linked OpenSearch descriptions. Search can use Basic authentication when requested, with credentials withheld from the initial request.
- Set each OPDS server’s download folder and optionally use its filenames to match reading progress across devices. Downloads fall back to the chosen filename format when the option is off or the server supplies an unsafe or missing name.
- Enable SD card plugins in `Settings > System` and open Plugins from Home. Plugins support browser interfaces, on-device catalogs, sign-in, and download folders. The optional Plugin Hub discovers, installs, and updates compatible plugins. Hold Confirm or long-press an installed plugin to open its uninstall prompt (CrossPoint #4100).
- Install and edit interface language packs from SD. Missing strings fall back to English. Browser editors and release downloads use a versioned English template and compatibility catalog.
- Download Azerbaijani, Bosnian, Bulgarian, Indonesian, Norwegian Bokmål, and Persian for the interface. Only English is built in.
- Install, update, or remove EPUB hyphenation packs. English is built in, and affected book layouts rebuild after a pack changes.
- On your first upgrade to v2.0.0, What’s New explains how to install interface languages and hyphenation packs. It also shows where to enable SD card plugins and sync reading stats and clippings with CrossPoint Sync. Reopen the screen from `Settings > System > Release Notes`.
- On ESP32-S3 readers, install static OpenType fonts from SD or the web uploader, including CFF fonts with .otf or .ttf extensions. EPUBs can also use embedded publisher fonts, including Adobe-obfuscated fonts, through `Off`, `Ignore Body Font`, and `All Text` modes. Variable fonts and collections remain unsupported (CrossPoint #3646, #3717).
- Render EPUB drop caps, borders, shading, fieldsets that span pages, preserved whitespace, and more CSS selectors. Scalable fonts support mixed sizes within a line, and X3/X4 scale their loaded bitmap fonts for larger publisher text (CrossPoint #3891).
- Choose grayscale or black-and-white EPUB images independently of text smoothing, globally or per book. EPUBs also display non-interlaced GIFs, using the first frame of an animation. The web uploader can keep embedded fonts when optimizing an EPUB.
- Choose Normal, Dark, or Darker text with smooth edges and add ruled lines in three shades to EPUB and plain-text books. EEGO has a two-tone text option.
- Adjust word spacing from −4 to +4 and character spacing from −5 to +5, with live previews in Reader settings and the in-book Font menu. When `All Text` is set for Publisher Fonts, the font name is displayed as the reader Font Family.
- Drag EPUB text selection handles on touch devices and use the floating Look Up and Clip toolbar.
- StarDict dictionaries can be read directly from compressed files with a matching uncompressed index, including alternate spellings and long definitions.
- Open chapter selection from a shortcut, Quick Action, or touch gesture in EPUB and XTC. See the current chapter in the button reader menu and X4 Pro drawer, jump to a percentage in XTC/XTCH, and quickly see finished EPUBs and XTCs by their checkmarked icons in the File Browser.
- Set text size and choose Icon + %, Icon Only, or % Only for each status bar. Hide either reader bar while keeping its slots, or center its items in one row with a separator. Chapter Progress Percentage is available for either bar on-device and in web settings.
- Calibrate screen edges in `Settings > Display > Screen Calibration` to keep content clear of the bezel. Calibration stays with the device when changing SD cards.
- Use Home/Reader shortcuts on touch devices, assign separate long-press actions to the front Left and Right buttons, and assign Rotate Page 180° to more buttons and chords. Existing shared long-press assignments carry over.
- Option to toggle menu navigation to the old legacy mode vs. the new directional mode.
- On supported devices, adjust Tilt Sensitivity or use either tilt direction to advance one page.
- Swipe left on File Browser, Library, or bookmark rows to reveal Delete. The reader asks before removing an item (adapted from CrossPoint #3712).
- Use a UI Fallback Font for missing menu and dialog characters, independently of the reading font.
- Layer a transparent sleep image over the current book cover with Cover Overlay (CrossPoint #3770).
- See hardware, display, firmware, FreeInk SDK revision, storage, and memory details in About. Export local support JSON with selected diagnostics and preferences. Optional EPUB overrides are anonymized, and identifiers, credentials, and reading history are excluded.
- Choose whether holding a word opens its definition, saves a clipping, or shows the action toolbar. Dictionary lookup tries other installed dictionaries when the selected one has no match (#966).

### Changed

- `Settings > System > KOReader Sync` is now `Sync Server`. Reading Stats and Clippings are opt-in under `What to Sync` and require server support.
- English is the only built-in interface language. Download other languages through Language settings. On PSRAM-equipped devices with small factory data partitions, including X4 Pro, language and hyphenation packs can use an SD cache without repartitioning.
- Battery display is now set per status bar and carries over the old Hide Battery % preference.
- Page buttons act on press when they have no long-press action. The reader’s long-press threshold is now 600 ms (down from 700 ms).
- Home appears with fewer refreshes after wake, closing a book, or leaving a menu. Cover grids use less temporary memory and refresh once after missing covers are prepared. Home, Library, and sleep screens avoid unnecessary reading-progress cache writes (adapted from CrossPoint #3848).
- Large EPUBs index, open, and resume faster through fewer SD reads, larger writes, quicker stylesheet and font preparation, and smaller chapter-cache directories. CJK books benefit from faster SD-font preparation. Percentage jumps skip preceding-chapter scans, and S3 defaults to Incremental indexing while honoring saved choices.
- EPUB layout reuses CSS and font data and uses less temporary memory for parsing, line breaks, and chapter anchors. X3/X4 read fewer glyphs from SD, S3 can prepare upcoming text while idle, and TXT indexing releases its scratch memory when done (CrossPoint #3948, #4040, #4118, #4126).
- Decode monochrome covers, boot images, and sleep images faster. Lyra Carousel can reuse one cover decode for both background thumbnails. EPUB pages without text skip text smoothing, and display-sized optimized images skip a redundant copy. PSRAM devices can decode JPEGs and PNGs without temporary SD extraction when memory permits.
- Save EPUB progress with fewer SD writes. Periodic reading-stat checkpoints run after five minutes of active reading and wait for a one-second pause after page input and rendering. Session-end, sleep, and restart saves still run.
- Move OPDS Browser into File Transfer. Refresh Calibre upload progress every four seconds and reserve two WebSocket connections for File Transfer.
- Use clearer web dialogs, dropdowns, and upload feedback. Plugin files skip redundant transfers through ETags, and plugin automation waits until a job starts to allocate job storage (CrossPoint #3984, #4090, #4193, adapted from CrossPoint #4085 and #4288).
- Make dictionary lookups quicker, move definition pagination to the bottom right, and add a close button on touch devices. Use side-by-side number pads in landscape and consistent labels for covers, time sync, shortcuts, and loading.
- Reduce font lookup and kerning memory use and validate TTFs faster. Tuned firmware builds omit unused Arduino, Bluetooth, and Zigbee components (adapted from serialx and CrossPoint #3831, #3838, #3857).
- Reopen EPUBs with many chapters faster by reading cached chapter offsets together.

### Fixed
- Fix an occasional reboot when putting an X3 or X4 to sleep with plugins enabled (#973).
- Index EPUBs faster when many table-of-contents entries point to the same chapter file or chapter files are stored out of reading order.
- Credit EPUB and XTC reading to the correct local day across midnight. Preserve live stats if a save fails, retry updates after SD errors, and finish pending saves before sleep, reader restart, or USB Drive handoff.
- Preserve unreadable stats and offer to restore them from a verified backup. Keep daily, manual, and clockless backups separate and prune numbered backups in the correct order beyond 999.
- Sync EPUB positions more accurately in bare body text, nested markup, deep chapters, and the first chapter. Use the configured Document Matching method and each book’s render-mode cache, accept percentage-only positions, and skip uploads when a position cannot be mapped. Return to the original Library or File Browser view after context-menu sync (CrossPoint #3923 and #4472, CrossInk #853).
- Keep highlights tied to the original EPUB passage after changing font, spacing, orientation, or layout, including tight line spacing. Sync stable source positions, upgrade verifiable older clippings, and preserve nearby text and ruled lines (#893, #931).
- Preserve words split across styles at high character spacing and keep authored hyphens in partial EPUB clippings (#968).
- Use less temporary memory when assembling EPUB clippings, with no change to saved text.
- Preserve clippings and bookmarks across failed loads and interrupted rewrites. Open long bookmark lists with less memory and recover missing book titles and authors after moving EPUBs to Read (#892, #945).
- Keep publisher CSS working in low memory. Preserve spacing in long paragraphs, center chapter ornaments and image-only paragraphs as intended, align grouped headings and subtitles, and honor hidden section breaks (CrossPoint #3875 and #4032, CrossInk #856 and #940).
- Fix EPUB drop caps with nested spans or mixed-case selectors and keep words intact as text returns to full width. Honor body text size, align fallback glyphs, and draw image-backed dividers (adapted from CrossPoint #4173, and CrossInk #962).
- Keep words intact across EPUB text chunks and nested quotes or headings, with the latter adapted from yassine-cc (CrossInk #844 and #886). Wrap at dashes without splitting dash runs (adapted from Phạm Bình An, CrossPoint #3883) and render thin, hair, and other Unicode spaces without missing-character boxes.
- Match TrueType, OpenType, and SD-font measurements to the drawn text and preserve CrossPoint’s normal word spacing on import. Honor more publisher heading sizes within the SD-font memory budget and avoid repeated reads when indexing mixed-size text. Affected EPUB layouts rebuild automatically (CrossPoint #3985 and #4431, the latter adapted from gkaindl, and CrossInk #952 and #954).
- Keep the selected SD font after temporary load failures, retry font downloads by touch or button, and report incomplete lists. Damaged glyphs display as blanks with a reinstall warning. Builds without a custom font host download from GitHub Releases (CrossPoint #4091 and #4101, CrossInk #855).
- Include more currency and letterlike symbols, the minus sign, and combining accents in generated Latin-ext SD fonts (Stefan VanBuren, CrossPoint #3801, and CrossPoint #4358).
- Prevent page-turn crashes while EPUB chapters load or at the end of a book. Open EPUB Contents at the current subchapter, resolve links to chapters with duplicate filenames, and keep protected EPUBs readable after moving or renaming (adapted from CrossPoint #3946, #4472).
- Keep EPUB images detailed in Dark Mode and on redraw. Preserve pale artwork, inline PNGs, and text edges on illustrated pages, and use portrait dimensions in the web uploader. Retry image sizing with a lower-memory fallback, discard failed image cache writes, and regenerate affected progressive JPEG covers (YACP 4bfcfb4, CrossPoint #3918, and CrossInk #907).
- Fit and crop custom sleep BMPs correctly, including small images on X3, and preserve detail when scaling large sleep and boot images. The sleep shuffle picks up new files after SD or USB copies and cycles through the entire set without immediate repeats, including across sleep and restart (adapted from CrossPoint #4185 for CrossInk #925).
- Preserve Dark Mode in Page Overlay sleep and suppress the extra shortcut it could trigger. Clear retained sleep images when X3 wakes without a Quick Resume frame, limit Sunlight Fading Fix to supported X3/X4 panels, and fall back to a full refresh on SSD2677 Sticky displays when previous-frame memory is unavailable.
- Avoid an X4 Pro startup crash after KOReader sync and stabilize X4 battery readings across page turns (#904, #938).
- Restore bottom-edge Home swipes outside books, allow page-turn taps near reader screen edges, and carry a touch selection onto the next page when a held finger drifts slightly. Add a touch Select button to the Nearby File Transfer folder picker (#850).
- Recognize French contractions and distinguish dictionary words or alternate spellings that share long prefixes. Honor page-turn power shortcuts in definitions and keep book text clear of button hints.
- Keep reader previews usable in landscape and on touch devices, measure top margins from the header, and keep settings clear of the version footer.
- Show Sleeping and slow-open Loading feedback, keep the reader awake for slow OPDS download results, and prevent redraw races during Calibre naming, OPDS navigation, and settings popups.
- Keep device and web settings in sync for Cover Grid availability and show complete web shortcut lists. Confirm Reset TTF Defaults and report save failures. Ask before setting a sleep cover from the image viewer and show complete translated prompts (CrossPoint #3994, #4097).
- Keep system resource folders out of Library regardless of name casing while retaining ordinary TXT and Markdown books.
- Make large and interrupted book, font, and WebDAV transfers more reliable. Resume or restart safely, use less memory during HTTPS and OPDS downloads, and restore the X3/X4 catalog position after completion or cancellation. OPDS releases partial catalogs on errors and explains authentication, cross-origin, server, and connection failures (adapted from FreeInk SDK #154 and #155 via CrossPoint #4167, and CrossPoint #3872).
- Connect to TLS 1.3 servers using SHA-384 certificate signatures.
- Keep File Transfer responsive when uploads or browser requests stall or fail. Remove incomplete uploads, preserve files after failed WebDAV replacements, report failed copies and web settings saves, and route captive-portal probes without intercepting WebDAV writes (CrossPoint #4472).
- Keep web dialogs open when a selection drag ends outside them, keep font notifications visible while scrolling, and normalize accented filenames on upload and duplicate checks (adapted from CrossPoint #3931, #3961, #3984).
- Retry saved Wi-Fi after scanning, and show clear Forget and Cancel choices on button devices.
- Keep multibyte network names and masked password previews intact (CrossPoint #4079, #4106).
- Keep Nearby and firmware transfers responsive during storage checks and let USB waits yield to other tasks. Preserve serial screenshots and pre-crash logs, including after low-power USB interruptions (CrossPoint #3737).
- Hide tilt controls when the sensor cannot support page turning or fails its startup check, while keeping saved preferences (CrossPoint 8fc2b66 and #4078).
- Make EPUB highlight handles easier to grab and keep them following your finger across lines during e-ink refreshes, including when you lift to look up or clip the selection.
- Reduce repeated SD card reads when indexing EPUBs with ruled lines and a custom reader font.
- Dither EPUB illustrations only after resizing, with separate output for Gray and B&W (including Night Mode).
- Readest and other plugins can send several queued reading sessions on one sleep instead of one per sleep.
- Preserve existing books, fonts, settings, and reading positions when SD saves or transfers are interrupted. Keep USB Drive mounted while the computer sleeps and finish pending writes before ejecting.
- Explain SD card startup errors and show how to reconnect the card or check its filesystem.
- Make reading progress sync more reliable on large SD libraries. Reuse saved book paths to avoid repeatedly scanning the card.
- Keep large EPUB drop caps sharp by drawing them at their intended size.
- Show the Back button hint while viewing EPUB footnotes on button-only readers.
- Releasing Power after starting Picco no longer selects a menu item on the first screen.


## [v1.6.1-crosscover.3] - 2026-11-01

### Added

- Experimental Story So Far for EPUB books: short AI recaps of completed chapters, with the entire current chapter excluded and saved recaps available offline.
- Public Gemini 3.5 Flash-Lite recap service with the address and TLS certificate included in firmware, requiring no personal API key or manual SD setup.
- Clear preparation, upload and generation stages, a single standard confirmation, recap page counts, and retry actions for temporary failures.
- Separate messages for minute and daily provider quotas, with an explicit retry delay when supplied and a generic fallback when the limit is unknown.

### Changed

- README screenshots now include a real Story So Far recap of Alice's Adventures in Wonderland, arranged in a two-by-two gallery.
- Story So Far sends only required original compressed text files and edition metadata, skipping images, fonts and future chapter payloads. A bounded multi-book server cache requests only missing files for later recaps.
- Recap transfers reuse a verified TLS connection and a 4 KiB buffer on X3/X4, temporarily disable Wi-Fi modem sleep, and limit progress redraws to changed percentages at five-second intervals.

### Fixed
- Returning from the in-book Hardcover menu no longer passes the same Back gesture to the reader and accidentally exits the book.
- Cloudflare certificate verification supports SHA-384, fixing wolfSSL error -232.
- Chapter-boundary handling excludes all files of a split current chapter and accepts leading contents links outside the reading spine without guessing unresolved story boundaries.
- Interrupted uploads resume from durable checkpoints; corrupted files and invalid boundaries cannot reach AI generation.
- Overlapping uploads reserve cache capacity without double-counting identical files; per-book and global limits are checked again before publication.

## [v1.6.1-crosscover.2] - 2026-10-27

### Added

- Native Windows simulator launcher with project-local portable tools, a virtual SD card, and F12 screenshots for desktop UI testing.
- Desktop simulator presents the startup frame before Home, allowing clean captures of the real boot screen.
- Added opt-in Windows simulator smoke-test screenshots for visual reviews of navigation and integration flows.

### Changed

- Replaced the README device photographs with clean simulator screenshots of boot, Hardcover Library, and LibGen.
- Updated the README for the redesigned Hardcover setup and book actions, LibGen retry and download flows, and native Windows simulator.
- Simplified the in-book Hardcover menu with one status selector, progress queueing, remembered ratings, a combined linking flow, and sync limited to the current book.
- Hardcover book sync now ends with a dedicated result screen, return-to-book and retry actions, and consistently counts individual completed and pending changes, including book linking.
- Hardcover updates can be prepared before linking and sent in one network session after confirming the matching book and its existing account state. Queued changes can be reviewed and discarded individually.
- Hardcover ratings now support half-star steps from 0.5 to 5.0 without treating an unset rating as three stars.
- Hardcover Library now opens book details and loads ten books per page; the CrossCover Home menu uses its full name.
- Hardcover account settings show connection state, confirm account removal, and restore the reader's Hardcover menu after authentication from a book.
- Improved Hardcover setup and reading updates with a local web portal, explicit offline queueing, and edition-aware progress sync.
- Hardcover library and reader screens now respect the shared safe area, and queued progress is marked in the reader menu.
- Hardcover authentication transport now matches the established `main` implementation for compatibility.
- Hardcover screens now follow the existing reader summary and themed list layouts, with author/status subtitles and a separate queued-sync message.

### Fixed
- Windows builds now apply the configured version globally so boot and Settings cannot fall back to "dev" when source-local build middleware is bypassed.
- Boot and Settings now display the actual build version instead of a separate hardcoded CrossCover version.
- Normal X3/X4 builds use the version configured in the project for the displayed version and versioned firmware filename, without requiring a release environment variable.
- Hardcover now distinguishes queued progress from the current reading position, uses compact result controls, and shows structured book-link confirmation details.
- Hardcover account setup hides unavailable actions, queued-change removal names the selected value, and rating choices contain only working half-star values.
- Hardcover preserves GraphQL error messages and rejects empty mutation acknowledgements instead of reporting success.
- LibGen retries the failed search or download, preserves the search text, and offers a new search from results.
- Completed LibGen downloads remain visible with their saved path and an Open action; selecting the same result again does not create a duplicate copy.
- Sending Hardcover updates from a book now saves the reading position and uses a minimal network boot, freeing the reader before TLS requests and returning to the book on exit.
- Hardcover sync no longer briefly shows an empty "OK" error screen before Wi-Fi; retries reconnect when needed, cancelled book matching retains the visible queue, and request failures remain visible instead of being overwritten by a reload.
- Hardcover progress does not fall back to a generic book page count when the active reading edition has no page count.
- A failed Hardcover progress update no longer prevents independent ratings or updates for other books; connection, authentication and storage failures preserve the remaining queue.
- Rating a Hardcover book preserves its reading status, and successful sync screens no longer show selection controls without selectable actions.
- Marking a Hardcover book as read no longer forces 100% progress; unchanged actions are not queued again, and confirmed state is saved together with queue acknowledgements.
- Hardcover sync and queued-update feedback now use one screen state and a persistent result line, preventing overlapping notifications and redundant display refreshes.
- Hardcover mutation-level failures no longer count as successful updates.
- ISBN linking now resolves a specific edition so progress uses its own page count; manual relinking clears stale edition metadata.
- Hardcover portal key changes are accepted only from the device's local origin and the key is never returned to the browser.

## [v1.6.1-crosscover.1] - 2026-10-07

### Added

- Integrated the CrossInk v1.6.1 library, reader drawer, scalable-font, reading-statistics, status-bar, and navigation improvements.
- Added the v1.6.1 book-library indexing, search, metadata sorting, and direct-access options while retaining CrossCover provider access.

### Changed

- Updated the firmware baseline and displayed version to CrossInk v1.6.1 / CrossCover 1.6.1-crosscover.1.
- Adapted CrossCover's Hardcover reader action to the new EPUB reader drawer.
- LibGen download progress redraws at most once per second between completion updates, reducing display work during transfers.
- Moved the reader's Hardcover menu to Location, immediately after Sync Progress on button devices.
- Removed automatic GitHub CI checks for documentation, formatting, static analysis, and pull-request firmware builds.

### Fixed
- Retained CrossCover Home, settings, and reader integrations alongside the new upstream activity structure.
- Retained CrossCover branding in the device UI, documentation, and crash diagnostics.
- Hide the battery status bar during LibGen downloads to avoid distracting battery-percentage changes on each progress refresh.
- Normalize small LibGen cover thumbnails to grayscale JPEGs instead of passing through unsupported source JPEG layouts.
- Hardcover authentication now starts from the minimal network boot to free memory for its TLS connection.
- LibGen downloads now use a unique filename and are published only after a complete download, preserving existing books.
- Hardcover progress is no longer sent as a page count when the linked edition has no page count.
- Hardcover credentials and book links now use recoverable atomic writes; unreadable link data is preserved instead of replaced.
- LibGen search responses are bounded to the device limit, and visible results appear before their thumbnails load.
- LibGen cover responses are converted to JPEG thumbnails before the device downloads them.
- Windows firmware builds no longer register conflicting compile actions when adding build version information.
- SdFat build patches now apply on Windows when Git checks out patch files with CRLF line endings.

## [v1.6.0-crosscover.2] - 2026-10-03

### Changed

- Replaced the shadow-library backend with LibGen (`https://libgen.li`) for book search and downloads.
- Updated CrossCover documentation and user-facing labels to describe the LibGen integration.
- Aligned LibGen results with the Recent Books cover style: up to three full-size covers per page, aligned titles and separate metadata lines, with an outline for selection.
- Added page-position dots to LibGen search results.
- LibGen search results now include EPUB files only.

### Fixed
- LibGen downloads now follow the `ads.php` → `get.php` → CDN redirect chain directly from the device.
- Old cached LibGen cover thumbnails with outdated dimensions are regenerated to match the results layout.
- LibGen search now accepts result links with extra query parameters.
- Valid searches with no matching books now show a no-results message instead of a search failure.
- LibGen cover proxy now supports standard and fiction cover paths, fixing missing covers for regular catalog entries.
- Updated the firmware display version to v1.6.0-crosscover.2.

## [v1.6.0-crosscover.1] - 2026-09-24

### Added

- Integrated the CrossInk v1.6.0 reader, EPUB layout, navigation, font, storage, input, and UI improvements.
- Added the inherited v1.6.0 stable-page and percentage navigation improvements where supported by the book format.
- Added the inherited file rename flow while preserving reading data.

### Changed

- Updated the firmware and FreeInk SDK baseline to CrossInk v1.6.0 while preserving CrossCover branding, Hardcover, and Anna's Archive integration points.
- CrossCover releases now publish only the hardware-tested X3/X4 firmware; other inherited device environments remain available for unofficial local builds.
- Documented Anna's Archive as temporarily unavailable because its upstream browser challenge blocks the public relay.

### Fixed
- Restored CrossCover Home, reader, and Settings hooks on the v1.6.0 activity and UI APIs.
- Retained upstream v1.6.0 memory, rendering, dictionary, OPDS, clipping, font, storage, and input fixes.

## [v1.5.0-crosscover.1] - 2026-08-11

### Added

- CrossInk v1.5.0 reader, dictionary, font, networking, nearby-transfer, and UI improvements.
- CrossCover Hardcover integration and Anna’s Archive search/download support remain available in the release build.

### Changed

- Updated the firmware base to the CrossInk v1.5.0 architecture and X3/X4 functionality.
- Anna’s Archive search now uses bounded response storage and the WOLFSSL transport to reduce peak heap use on ESP32-C3.
- CrossCover branding, release metadata, and inherited dictionary documentation now follow the v1.5 upstream layout.

### Fixed
- Opening Settings no longer aborts when the dictionary registry is populated.
- Anna’s Archive search now rejects oversized responses instead of allowing an unbounded allocation to abort the device.
- Anna’s Archive result metadata now separates author, size, and download count clearly.
- Removed obsolete pre-v1.5 dictionary implementation files that could conflict with the CrossInk v1.5 dictionary pipeline.

## [v1.4.0-crosscover.3] - 2026-07-23

### Added

- Anna’s Archive search and EPUB downloads from the Home menu, using a bounded streaming parser for low-memory devices.
- Persistent Anna’s Archive download-folder selection under Settings.

### Changed

- CrossCover Home menu grouping for Hardcover and Anna’s Archive.

### Fixed
- Hardcover TLS requests now synchronize the system clock without requiring an available RTC.
- Restored the Hardcover action menu inside the EPUB reader.
- Removed the misleading selected marker from the CrossCover provider menu.
- Restored CrossCover as the default device name on X3/X4 hardware.
- Restored Hardcover setup and Anna’s Archive download-folder entries in System settings.

## [v1.4.0-crosscover.2] - 2026-07-16

### Fixed
- Hardcover book search results now remain in the relevance order returned by Hardcover.
- Dictionary lookup no longer reports that an English-Bulgarian dictionary is required.
- Settings can now be highlighted and opened from the default home menu.

### Changed

- Dictionary selection now opens as a popup when multiple dictionaries are available.
- Added `build.cmd` to build the default firmware with PlatformIO's Python 3.11 environment.

## [v1.4.0-crosscover.1] - 2026-07-15

### Added

- Offline dictionary lookup from the EPUB reader using user-provided StarDict files.
- Dictionary selection under Reader settings, with automatic discovery of dictionaries on the SD card.
- Automatic `.qidx` sidecar indexing for faster repeated dictionary lookups.

### Changed

- Dictionary definitions are cleaned and spaced before display, including common StarDict markup.

## [v1.4.0] - 2026-07-10

### Added

- Dashboard UI theme for the Home screen, showing the current book cover and reading stats.
- Nearby Position Sync for sending or applying the current EPUB position between two CrossInk devices over ESP-NOW.
- Web EPUB optimizer support for CrossInk location metadata, so optimized EPUBs can keep better progress and stable page numbers.
- Reading Stats support for XTC and XTCH books, including reader menus, Home and sleep screen stats, mark finished, delete stats, and preserving stats when clearing book caches.
- Web file manager image previews, so PNG, JPEG, BMP, GIF, and WebP files can be viewed inline before downloading.

### Changed

- Large EPUBs, SD-card font-heavy books, and cover thumbnails now open, index, and generate more reliably under low-memory conditions.
- Home and sleep screens now load more cover and thumbnail data only when needed, reducing reader startup work and reusing cached cover data where possible.
- Built-in reader font choices have been reduced to Lexend Deca and Bitter, reducing firmware size while keeping fallback glyph coverage.

### Removed

- Teensy firmware builds are no longer produced for releases or release candidates.

### Fixed
- Hardcover Library now labels its normal action `Reload`, labels pending updates `Sync`, and keeps the sync result visible after reloading the library.
- EPUB render-mode and Safe Mode toast messages now clear reliably, even when the reader is low on memory.
- EPUB Reading Stats no longer drops unsaved page-turn counts after viewing the stats screen mid-session.
- KOSync is more reliable with many SD-card fonts installed, reducing low-memory failures during secure sync requests and uploads.
- Web file manager actions now handle filenames with special characters safely and reject unsafe rename characters before saving.
- Auto Turn interval settings and related action prompts opened from long-press shortcuts now stay open after releasing the shortcut button.
- EPUB footnote previews no longer show clipped status-bar labels or misleading reader progress indicators, and clipping selection now works from footnote previews.
- Font selection no longer reopens the font preview after choosing a font.
- EPUB chapters with stale publisher style data now rebuild it instead of opening without the book's styling.
- Large SD-card font EPUBs no longer overlap characters after font or line-spacing changes, and clipping selection can fall back to a built-in UI font when needed.
- EPUB cover and thumbnail generation is more reliable with custom SD-card fonts selected and optimized books under low-memory conditions.
- Web EPUB optimizer now preserves more PNG and SVG artwork on-device, including transparent PNGs, dividers, and images in malformed or XML-declared chapters.
- Unsupported SVG images in EPUB chapters are now skipped silently instead of triggering low-memory image warnings.
- Nearby Position Sync now silently restarts back into the reader after using ESP-NOW, matching other WiFi sync flows and reducing post-sync memory fragmentation.
- EPUB page cache loading now uses fewer small heap allocations, reducing fragmentation-related reader failures.
- EPUB grayscale page turns on X3 now use the grayscale-aware display base, reducing the moment where new text appears too dark before the anti-aliased overlay finishes.
- EPUB chapters with many inline anchors, footnote links, malformed XHTML, large publisher styles, or SD-card fonts are less likely to fail or get stuck on the indexing screen.
- EPUB opening and image rendering now recover from more low-memory conditions instead of rebooting, including landscape image pages and books that need lighter render modes.
- EPUB clipping selection now follows right-to-left line order when selecting Hebrew and other RTL text.
- Lyra Carousel no longer shows a blank carousel after returning from WiFi-related File Transfer screens and moving between the menu row and book row.
- Generated SD-card font packages now include the same core glyph coverage as built-in reader fonts.
- Manage Fonts no longer crashes while loading or reloading large SD-card font lists.
- Minimal Home no longer swaps to another recent book when returning from Settings when Back button is mapped to the first button.
- Cancelling a font download now stops on the first Cancel button press instead of needing several presses.
- The `Inverted` sleep cover filter now keeps book covers unchanged on Minimal and Dashboard sleep screens while switching the background to white.
- Rare EPUB open or thumbnail crashes during ZIP decompression are fixed.

## [v1.3.4] - 2026-06-24

### Added

- File Browser now indexes large SD-card folders so directories with many books can be browsed without loading every filename into memory at once.
- EPUB text clipping with saved highlights, clipping lists, and Kindle-style `/My Clippings.txt` export.
- `Create Clipping` is now available as a reader shortcut for short/long Power, long-press Menu, and long-press Back actions.
- Per-book EPUB options for font, layout, styling, reading aids, and render modes, including `CrossInk Default`, `Balanced`, and `Light` modes for difficult books.
- Arena allocator (`lib/Memory/Arena.h`) for burst-then-discard allocation patterns - reduces heap fragmentation during EPUB parsing and page layout over long reading sessions.
- Optimized EPUBs now store location metadata at `META-INF/x-locations.json`.
- X3 SD-card writes now use the RTC for file timestamps when the clock is available.

### Changed

- The EPUB reader menu now splits the growing menu into 3 screens, labels per-book settings as `Book Options`, and avoids showing duplicate `Orientation` controls.
- The `Inverted` sleep cover filter now flips Minimal and Reading Stats sleep screens to black text on a white background.

### Fixed
- Calibre Wireless transfer status no longer stacks the last received-file message on top of the upload percentage.
- X3 Tilt Direction now labels left/right choices as `Left-Right` and `Right-Left`, with existing left/right preferences migrated to keep the same physical tilt behavior.
- EPUB layout now honors publisher page-break CSS, avoids stretching justified spaces before closing punctuation, and keeps large CSS rule sets in a smaller disk-backed lookup cache.
- EPUB first-open conversion now uses more compact OPF manifest lookups and streams cover-wrapper parsing to avoid large temporary heap buffers on books with huge manifests.
- EPUB chapters that run out of memory now retry with `Balanced`, `Light`, and final `Safe Mode` rendering before showing an error, apply the same fallbacks during next-chapter pre-indexing, and let book action menus reset a book's reader settings if Safe Mode still cannot open it.
- EPUB reader font-size changes now restore the current chapter position by content instead of jumping far backward after re-indexing.
- Reading Stats now use the reader's last live book time-left estimate instead of showing a separate fallback estimate.
- Per-book reading stats now migrate compatible legacy `stats.bin` files into the `stats_v5.bin` flow instead of resetting when only the old filename exists.
- Lyra Carousel Home menu rendering now avoids extra label allocations that could crash builds under low memory.
- Lyra Carousel Home cover refresh no longer risks a reboot when memory is tight after returning to or selecting a recent book.
- EPUB image-heavy chapters no longer risk a reboot while saving their reading cache under low memory.
- TXT readers now stay open when pressing a page-turn button at the end of the file.
- Long-press reader shortcuts that open another screen no longer close or confirm it again when releasing the shortcut button.
- RoundedRaff's header battery icon and percentage now sit lower to avoid clipping at the top edge.
- Lyra Carousel now keeps the Home header current when rendering the menu or restoring cached carousel frames, preventing stale battery and clock values while navigating between books.
- Web file manager multi-delete now handles larger selections without failing after a small batch.
- Portuguese EPUBs now use Portuguese hyphenation rules instead of leaving long words unhyphenated when Hyphenation is enabled.
- Progressive JPEG EPUB covers now render more smoothly in generated cover and thumbnail BMP assets.
- EPUB section layout now flushes long text runs earlier when Bionic Reading or Guide Dots are enabled, reducing low-memory failures on difficult books.
- Footnotes in EPUBs with very large shared notes sections no longer cause long stalls when opened.
- Firmware updates now follow GitHub asset redirects before streaming the install.
- Tiled grayscale rendering now serializes display transfers on the shared SPI bus to avoid display glitches during SD activity.

## [v1.3.3] - 2026-06-13

### Added

- `File Browser Display` in `Settings > System > Files & Cache` for choosing one-line or two-line file browser rows across all themes, while preserving Minimal users' existing two-line display on upgrade.
- `Hide File Extension` in `Settings > System > Files & Cache` for expanding file-browser filenames by hiding the right-side extension label.
- Device Name in Settings > System > Device for customizing the KOReader Sync and Nearby Stats Sync device label.
- Additional shortcut options and new ability to add custom shortcuts for Long-press Back Action.
- Delete Reading Stats actions in the EPUB reader and book action menus for clearing one book's stats without deleting its cache.

### Changed

- CrossInk settings now save to `/.crosspoint/crossink-settings.json`, with a one-time fallback migration from `/.crosspoint/settings.json`, so switching between firmware builds is less likely to reset preferences.
- The X3 clock visibility setting is now phrased as `Hide Clock`, with existing `Show Clock` preferences migrated to the matching hide behavior.

### Fixed
- RoundedRaff's date shown in settings now sits lower on X3 devices instead of overlapping the battery.
- Clear Bookmark List now asks for confirmation before deleting a book's bookmarks.
- Clear Reading Cache now preserves per-book reading stats while continuing to leave all-time reading stats untouched.
- Moving finished EPUBs to `/Read` now consistently preserves reading progress, per-book stats, bookmarks, and resume state.
- Book settings option lists now return to the submenu they were opened from when pressing Back.
- Lyra Carousel now refreshes its cached Home icon row after OPDS, Reading Stats, or Bookmarks icons appear or disappear.
- KOReader Sync failure screens now wrap long error messages and shut down WiFi cleanly before returning to the book.
- Sleep Screen > Cover now generates the current book cover on demand instead of falling back to the dark sleep screen when the setting is changed after opening a book.
- File Browser now previews PNG images instead of trying to open them as EPUBs, and hides common macOS and Windows metadata files.
- File Browser now refreshes immediately after falling back to the root folder from a stale saved path.
- File Browser now stops loading oversized folders before low memory can crash the device and shows a memory error instead.
- TXT reader long-press Power page turns now work when Long Power Button is set to Page Turn.
- SD-card font read failures no longer risk a reboot while cleaning up the failed file read.
- Page Overlay sleep screens no longer force EPUB chapters to re-index after waking.
- Page Overlay sleep screens now use the current screen as the overlay background outside the reader instead of trying to rebuild a stale book page.

## [v1.3.2] - 2026-06-10

### Added

- Current date in the top-right Settings header on X3 devices.
- Dark Reader Mode for EPUB and TXT reading screens, plus shortcut actions for the power button and front-button long press.
- File Browser long-press folder action for choosing a custom sleep-image folder instead of only `/.sleep` or `/sleep`.
- Expanded X3 Reading Stats, including streaks, time charts, editable dates, all-time backups, reset controls, an idle-time threshold, and the `Minimal Stats` sleep screen.
- `Reset Reading Pace` in the EPUB reader menu when Time Left is enabled, for clearing only the time-left pace estimate while keeping book reading stats.

### Changed

- Display, Reader, and Controls settings now open list menus instead of cycling through options one by one.
- Reading time and time-left pace tracking now ignore page intervals longer than the configured idle-time threshold.
- Web portal pages now use shared templates, stylesheet, and logo assets, reducing on-device page size and improving browser caching.
- Already-cached EPUBs now open directly to the first page without an extra book-loading popup refresh.
- Reader font-size choices now show point sizes like `10 pt` instead of names like `Tiny`.

### Fixed
- Inverted reader menus now honor orientation-aware side-button navigation.
- EPUB book time-left estimates now wait for more session pace samples and use a progress-based floor after pace data exists, reducing swings from unusually short or long pages.
- Deleting an EPUB book cache now preserves that book's reading stats and pace data.
- X3 clock settings now have clearer UTC offset editing, and `Sync Date/Time` can use saved WiFi networks automatically.
- Home, Lyra Carousel, WiFi setup, and SD-card font flows now release memory more aggressively to avoid freezes or crashes on constrained builds.
- Vietnamese settings labels no longer show replacement diamonds after generated translation offsets shifted.
- KOReader Sync now lands correctly at chapter starts and shows more specific connection guidance.
- EPUB bookmarks saved under the old unstable path hash now show up again, including for books moved to `/Read`.
- SD-card font downloads now use versioned direct S3-hosted HTTP endpoints with CRC validation, avoiding GitHub release redirects and ESP32-C3 TLS stalls when loading the font catalog.
- EPUB text blocks now keep the book's alignment style when an inline image appears before the text.

## [v1.3.1] - 2026-05-28

### Added

- EPUB reading-position improvements, including bookmark anchors, bookmark preview snippets, and optional chapter/book time-left estimates.
- Nearby Reading Stats sync with separate totals for this device and all synced CrossInk readers.
- Per-server OPDS filename settings so downloaded books can use either Author - Title or Title - Author.
- EPUB render heap diagnostics that include the largest allocatable block, not just total free heap.

### Changed

- Moved the X3 reader clock into a new top-centered status bar and moved clock settings to Settings > System > Device.
- Reworked Display, Reader, Controls, in-reader options, and larger System settings groups so related options open as submenus.
- Improved OPDS and font download responsiveness by reducing progress-update overhead and temporarily disabling WiFi power saving during transfers.
- Book selection now shows a loading popup before EPUB indexing or cache loading begins.
- Delayed the automatic finished-book prompt until the reader leaves the chapter where they reach 99%.

### Fixed
- WiFi settings screen now keeps the displayed MAC address consistent with the router-visible WiFi address.
- Reader UI issues with inverted menu button hints, Lyra Carousel popups, and Auto Page Turn interval persistence.
- Web uploads and KOReader Sync progress saves now preserve progress, stats, settings, and valid resume data for refreshed book files.
- OPDS low-memory handling now shows a specific parser-buffer memory message and releases SD-card fonts before catalog loading.
- EPUB cache, CSS, table, SD-card font, and allocation failure paths now recover, retry, or stop cleanly under low memory instead of opening unstyled pages, failing unnecessarily, or risking a reboot.
- EPUB text with invisible word-joiner characters no longer shows replacement diamonds for missing font glyphs.
- Clarified the low-memory EPUB image warning so it says some or all images may be missing.

## [v1.3.0] - 2026-05-21

### Added

- Back/Cancel support while downloading books from OPDS catalogs.
- Recent Books long-press menu in both List and Grid views with delete, cache delete, completion, and remove-from-recents actions.
- Minimal sleep screen option that shows the current book cover and reading progress on a dark background.
- More detailed WiFi connection debug logs for scans, selected networks, status changes, disconnect reasons, and timeouts.
- 9pt `Itty Bitty` reader font size, plus build flags for omitting Itty Bitty and Large reader font assets in size-constrained firmware variants.
- In-reader confirmation message when a shortcut turns tilt-to-turn on or off.

### Fixed
- WiFi and OPDS connection-flow edge cases: manual Settings connections now show the connected status before continuing, copied or corrupted saved-password files are rejected before use, OPDS retries show loading before requests, and large OPDS feeds fail safely under low memory instead of rebooting.
- Reader and Home UI polish issues, including landscape status-bar settings, missing Vietnamese labels, File Browser and Lyra Carousel icon alignment, cover thumbnail artifacts, and duplicate Home progress/stat loading.
- EPUB cache and low-memory handling now use stable cache folder keys, migrate older cache folders where possible, rebuild stale section caches, lay out very long text blocks earlier, stream table fallback content when heap is tight, and clarify the warning text.
- Sleep-entry, network, and SD-card font download reliability improvements: cached sleep-screen assets are reused, OPDS pages idle normally after load, the X3 tilt sensor sleeps outside the reader, WiFi power saving is disabled during transfers, WebDAV stack usage is lower, longer stalls are tolerated, interrupted font files are retried, and active reader fonts are freed when needed.
- Remaining reader service edge cases, including an XTC chapter selector crash on memory-constrained builds, SD-card font size selection, SD-card font-size shortcuts skipping manually installed sizes, and KOReader Sync login compatibility with self-hosted servers that return valid JSON on success.

### Changed

- Modified upstream "page-as-sleep" behavior into a new `Sleep Screen > Quick Resume` option, which also keeps `Quick Resume on Timeout` on, and renamed the timeout-only toggle.
- Improved reader and browser menu behavior by moving the Footnotes shortcut above Select Chapter, wrapping long book titles in action menus, and reducing progress-screen repaint work during OPDS and SD font downloads.

## [v1.2.11.1] - 2026-05-15

### Changed

- Removed Medium font size from `xlarge` build to get it below the size limit

### Fixed
- Lyra Carousel is now included by activating the build flag `DCROSSINK_ENABLE_LYRA_CAROUSEL=1`

---

## [v1.2.11] - 2026-05-14

### Added

- New personal theme: "Minimal"
- Custom sleep timer picker so `Time to Sleep` can be set from 1 to 30 minutes instead of cycling fixed presets.
- In-reader Controls shortcut for customizing buttons without leaving the book.
- Bookmark cleanup shortcuts: hold Select on a bookmark to delete it, or hold Open on a book in Bookmarks to clear that book's bookmark list.
- Confirmation message after deleting a book's cache from the reader or File Browser.
- File Browser long-press action for deleting an EPUB or XTC book's cache.
- Downloaded-font size range setting so SD-card fonts can use compact, default, or large point-size sets.
- File Browser long-press action for marking EPUB books as finished or unfinished.

### Changed

- Hardened deep sleep entry by shutting WiFi down before waiting for the power button to be released.
- Raised the web file-transfer filename limit from 100 to 150 bytes so longer uploaded filenames are preserved.
- Made the in-reader Reader Options menu include the same Reader settings and actions as Settings > Reader.
- Split SD-card font descriptions and supported languages into separate lines in the font download screen.

### Fixed
- Inline EPUB images no longer disappear in landscape when their bottom edge slightly overlaps the screen margin.
- Reduced unnecessary low-memory image suppression for JPEG-heavy EPUB chapters and added CSS heap diagnostics during chapter rebuilds.
- Allowed wider inline JPEG images in EPUBs to render when they still fit the total pixel and heap safety limits.
- SD-card font picker no longer reopens immediately after selecting a font from Settings > Reader > Font Family.
- In-reader font-size changes now work for SD-card fonts.
- In-reader SD-card font changes now rebuild the current EPUB page layout consistently.

## [v1.2.10] - 2026-05-11

### Added

- `Recent Books View` setting so the dedicated Recent Books screen can switch between the classic list and a 3x3 cover grid.
- More flexible reader controls, including orientation-aware front/side button settings, nav-only or all-button front inversion, tilt page turn shortcuts, and side-button long-press rotation actions.
- Per-session auto page turn interval picker with values from 5 to 120 seconds.
- File Browser Home/Back long-press action for toggling hidden files and folders.
- EPUB rendering and diagnostics improvements, including visible `<hr>` separators and heap logs around section rebuilds, image extraction, page serialization, and sleep-cache rebuilds.
- Reader font coverage for block redactions, black-square ornaments, Greek category letters, and turned-comma punctuation (PR #104).
- Simulator tools for testing sleep/wake behavior and smoke-testing common screens and EPUB reader menus.

### Changed

- Reduced Controls settings section spacing so the grouped controls fit better on X3 screens.
- Made front reader long-press actions trigger when the hold delay is reached while normal page turns still trigger on release.
- Used the fast EPUB spine/TOC indexing path for books with 300+ spine entries so heavily split books build `book.bin` faster on first open.
- Allowed the web file manager and WebDAV to browse dot-prefixed hidden files when hidden files are enabled, matching the device file browser.

### Fixed
- Reader button and shortcut behavior, including X3 power-button wake filtering, folder delete long-press timing, and WiFi scan/connect screens that could not be exited while work was in progress.
- RoundedRaff home-menu, keyboard, and button-hint rendering issues so Settings remains reachable and compact labels no longer overlap or disappear.
- Font and glyph handling now reduces persistent SD-card font advance-cache memory, releases optional font caches before image extraction only when heap is tight, and shows a visible replacement symbol when compact UI fonts lack `U+FFFD`.
- KOReader Sync authentication diagnostics and an in-reader sync crash, including clearer handling when a server or proxy returns non-JSON content.
- EPUB text rendering for redactions, whitespace-only XHTML text nodes, simple black CSS span backgrounds, list bullets in `<li><p>...</p></li>` items, and very long base64-like text runs.
- EPUB image, thumbnail, and section-rebuild stability so image-heavy chapters use less temporary memory, scale images more reliably, avoid stale dimensions, and suppress optional image work earlier under heap pressure.
- EPUB low-memory and cache safety now skips optional next-chapter indexing and sleep-page cache rebuilds when heap is tight, fails safely with a malformed-book warning and Home exit path, rebuilds incompatible fork-written caches, and handles low-memory CSS parsing, truncated SD writes, invalid serialized strings, and failed temp-cache promotion.
- Home no longer crashes after clearing reading cache when the source EPUB cache is missing.
- Reader prewarm behavior now skips image decoding, keeps mixed-style font glyphs cached together, and avoids section rebuilds for render-quality-only option changes.
- Concurrent render/storage crashes are avoided by serializing `GfxRenderer` scratch-buffer access, shared SPI bus access, and failed SPI lock cleanup.
- Recent Books, EPUB/XTC thumbnail caches, deleted-folder metadata, and XTC cover scaling now keep cached book data in sync and grid covers fill their slots correctly.
- Simulator build configuration now lets SDL2 and simulator-provided network/OTA shims compile cleanly.

---

## [v1.2.9.1] - 2026-05-03

### Changed

- Cleaned up EPUB table rendering by removing synthetic row/cell labels and defaulting table cells to readable left alignment
- Allow simple EPUB tables with full-width note rows so a single `colspan` cell spanning the whole table no longer forces the entire table back to paragraph fallback

### Fixed
- Power-button shortcut conflicts outside the reader so reader-only actions fall back to `Confirm` while Sleep, Refresh, Screenshot, Sync Progress, and File Transfer remain real power actions.
- Potential crash when using `Go to %` in EPUBs.
- Potential crash when entering sleep with Page Overlay enabled if the cached EPUB page data is invalid.
