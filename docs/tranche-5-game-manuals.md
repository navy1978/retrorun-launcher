# Tranche 5 — game manuals

Status: provider/local/cache/settings/consent/async architecture implemented in
source, with native/ARM tests and an on-demand Poppler test adapter. See
[implementation, security and current limits](manuals.md). No developer credentials
are available; live ScreenScraper acceptance, broader decoder coverage and a
consolidated image remain pending. Original requirements follow.

## Ownership and integration

Inspect the Game/metadata model, ROM paths and existing identities, settings,
context menu/modals/input, ServiceJob, libcurl, pugixml, filesystem/download/cache
utilities, semantic theme tokens and independent CMake/OS packages before code.
Report concrete integration files/interfaces before implementation.

The SDL launcher owns the Manual action, presentation, consent/settings controls
and viewer input. Backend components own identification, provider/API rules,
HTTP, validation and cache persistence. Reuse the existing on-demand asynchronous
service architecture, cancellation and bounded progress/error replies; no new
resident broker or heavy framework.

Introduce a provider boundary equivalent to ManualProvider::findManual,
downloadManual, isAvailable and getProviderName. Implement LocalManualProvider
and ScreenScraperManualProvider. Keep future providers/proxy replacement possible
without exposing ScreenScraper details to UI. Do not implement other providers
or a RetroRun server/proxy now. Do not modify RetroRun runtime unless inspection
shows a concrete architectural need.

## Flow and offline behavior

Game context menu -> MANUAL -> local/cache lookup -> open immediately if valid.
Only if missing and online enabled/available: identify, find the best manual,
request first-use consent if needed, download/validate/cache, then open.

Inspect current ROM/metadata conventions before finalizing local paths. Support
sensible per-system `manuals/<ROM stem>.pdf`, ROM filename, normalized game name
and existing stable game ID where available. Avoid guessing an ambiguous match.
Local lookup must work offline without ScreenScraper credentials or account.

## ScreenScraper and credentials

ScreenScraper Web API v2 is the intended primary online provider. Before coding
API details, verify endpoints, fields, query parameters, language/region codes
and error codes against current official documentation. If unavailable, isolate
uncertainties instead of inventing API details. Confirm anonymous-use policies,
rate/access restrictions and intended open-source redistribution with the provider
before release.

Developer/application credentials: devid, devpassword, softname. Optional user
credentials: ssid, sspassword. The normal user flow must not require an account.
A build without developer credentials must remain fully usable; isAvailable is
false and UI says the online manual service is not configured in this build.
Do not use fake production credentials or perform real credential-dependent tests.

One centralized ScreenScraperCredentials abstraction obtains optional release-build
injection, conceptually RETRORUN_SS_DEVID, RETRORUN_SS_DEVPASSWORD and
RETRORUN_SS_SOFTNAME. Official release configuration supplies them later; changing
secrets must not require provider/UI changes. Never commit real secrets, generated
secret headers, tokens or passwords. Prepare optional lightweight obfuscation
behind that boundary, not a custom cryptosystem.

Required documentation statement:

> ScreenScraper developer credentials embedded in a client application cannot be
> considered cryptographically secret. Build-time injection and optional
> obfuscation are intended to avoid accidental disclosure and trivial extraction,
> not to provide strong secret protection.

Prepare optional personal-account model/backend support using the safest existing
OS storage mechanism. Reuse current input/settings if clean; otherwise document a
UI hook. Never log passwords or full authenticated URLs. Use sanitized operation/
HTTP-status logging and redact devpassword/sspassword. Credentials and rotation
must remain centralized.

## Languages and cache

Functional preferences: online ON/OFF, preferred language, fallback language,
provider, optional account status/configuration, and View legal notice. Do not
expose controls without working support. Use launcher language as a sensible
initial preference; never hard-code Italian globally.

Keep deterministic selection independent of networking: preferred language,
preferred region, fallback language, Europe/English, then any available manual.
Exact provider language/region mapping remains subject to official verification.

Cache downloads persistently using safe stable filenames derived from existing
identity/hash when available. Check valid local/cache data before any network
request; do not re-download an existing valid cached PDF unnecessarily. Retain
minimal provenance. Download to a temporary file, validate response/PDF and size,
then atomically publish. Cancellation/failure must never leave a valid-looking
cache entry or overwrite a good cached file.

## First online-use notice

Only before the first actual online download, show a localized information dialog
with Cancel as the safe default and Continue. Never show it for local PDFs.
Persist `manualsLegalNoticeVersion = 1` with existing atomic settings only after
Continue. A future notice version can require renewed display; View remains
available in settings. This notice does not remove copyright obligations.

Initial wording supplied by the maintainer:

GAME MANUALS

Game manuals may be protected by copyright.

RetroRun OS does not include or host copyrighted game manuals. Online manuals may
be retrieved from independent third-party services.

Please ensure that you are authorized to access these materials under the laws
applicable to you.

RetroRun OS is not affiliated with or endorsed by the original game publishers.

CANCEL / CONTINUE

## Async operation, errors and viewer

Reuse asynchronous jobs. Show a lightweight downloading state and progress where
available; B cancels where supported. No per-frame scans, HTTP requests, repeated
metadata/PDF parsing, threads, allocations or unnecessary texture rebuilding.

Map offline/DNS/timeout, service unavailability, absent credentials, temporary
anonymous restrictions, rate limiting, unknown game, absent/manual-language
mismatch, HTTP failure, malformed responses and bad/empty/interrupted PDF downloads
to friendly localized statuses. Detailed sanitized logs may retain diagnostics.
No raw authenticated URLs or provider XML errors in normal UI.

Inspect available PDF/document support first. Isolate ManualViewer from providers
and downloads. Integrate a proven lightweight renderer if available; otherwise
provide the interface/open path and state precisely that actual PDF rendering
remains pending. Do not add a large PDF framework without justification.
Expected controls: Up/Down scroll, L1/R1 pages, A zoom, B back, optional START menu.
Use existing modal ownership and preserve the underlying selection/scroll state.

Keep 640x480 readable. Use semantic red focus, gold configured/enabled/progress,
white primary and grey secondary/disabled; never show an enabled check for OFF.

## Implementation and acceptance

1. Inspect/report integration points.
2. Provider abstraction and independent local lookup.
3. Cache and settings/configuration.
4. Verified ScreenScraper adapter and centralized optional credentials.
5. Versioned notice and game/settings UI.
6. Async progress, cancellation and friendly errors.
7. ManualViewer integration or explicit supported open-path boundary.
8. Tests, documentation and complete final report.

Required cases: local found/missing; no developer credentials; online disabled;
notice absent/accepted; offline/DNS/timeout; game unknown; game without manual;
cache hit; interrupted/failed download; good cache preserved; language/region
priority; no credential leakage in logs; responsive/cancellable UI and readable
640x480 layout. Mock responses at provider/transport boundaries; no fake production
credentials. Do not claim real API acceptance without real authorized credentials.

Final report must enumerate created/modified files, provider architecture/local
lookup/cache, API and credential injection/optional account/rotation, legal notice,
language selection, async errors/sanitization, viewer status, actual tests and all
remaining credential-dependent checks/provider-policy questions.

No automatic commits or pushes.
