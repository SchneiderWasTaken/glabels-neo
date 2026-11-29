# Changelog

All notable changes to **gLabels Neo** are documented here.
gLabels Neo is an independent fork of [gLabels](https://github.com/j-evins/glabels-qt) (base commit `37901c1`, 2026-09-29). See [docs/CHANGES-FROM-UPSTREAM.md](docs/CHANGES-FROM-UPSTREAM.md) for the GPLv3 §5(a) modification notice.

## [Unreleased]

### Added
- **Legacy merge formats in the saved File data source** ([#46](https://github.com/SchneiderWasTaken/glabels-neo/pull/46)): JSON, JSON Lines, colon-separated, and header-less CSV/TSV/colon files (including `;`-delimited header-less CSV) with exact-label format filters and format-mismatch error reporting.
- **Website & documentation refresh**: Updated `glabelsneo.johnschneider.dev` landing page, template page instructions, FAQ/JSON-LD, privacy policy notes, `README.md`, `docs/ROADMAP.md`, `docs/CHANGES-FROM-UPSTREAM.md`, `docs/FILL-AND-DEPLOY.md`, and `docs/UX-DATA-WORKFLOW-SPEC.md`.

### Changed
- **Recaptured Print-tab screenshots** ([#46](https://github.com/SchneiderWasTaken/glabels-neo/pull/46)): Regenerated `docs/assets/readme/fill-{light,dark}.png` and `site/assets/img/fill-{light,dark}.webp` from the unified Print tab via `GLABELS_README_SHOTS` in `TestUiStates`.

### Removed
- **Removed unreachable legacy pages** ([#46](https://github.com/SchneiderWasTaken/glabels-neo/pull/46)): Deleted dead `MergeView` and `PrintView` sources and `.ui` files (Zebra/ZPL pipeline untouched).

## [v1.9.0] - 2026-11-28

### Added
- **Designer `Object | Data` Content panel** ([#45](https://github.com/SchneiderWasTaken/glabels-neo/pull/45)): Auto-follows selection, shows an `"N to map"` badge, sorts `"Needs a column"` first with editable/clearable/resettable mappings, adds unified `Home → Connect` menu, double-click/right-click insert, drag token pills, plain drop to replace / `Shift+drop` to insert, row preview on by default with `Ctrl+Alt+Left/Right` stepping, and canvas overlays for unmapped fields and invalid barcodes.
- **Saved `File` external data source** ([#45](https://github.com/SchneiderWasTaken/glabels-neo/pull/45)): CSV/TSV/Excel imports persist in `.glabels` (relative paths when inside the label folder), re-read on open, show inline missing-file errors, and auto-detect `;` and `|` delimiters.
- **Print workflow safeguards** ([#45](https://github.com/SchneiderWasTaken/glabels-neo/pull/45)):
  - Quantity `0` skips printing; recognizes `Quantity` / `Copies` / `Count` / `Print?` column aliases.
  - Row filter, Check all / Uncheck all, and truthful status summary.
  - Pre-print checks for unmapped fields, invalid barcodes, and duplicate batches.
  - `Start at position` auto-advances on physical sheet printers (not PDF/virtual printers).
  - Opt-in runtime `"Continue numbering from last job"` with Reset.
  - Local JSONL **Print History** dialog with safe **Reprint** (unlinks live source, never auto-prints).
  - `F6` / `Shift+F6` pane cycling, **Expand** and **Full screen** preview, and `LayoutGeometry` / `UiStates` regression harnesses (`40/40` test suites).

### Changed
- **Consolidated Print tab & UI cleanup** ([#45](https://github.com/SchneiderWasTaken/glabels-neo/pull/45)): Unified Print tab replaces separate Data, Fill, Merge, and classic Print pages; legacy print options (copies, collate, grouping, outlines, crop marks, reverse) live in the Print footer; Variables moved to a modal dialog (`Ctrl+4`); Export CSV/Excel moved to `File` menu; Deploy tab hidden behind `Preferences → Advanced → Enable Deploy (experimental)`; removed duplicate toolbar controls and "Send to Zebra" button (auto-routing & ZPL rendering kept intact).

### Fixed
- Fixed Content panel card clipping under wide/large fonts (`FitWidthSection`), 1280×800 preview scaling, `MainWindow::setModel` use-after-free, `ModelTextObject` bounding-box click hit-testing, and clean-document dirty state when opening the Print tab or saving.

## [v1.8.0] - 2026-11-28

### Added
- **Data-in-designer column binding** ([#43](https://github.com/SchneiderWasTaken/glabels-neo/pull/43)): `ExternalDataSource::columnMap` saved in `.glabels`, `ColumnMatcher` (exact → case-insensitive → normalized; loose matches suggested only), drag columns onto text/barcode/image/canvas with one-step Undo and target outlines, live row preview & stepper, field scanning across text/barcodes/images/colors.
- **`dev` branch CI build channel** ([#42](https://github.com/SchneiderWasTaken/glabels-neo/pull/42)): `BUILD_FLAVOR=dev`, `gLabels Neo (dev)` title bar & About notice, never self-updates, 7-day artifacts (not publicly released), documented in `docs/DEV-BUILDS.md`.
- **Privacy policy & Google OAuth checklist** ([#44](https://github.com/SchneiderWasTaken/glabels-neo/pull/44)): Accurate `/privacy/` page on the website, footer link on every page, and Google Cloud Branding submission checklist in `docs/GOOGLE-SHEETS-SETUP.md`.

## [v1.7.1] - 2026-11-28

### Fixed
- Prevent dialog content from overlapping the bottom footer bar ([#41](https://github.com/SchneiderWasTaken/glabels-neo/pull/41)).

## [v1.7.0] - 2026-11-27

### Changed
- Surfaced Google Sheet columns cleanly and hid the raw spreadsheet ID ([#38](https://github.com/SchneiderWasTaken/glabels-neo/pull/38)).
- Served the Google Sheet Picker from a local `127.0.0.1` server instead of GitHub Pages ([#39](https://github.com/SchneiderWasTaken/glabels-neo/pull/39)).

## [v1.6.0] - 2026-11-27

### Added
- **Live Google Sheets external data source** ([#36](https://github.com/SchneiderWasTaken/glabels-neo/pull/36)): OAuth 2.0 + PKCE + Google Picker for private/Workspace sheets, plus public-link mode and OS credential store integration.
- **Live Redash external data source** ([#34](https://github.com/SchneiderWasTaken/glabels-neo/pull/34)): User API key (live execution with parameters) and Query API key (cached results).
- **`glabelsneo` CLI** ([#35](https://github.com/SchneiderWasTaken/glabels-neo/pull/35)): Headless printing and PNG/PDF preview from CSV/JSON with dry-run preflight, JSON output, and stable exit codes.
- **About & opt-in update UX** ([#37](https://github.com/SchneiderWasTaken/glabels-neo/pull/37)): About dialog shows GitHub release version, first-run opt-in update consent dialog, removed legacy launcher from repo.

## [v1.5.0] – [v1.5.2] - 2026-11-25

### Added
- **Ribbon UI overhaul** ([#28](https://github.com/SchneiderWasTaken/glabels-neo/pull/28)): Ribbon tabs, File backstage, contextual object tabs, Content panel, Welcome page, 6 light/dark themes, Lucide monoline icon set, canvas snapping & guides, redesigned Template Designer with step sidebar.
- **Static website & SEO** ([#29](https://github.com/SchneiderWasTaken/glabels-neo/pull/29)): Generated GitHub Pages site (`site/build.py`, `site/check.py`) with 1,495+ template pages, starter `.glabels` downloads, sitemap/JSON-LD, and automated README/site screenshots (`TestMarketingShots`).
- **Automation polish** ([#31](https://github.com/SchneiderWasTaken/glabels-neo/pull/31), [#32](https://github.com/SchneiderWasTaken/glabels-neo/pull/32), [#33](https://github.com/SchneiderWasTaken/glabels-neo/pull/33)): OpenRouter price ceiling, limit-tolerant queue, `auto-fix` label.

## [v1.3.0] – [v1.4.0] - 2026-11-23 – 2026-11-24

### Added
- Rebased onto upstream `37901c1`; full GPLv3 compliance (`CREDITS.md`, `THIRD-PARTY-NOTICES.md`, `VERSIONS.txt`), original SVG brand kit, "gLabels Neo" display branding.
- Cross-platform CI, lint, and release pipeline with smoke tests, `SHA256SUMS`, and GitHub build provenance attestations.
- Opt-in background self-updater (`glabels-updater` + release manifests), consent-first `Help > Report a Problem` + DigitalOcean Function relay, and multi-model GitHub Actions automation pipeline.

## [v1.0.0] – [v1.2.0] - 2026-07-07 – 2026-09-19

### Added
- Batch-fill workflow (`FillView`), CSV/Excel I/O (QXlsx), Deploy tab, standalone `glabels-fill` kiosk + SFX packaging, ZPL thermal printer renderer (`ZplRenderer`), custom thermal/roll templates, and Qt 6.8 cross-platform builds.
