<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="brand/logo-horizontal-tagline-onDark.svg">
    <img src="brand/logo-horizontal-tagline.svg" alt="gLabels Neo - a modernized fork of gLabels" width="420">
  </picture>
</p>

<h3 align="center">A free, open-source label maker for Windows, macOS and Linux.</h3>

<p align="center">
  Design and print address labels, shipping labels, product labels, name badges, business cards and
  barcodes on the sheet or roll you already own. Nearly 1,500 label templates built in. No account, no
  subscription, no cloud.
</p>

<p align="center">
  <a href="https://glabelsneo.johnschneider.dev/"><img src="https://img.shields.io/badge/website-glabelsneo.johnschneider.dev-4f46e5" alt="Website"></a>
  <a href="https://github.com/SchneiderWasTaken/glabels-neo/releases/latest"><img src="https://img.shields.io/github/v/release/SchneiderWasTaken/glabels-neo?label=download&color=4f46e5" alt="Latest release"></a>
  <a href="https://github.com/SchneiderWasTaken/glabels-neo/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/SchneiderWasTaken/glabels-neo/ci.yml?branch=main&label=build" alt="Build status"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-blue" alt="License: GPL v3+"></a>
  <a href="https://github.com/SchneiderWasTaken/glabels-neo/stargazers"><img src="https://img.shields.io/github/stars/SchneiderWasTaken/glabels-neo?style=flat&color=4f46e5" alt="GitHub stars"></a>
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/readme/hero-dark.png">
    <img src="docs/assets/readme/hero-light.png" alt="gLabels Neo editing a shipping label: ribbon toolbar, label canvas with a data matrix and a barcode, and the Text tools open" width="100%">
  </picture>
</p>

