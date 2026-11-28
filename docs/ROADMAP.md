# gLabels Neo roadmap

gLabels Neo is a modernized fork of [gLabels](https://github.com/j-evins/glabels-qt).
Goal: a really good, easy-to-get label making tool that stays close to upstream.

## Milestone status

| MVP | Theme | Status | Plan / Notes |
|---|---|---|---|
| 0 | Foundation: rebase on upstream (`37901c1`), GPLv3 attribution, brand kit, governance | **Complete** (`v1.3.0`) | [mvp-0-foundation](plans/mvp-0-foundation.md) |
| 1 | Robust CI/CD, packaging, automatic releases & opt-in updater ("download and go") | **Wave 1 complete** (`v1.3.0`–`v1.8.0`); Waves 2–4 planned | [mvp-1-cicd](plans/mvp-1-cicd.md), [AUTO-UPDATE.md](AUTO-UPDATE.md), [DEV-BUILDS.md](DEV-BUILDS.md) |
| 2 | Website on GitHub Pages with per-template pages, starter `.glabels` files & privacy policy | **Live** ([glabelsneo.johnschneider.dev](https://glabelsneo.johnschneider.dev/)) | [mvp-2-website](plans/mvp-2-website.md) |
| 3 | Modern UI, data-in-designer workflow, live sources, CLI & automated issue pipeline | **Shipped** (`v1.4.0`–`v1.9.0` + PR #46) | [UX-DATA-WORKFLOW-SPEC.md](UX-DATA-WORKFLOW-SPEC.md), [CLI-SPEC.md](CLI-SPEC.md), [AUTOMATION.md](AUTOMATION.md) |
| 4 | Differentiating features & polish (Zebra rework, shared preflight, kiosk parity, upstream demand) | **Next** | See below and [TODO.md](TODO.md) |

## What's next

### 1. Data workflow & printing polish
- **Zebra / ZPL pipeline rework**: full redesign of the thermal printing pipeline.
- **Shared preflight in `model/`**: unify GUI, `glabelsneo` CLI, and `glabels-fill` kiosk validation (including barcode validity in CLI preflight).
- **Kiosk (`glabels-fill`) parity**: row search / barcode-scanner lookup, reprint/history, Excel support in static builds, About/legal notices dialog, and committing `scripts/build-sfx.ps1`.
- **Remaining UX gaps** (tracked in [UX-DATA-WORKFLOW-SPEC.md](UX-DATA-WORKFLOW-SPEC.md)): clipboard paste (`Ctrl+V`) into the Print table, persistence decision for manually typed rows, text-overflow warnings, Excel leading-zero preservation warnings, optional large-batch confirm on standard printers, plain-paper test print & X/Y offset calibration, and blank-line suppression verification.

### 2. Packaging, signing & distribution (MVP 1 Waves 2–4)
- Windows NSIS/MSI installer (alongside `.zip`), Linux AppImage / Flatpak / `.deb`, macOS universal `.dmg`, app icon pipeline from `brand/app-icon.svg`, kiosk SFX release artifacts.
- Code signing (SignPath Foundation for Windows, Apple Developer ID notarization for macOS) and package-manager publishing (`winget`, Homebrew cask, Scoop, Flathub).
- CI depth: CodeQL (C++), ASan/UBSan test job, `clang-tidy`/`cppcheck`, `clang-format` enforcement, SBOM generation, and automated weekly `upstream-sync.yml` PRs.

### 3. Website growth & high-demand upstream features
- Submit `sitemap.xml` to Google Search Console & Bing Webmaster Tools; complete Google Cloud OAuth Branding publication (`docs/GOOGLE-SHEETS-SETUP.md`); add targeted how-to guides, printable blank PDF sheets, and category/size index pages.
- Upstream high-demand features: printer rotation (upstream #46), continuous-tape auto-length (upstream #115), built-in editable merge source saved in `.glabels`, programmable text margins, arbitrary template DPI, and user help documentation.

Fixes that are generally useful continue to be offered back to gLabels upstream where practical.
