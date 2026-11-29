# Changes from upstream gLabels

This file is the prominent modification notice required by section 5(a) of the
GNU General Public License v3 for a modified version of a covered work.

**gLabels Neo is a modified version of gLabels-qt**
(<https://github.com/j-evins/glabels-qt>, (c) Jaye Evins and contributors,
GPL-3.0-or-later).

| | |
|---|---|
| Fork base | upstream `master` at commit `37901c1` (2026-09-29) |
| Fork rebased onto it | 2026-11-22 |
| Modifications since | 2026-07-08 (first fork commit) |
| Last updated | 2026-11-28 (through `v1.9.0` and PR #46) |

The upstream project history is preserved in this repository; `git log
upstream/master..HEAD` lists exactly what this fork adds
(`git remote add upstream https://github.com/j-evins/glabels-qt.git`).
See [CHANGELOG.md](../CHANGELOG.md) for a release-by-release summary.

## Added

| Area | Files |
|---|---|
| Unified Print tab (batch-fill table, live & full-screen preview, row filter, pre-print checks, serial numbering continuation, legacy merge formats, CSV/Excel/JSON I/O) | `glabels/FillView.*`, `glabels/FillJobModel.*`, `glabels/FillMerge.*`, `glabels/FillConfig.*`, `glabels/ui/FillView.ui`, `glabels/PrintHistory.*`, `glabels/PrintHistoryDialog.*` |
| Live & saved external data sources (Google Sheets OAuth 2.0 + PKCE + local Picker, Redash API, saved File sources, OS credential store) | `model/ExternalDataSource.*`, `model/ColumnMatcher.*`, `glabels/datasource/` |
| Data-in-designer workflow (`Object \| Data` Content panel, drag-drop binding, live per-row canvas preview, modal Variables dialog) | `glabels/ribbon/ContentPanel.*`, `glabels/VariablesDialog.*`, `glabels/LabelEditor.*` |
| `glabelsneo` headless CLI (batch printing, preflight validation, PNG/PDF preview, JSON output) | `glabelsneo/`, `user-docs/man/glabelsneo.rst` |
| Deploy tab (experimental standalone kiosk builder, gated behind Preferences → Advanced) | `glabels/DeployView.*` |
| Kiosk application and self-extracting single-file build | `glabels-fill/` |
| ZPL thermal printing | `glabels/ZplRenderer.*` |
| Thermal/roll template designer page | `glabels/TemplateDesigner.*`, `glabels/ui/TemplateDesignerThermalPage.ui` |
| Ribbon interface (tabs, File backstage, contextual tools, Content panel, Welcome page) | `glabels/ribbon/`, `glabels/MainWindow.*`, `glabels/ObjectEditor.*` |
| Theme layer: six colour schemes in light and dark, theme picker, Lucide monoline icon set | `glabels/theme/`, `glabels/icons/neo/`, `glabels/icons/neo-art/`, `glabels/AppearanceModel.*` |
| Snapping and guides in the label editor | `glabels/SnapEngine.*`, `glabels/LabelEditor.*` |
| Template Designer step sidebar | `glabels/TemplateDesignerSteps.*`, `glabels/TemplateDesignerSidebar.*` |
| Opt-in background self-updater and release manifests | `update/`, `cmake/UpdateChannel.cmake`, `scripts/make-update-manifest.sh` |
| Consent-first bug reporting (`Help > Report a Problem`) and relay | `glabels/ReportBugDialog.*`, `relay/` |
| Static website & SEO generator (`glabelsneo.johnschneider.dev`) | `site/` |
| Brand kit, README and website pictures, sample projects | `brand/`, `docs/assets/`, `scripts/make-marketing-assets.py` |
| Build, CI, lint, release channels (`stable`/`edge`/`dev`), automation pipeline & regression harnesses | `.github/workflows/`, `.github/agents/`, `scripts/package-*`, `cmake/MacDeployFixup.cmake`, `glabels/unit_tests/Test*`, `run.ps1` |
| Documentation | `CHANGELOG.md`, `THIRD-PARTY-NOTICES.md`, `SECURITY.md`, `docs/FILL-AND-DEPLOY.md`, `docs/CHANGES-FROM-UPSTREAM.md`, `docs/AUTO-UPDATE.md`, `docs/CLI-SPEC.md`, `docs/DEV-BUILDS.md`, `docs/GOOGLE-SHEETS-SETUP.md`, `docs/REPORTING.md`, `docs/ROADMAP.md`, `docs/UX-DATA-WORKFLOW-SPEC.md`, `docs/AUTOMATION.md`, `docs/ribbon-ui/` |

## Modified

`CMakeLists.txt`, `glabels/CMakeLists.txt`, `glabels/MainWindow.*`,
`glabels/PreferencesDialog.*`, `glabels/AboutDialog.*`,
`glabels/SelectProductDialog.*`, `glabels/TemplatePicker*.cpp`,
`model/Model.*`, `model/ModelTextObject.*`, `model/ModelBarcodeObject.*`,
`model/PageRenderer.*`, `model/FileUtil.cpp`, `model/XmlLabel*.cpp`,
`README.md`, `CREDITS.md`, `.gitignore`.

## Removed

`glabels/MergeView.*`, `glabels/ui/MergeView.ui`, `glabels/PrintView.*`,
`glabels/ui/PrintView.ui` (replaced by the unified **Print** tab and the saved
`File` data source, which supports all legacy merge formats).

## Unchanged by policy

To keep merging upstream cheap and to remain a good citizen of the ecosystem,
the following are intentionally **not** renamed: the `.glabels` file format and
MIME type, binary and CMake target names, namespaces, and translation catalog
names.  Display branding ("gLabels Neo") is applied only at user-visible
points, always together with attribution to gLabels.