> gLabels Neo is an independent fork. It is **not** the official gLabels project
> and is not endorsed by its author.  All credit for the original application
> goes to [Jaye Evins and the gLabels contributors](CREDITS.md).  If you want
> the upstream project, see [j-evins/glabels-qt](https://github.com/j-evins/glabels-qt).


## Download

Get the latest build for your system from the
**[Releases page](https://github.com/SchneiderWasTaken/glabels-neo/releases/latest)**.

| Platform | Package |
|:---------|:--------|
| Windows (x64) | `glabels-neo-windows-x64.zip` - unzip and run, no install |
| macOS (Apple Silicon) | `glabels-neo-macos-arm64.dmg` |
| Linux (x86_64) | `glabels-neo-linux-x86_64.tar.gz` |

The newest build of `main` is published continuously as the
[edge prerelease](https://github.com/SchneiderWasTaken/glabels-neo/releases/tag/edge).
Updates are strictly opt-in and always pulled by the program, never pushed to it: nothing contacts GitHub
until you agree. The first time you run gLabels Neo it asks whether it may check for new versions (the answer
is *no* unless you say yes) and, separately, whether it may install them without asking. You can change both at
any time in Edit > Preferences > Updates, or look once with Help > Check for Updates. When you agree, it
downloads in the background (in any folder you can write to) and swaps the new version in when you close it,
so the next start is already current. See [Automatic updates](docs/AUTO-UPDATE.md).

> A Windows installer (see [Automatic updates](docs/AUTO-UPDATE.md#planned-a-windows-installer-tabled-to-do)), AppImage/Flatpak, code signing and package-manager support (winget, Homebrew, Scoop) are planned - see the [roadmap](docs/ROADMAP.md) and [CHANGELOG.md](CHANGELOG.md).

> ⭐ **Did gLabels Neo save you some time?** Press **Star** at the top of the
> [GitHub page](https://github.com/SchneiderWasTaken/glabels-neo). It's free, takes one click, and stars are how
> other people looking for a free label maker find the project.


## A modern, ribbon-style editor

Everything is one click away on the ribbon, grouped the way you work: **Home**, **Label**,
**Print**, **View** and **Help** (**Deploy** appears too once you turn it on under **Preferences > Advanced**). Select an object and a matching tool tab appears
(**Text**, **Barcode**, **Image**, **Shape**, **Line**) with its font, colour, size, position and
shadow controls, so there is no side panel to hunt through. The **File** menu opens a full-page
backstage for New, Open, Save and your recent projects.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/readme/round-label-dark.png">
    <img src="docs/assets/readme/round-label-light.png" alt="A round product label open in gLabels Neo" width="100%">
  </picture>
</p>

- **Snap and guides.** Drag an object and it snaps to the edges and centres of the other objects, to
  the label's centre, and to the inside of the safe area (never the outer edge). Hold **Alt** to move
  freely; each snap type can be switched off on the **View** tab. See [docs/ribbon-ui/SNAP.md](docs/ribbon-ui/SNAP.md).
- **Round, square, rectangular, elliptical and CD/DVD labels**, with the sheet layout, margins and
  safe area drawn on the canvas, so what you see is what lands on the stick-on label.
- **Barcodes and 2D codes** (Code 39, EAN-13, UPC-A, POSTNET, Data Matrix and more), plain text with
  full font control, images, lines, boxes and ellipses (shadows on everything except barcodes).
- **Six colour themes, each in light and dark**: Graphite (the default), Neo, Paper, Harbor, Signal
  and System. Pick one under **Preferences > Appearance** or on the **View** tab; the change is live.
  See [docs/ribbon-ui/THEMES.md](docs/ribbon-ui/THEMES.md).

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/readme/themes-dark.png">
    <img src="docs/assets/readme/themes-light.png" alt="The six colour themes of gLabels Neo: Graphite, Neo, Paper, Harbor, Signal and System" width="100%">
  </picture>
  <br>
  <sub>Graphite, Neo, Paper (top row), Harbor, Signal and System (bottom row).</sub>
</p>


## Pick your label stock

Choose from **nearly 1,500 built-in templates** for Avery, Online Labels, Herma, Hisago, Rayfilm,
Brother, Dymo, Zweckform and many other makers, in US Letter, A4 and other sheet sizes. Search by part
number ("5160", "L7160"), by paper size or by shape. If your stock is not listed, the **Product Template
Designer** walks you through a custom sheet or roll label step by step.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/readme/templates-dark.png">
    <img src="docs/assets/readme/templates-light.png" alt="The label template browser searching Avery part numbers" width="49%">
  </picture>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/readme/designer-dark.png">
    <img src="docs/assets/readme/designer-light.png" alt="The Product Template Designer wizard with its step list" width="49%">
  </picture>
</p>


## Print a whole run from a spreadsheet or live data

Choose **Home > Connect** to link a **CSV**, **TSV**, **Excel (`.xlsx`)**, **JSON / JSON Lines**, **colon-separated**, **Google Sheets** or **Redash** source right inside the designer. The **Data** tab in the Content panel lets you drag columns straight onto text, barcode or image objects, map mismatched column names with saved choices, and step through live row values directly on the canvas.

Then open the **Print** tab (Ctrl+P) to filter rows, set quantities (including `0` to skip), preview the sheet live (or full screen), run pre-print checks for unmapped fields and invalid barcodes, continue serial numbering across jobs, or reprint any past job from **Print History**. Use **Variables** (Ctrl+4) for counters and increments.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/readme/fill-dark.png">
    <img src="docs/assets/readme/fill-light.png" alt="The Print tab with six orders imported from shipping-orders.csv on the left, a live sheet preview of six shipping labels on a ten-label sheet on the right, and print options below" width="100%">
  </picture>
</p>

Try it with the sample files in [docs/assets/samples](docs/assets/samples): open
`shipping-label-merge.glabels`, choose **Home > Connect > CSV file...** and open `shipping-orders.csv`, then look at the **Print** tab.


## Print from the command line, or from your own software

`glabelsneo` prints any label file from a terminal or a script, one label or thousands, with no window
and no prompts unless you ask for them. It is built so other programs can drive it: JSON in, one JSON
result out, stable exit codes.

```sh
# one label: name each field the label uses
glabelsneo print price-tag.glabels --printer default -F price=29.99 -F "name=Blue Jeans"

# a batch from JSON, JSON Lines or CSV, checked first, then printed
glabelsneo print tags.glabels --printer "Brother QL-800" --data items.json --dry-run
glabelsneo print tags.glabels --printer "Brother QL-800" --data items.json

# or be asked for the values
glabelsneo print price-tag.glabels --printer default -i

# many jobs in one JSON document, with a machine-readable result
glabelsneo print --job orders.json --format json

# no printer needed to see what a label will look like
glabelsneo print price-tag.glabels -F price=29.99 -F "name=Blue Jeans" -o preview.png
```

`glabelsneo inspect file.glabels` lists the fields a label expects, and `glabelsneo printers` lists what is
installed. Zebra printers are driven with ZPL automatically. Everything is checked before anything is sent,
so a bad record in a big batch cannot waste half a roll of labels. The full reference is the
[manual page](user-docs/man/glabelsneo.rst); the design notes are in [docs/CLI-SPEC.md](docs/CLI-SPEC.md).


## What gLabels Neo adds to gLabels

Everything in gLabels is preserved.  Neo adds:

- **A ribbon interface, themes and snapping** - described above.
- **Data-in-designer binding & live sources** - connect CSV, TSV, Excel (`.xlsx`),
  JSON/JSONL, colon-separated files, **Google Sheets** (OAuth 2.0 + PKCE + local Picker,
  or public links) and **Redash** queries via **Home > Connect**. Drag columns onto
  objects in the **Object | Data** panel with one-step Undo, saved column mappings and
  live per-row canvas preview.
- **Unified Print tab** (Ctrl+P) - batch table with quantity per row (0 skips), Print
  checkboxes, row filtering, live & full-screen sheet preview, pre-print checks (unmapped
  fields, invalid barcodes, duplicate-batch warnings), partial-sheet start-position
  auto-advance, serial numbering continuation across jobs, and local **Print History**
  with safe one-click **Reprint**.
- **`glabelsneo` CLI** - scriptable headless printing and PNG/PDF preview from CSV/JSON
  with dry-run preflight, JSON results and stable exit codes.
- **Deploy tab** (experimental, off until you turn it on under **Preferences > Advanced**) - build a standalone, single-file kiosk executable from the
  designer: the label layout is embedded, selected fields are locked, and the
  result runs on any Windows machine with no install.
- **Kiosk mode** (`glabels-fill`) - a stripped-down app with only the Fill
  table, preview and print.  An admin PIN allows reconfiguration.
- **ZPL thermal printing** - a built-in ZPL renderer for Zebra/ZDesigner printers
  that sends raw ZPL over USB or network, bypassing the OS driver.
- **Custom and thermal/roll label templates** via the Template Designer wizard.
- **Per-column locking** - pre-fill locked columns from a data source while
  operators enter only the per-day values.
- **Opt-in automatic updates & consent-first bug reporting** (`Help > Report a Problem`).

See [CHANGELOG.md](CHANGELOG.md) for release history, [docs/FILL-AND-DEPLOY.md](docs/FILL-AND-DEPLOY.md)
for data/print/kiosk details, and [docs/CHANGES-FROM-UPSTREAM.md](docs/CHANGES-FROM-UPSTREAM.md)
for the complete GPLv3 §5(a) modification record.


## Building from source

Requirements: a C++20 compiler, CMake, Ninja and **Qt 6.7 or newer** (6.8+
recommended - QXlsx needs `Qt6::GuiPrivate`).  Optional: libzint, libqrencode,
GNU barcode, QXlsx (fetched automatically when not installed).

```bash
git clone https://github.com/SchneiderWasTaken/glabels-neo.git
cd glabels-neo
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Platform guides inherited from upstream:
[Linux](docs/BUILD-INSTRUCTIONS-LINUX.md),
[macOS](docs/BUILD-INSTRUCTIONS-MACOS.md),
[Windows](docs/BUILD-INSTRUCTIONS-WINDOWS.md).
The single-file kiosk (SFX) build is described in
[docs/FILL-AND-DEPLOY.md](docs/FILL-AND-DEPLOY.md).

The pictures in this README are generated, not hand-captured: run the `MarketingShots` test with
`GLABELS_MARKETING_SHOTS=<folder>` set, then `scripts/make-marketing-assets.py <folder>` (see
[docs/assets/README.md](docs/assets/README.md)).


## License

gLabels Neo is free software licensed under the **GNU General Public License,
version 3 or (at your option) any later version**, inherited from gLabels.
You may use, modify and redistribute it provided derivative works remain under
the same license and source is made available.  See [LICENSE](LICENSE).

- Original work (c) Jaye Evins and gLabels contributors - see [CREDITS.md](CREDITS.md).
- Bundled and linked third-party components are listed in
  [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
- Product names such as Avery, Dymo, Brother, Herma and Zweckform appear in label
  templates only to describe compatible label stock; no affiliation or endorsement
  is implied.


## Contributing

Pull requests are welcome - see [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) and
[docs/CODING-STYLE.md](docs/CODING-STYLE.md).  Improvements that are generally
useful to gLabels are also offered upstream where practical.
