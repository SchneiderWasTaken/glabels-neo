# Fill and Deploy Guide

This document covers the features gLabels-neo adds to the original
glabels-qt: the **Print tab** (batch rows and printing), **Deploy tab**, **kiosk build**, **thermal
printer support**, and **custom label templates**.


## Print Tab (rows and printing)

The **Print** tab (Ctrl+P; Ctrl+5 still works) is an interactive batch table
for filling and printing labels without leaving a print-merge workflow. There
is no separate Data tab, Merge page or Variables page: variables are edited in
the **Variables** dialog, opened from **Label → Variables...** (Ctrl+4) or
**Manage...** in the Content panel. A label made with the old Merge page brings
its selected records in as rows the first time the Print tab opens.

### Print options

Every print option is in the **Print options** row: **Copies** (repeats the whole job), **Collated / Uncollated**,
**Groups are contiguous / Groups start on a new page** (both only with more
than one copy), **Print outlines**, **Print crop marks** and **Print in
reverse (a mirror image)**. Defaults are one copy, collated, contiguous.
**Start at position** sits next to the destination. The old print range maps
onto the rows: a quantity of N on a row prints N labels, and Copies times the
labels per sheet prints whole sheets. The preview, Print and System dialog all
use these options. (Zebra printers go through ZPL, which prints the ticked
rows once.)

**Expand preview** (in the Sheet preview header) shows the whole sheet as large
as the page allows; **Back to rows** or Esc returns.

### Layout

| Column | Purpose |
|:-------|:--------|
| **Qty** | How many copies of this label to print |
| **Print** | Checkbox — uncheck to stage a row without printing it |
| **Field columns** | One per `${FieldName}` in your label text |

A **Preview** combo above the table controls what the live sheet preview
on the right shows:

- **Selected row** — only the row you clicked (focused editing)
- **Checked rows (what will print)** — default; WYSIWYG with the Print button
- **All rows** — every row regardless of Print flag

### CSV / Excel Import / Export

- **Home → Connect → CSV file... / Excel file...** — loads rows from a file into the table.
  The first row must be a header: `Qty,Print,Field1,Field2,...`
- **File → Export rows as CSV... / Export rows as Excel...** — writes the current table to a
  file (enabled when the table has rows).

CSV example:
```
Qty,Print,Name,Price
3,1,Apples,0.99
2,1,Bananas,0.59
5,0,Cherries,3.99
```
(Row 3 has Print=0, so it's staged but won't print until re-checked.)

### Live External Data Sources (Google Sheets & Redash)

The Print tab can link directly to a **Google Sheet** or a **Redash** query (**Print → Live data → Connect**):

- **Google Sheets**:
  - **Sign in with Google** (any personal Gmail or Google Workspace account) via system browser OAuth 2.0 + PKCE and **Pick a Google Sheet…** to link private or Workspace spreadsheets and select a worksheet tab. See `docs/GOOGLE-SHEETS-SETUP.md` for one-time Google Cloud configuration.
  - **Public link** mode works immediately without signing in for sheets shared as *"Anyone with the link can view"*.
- **Redash**:
  - Paste a Redash query URL (e.g. `https://redash.company.com/queries/42`) or results URL (`.../api/queries/42/results.json?api_key=...`) to auto-fill the connection.
  - Supports both **User API keys** (live fresh execution via `POST /api/queries/{id}/results` with job polling and query parameters) and **Query API keys** (read-only latest cached results).
- Credentials (OAuth refresh tokens and Redash API keys) are stored in the OS credential store (Windows Credential Manager, macOS Keychain, or Linux Secret Service) and are **never** written to `.glabels` project files.
- **Refresh automatically when opening this project** and **Refresh latest rows before printing** keep the rows up to date while preserving per-row `Qty`, `Print`, and any non-source columns matched by a key field.

### File source (CSV / TSV / Excel / JSON / colon-separated)

Importing a **CSV**, **TSV**, **Excel (`.xlsx`)**, **JSON**, **JSON Lines (`.jsonl`)**, **colon-separated**, or **header-less CSV/TSV/colon** file from **Home → Connect** or the **Data** tab of the Content panel links it as a saved **File** source in the `.glabels` file alongside your column choices (including `;` and `|` delimiter auto-detection for CSV). When the file lives in or below the label's folder, its path is stored relative to the `.glabels` file so the folder can be moved together; files outside that folder are stored by absolute path. Reopening the label automatically re-reads the file and fills the table. If the file has moved or is missing, the **Data** tab of the Content panel and the banner on the Print tab show an inline `File not found: <path>` message while keeping your column choices, and **Settings…** lets you pick the file again. Use **Refresh** to re-read after editing the file, or **Unlink file** to clear the rows and remove the saved source.

### Data in the designer (Google Sheets, Redash, File)

You can connect a source, choose which column fills each field, and design the label without leaving the **Home** tab.

1. **Home → Data → Connect → Google Sheets… / Redash…** connects a source (the same dialog as **Print → Live data → Connect**).
2. The **Data** tab of the Content panel (right side of the editor, beside **Object**) lists the source's **columns**, each with a sample value and a note: *On label*, *Not on label*, or *Fills ${field}*. The `Qty` and `Print` columns control quantity and the Print checkbox and are marked as such.
3. **Put a column on the label** by dragging it from the panel:
   - onto an empty part of the label: a new text object `${column}` appears there;
   - onto a **text** object: the field replaces its text (hold **Shift** to add the field before or after the existing text instead);
   - onto a **barcode**: its data becomes the field;
   - onto an **image**: its file name becomes the field.

   The object under the pointer is outlined while you drag. Double-click a column (or press Enter on it) to insert it into the selected object instead; right-click it for **Add to label as new text**, **Insert into selected object** or **Copy ${column}**. One **Undo** reverses a drop.
4. **Fields that need a column.** A field the label uses that no column fills (for example `${price}` when the sheet's column is *Unit price*) is listed under **Needs a column** with a drop-down. Choose the column, or **Leave blank**. A column that looks like a match is offered as **Use "Unit price"** but is never applied until you click it. Choices are saved in the `.glabels` file.
5. **Show row data** (on the Data tab) draws row N of the Print tab's rows on the label, with ‹ › to step through rows, so you can design against real values. Turn it off to see `${field}` placeholders again.
6. Columns are **not** added to the label as variables any more. A column only affects the label when a field uses it.
7. The Print tab shows a strip, "N label field(s) have no column", with **Map on Home...** that takes you back to the label and its Data tab.

How columns are matched to fields, in order: the column you chose, the same name, the same name ignoring case, the same name ignoring spaces, underscores and punctuation (so `${unit_price}` finds *Unit price*). Anything looser is only suggested.

If the sheet has **no header row**, untick *First row contains column headers* in the connection dialog: the columns are then named 1, 2, 3, ... and the panel shows the first row's value under each, so you can tell them apart.

### Print, safeguards, numbering & Print History

- **Print** sends the **checked** rows with `Qty > 0` to the printer (or PDF), starting at the position you set. The preview mode is independent — you can preview one row while printing all checked rows. Use **Expand preview** or **Full screen** to inspect the sheet at full size.
- **Quantity & Print column aliases**: Columns named `Qty`, `Quantity`, `Copies`, or `Count` map to row quantity (`0` skips printing that row); `Print` or `Print?` maps to the Print checkbox.
- **Row filter & batch controls**: Filter rows inline and use **Check all** / **Uncheck all** on the visible set.
- **Pre-print checks**: Before sending a job, gLabels Neo checks for unmapped label fields, invalid barcodes, and duplicate batches so bad rows do not waste stock.
- **Start at position**: Automatically advances to the next unused label after printing a partial sheet on physical sheet printers (does not advance on PDF or virtual printers).
- **Continue numbering from last job**: When your label uses incrementing variables, opt in to continue serial numbering across jobs, with a **Reset** control to restart.
- **Print History & safe Reprint**: Completed jobs are recorded locally as JSON Lines in your app data folder. Open **Print History** to review past runs and **Reprint** any job — reprinting unlinks any live source so the exact recorded values are loaded into the table and never auto-prints without confirmation.


## Deploy Tab

The Deploy tab lets you build a standalone kiosk executable from the current
project. It is experimental and hidden by default: turn on **Preferences →
Advanced → Enable Deploy (experimental)** to show it (it appears at once).

### Configuration

| Setting | Description |
|:--------|:------------|
| **Application name** | Shown in the kiosk's title bar |
| **Admin PIN** | Locks the Ctrl+Shift+A admin mode (blank = no PIN) |
| **Printer** | Locked printer for the kiosk (blank = system default) |
| **Data source** | Excel/CSV file whose rows pre-fill the Fill table |
| **Embedded label name** | Display name for the baked-in label |
| **Locked fields** | Checkboxes — checked = read-only to the employee |
| **Base kiosk executable** | Path to the SFX base (auto-detected) |

### Building

1. Open your label project in the designer.
2. Go to the **Deploy** tab.
3. Set the application name, admin PIN, and printer as desired.
4. If using a data source, browse to an Excel/CSV file and check the
   fields that should be pre-filled (locked).
5. Click **Build kiosk…** and choose an output path.

The result is a single `.exe` file that:
- Embeds your label layout (no external file needed)
- Embeds the template database (no templates folder needed)
- Contains all Qt/runtime DLLs (self-extracting to `%TEMP%`)
- Reads its configuration from a trailer appended to itself

### Testing the kiosk

Double-click the built `.exe`.  It should:
- Open with your label's fields as columns in the Fill table
- If a data source was configured, pre-fill the locked columns
- Show a live preview
- Print to the configured printer (or system default)

Press **Ctrl+Shift+A** to open the admin dialog (enter PIN if set).
You can change the label, printer, PIN, and branding, then save — the
kiosk rewrites its own config trailer.


## Kiosk Mode (glabels-fill)

The kiosk is a separate executable target (`glabels-fill`) that shares
the `glabels_lib` static library with the full designer but excludes
all editing UI.

### What's included

- Fill table (Qty, Print, field columns)
- Live sheet preview
- CSV import (Excel is omitted in the static single-file build)
- Print button + system print dialog
- Admin mode (Ctrl+Shift+A → PIN → reconfigure)

### What's NOT included

- Label editor / object creation
- Template designer
- Variables dialog
- Label tab

### Single-file SFX packaging

The kiosk is built with **static Qt** (no Qt DLLs) and the template
database is embedded as a Qt resource.  A small C launcher stub (the
SFX) wraps the static exe + ~30 dependency DLLs.  At runtime it:

1. Extracts the payload to `%TEMP%\glabels-fill-<pid>\`
2. Sets `GLABELS_FILL_SFX_PATH` so the inner exe can find its config
3. Launches the inner exe and waits
4. Cleans up the temp directory on exit

The result is one ~44 MB `.exe` that runs on any Windows 10+ machine
with no installation, no DLLs, and no external files.


## Data-Source Model

The "locked vs. editable" column model supports the retail use case
where some data comes from a spreadsheet and the employee enters the
rest:

1. **Setup** (in the Deploy tab): browse to an Excel/CSV file as the
   data source.  Check the fields that should be pre-filled from it
   (locked).  Leave other fields unchecked (employee-entered).

2. **At the terminal** (kiosk): the locked columns are pre-filled from
   the source file and rendered read-only.  The employee only types
   into the open columns, sets Qty, checks Print, and hits Print.

Example: an Excel file has `Name,Description` columns.  The label has
`${Name}\n${Description}\n${Price}`.  Lock `Name` and `Description`;
leave `Price` open.  The employee sees pre-filled names/descriptions
and types today's price for each row.


## Portable Build

The full designer ships as a no-install portable archive built by CI (`scripts/package-windows.ps1`, `scripts/package-macos.sh`, `scripts/package-linux.sh`). To build a portable Windows folder manually:

1. Build the dynamic `glabels-qt` target.
2. Run `windeployqt` on the exe.
3. Copy the `templates/` folder next to the exe.
4. Copy the runtime DLLs (see `scripts/bundle-deps.ps1`).


## Thermal Printer Support (Zebra / ZDesigner)

gLabels-neo includes a graphics-mode ZPL renderer that bypasses the Windows
print driver and sends raw ZPL directly to Zebra thermal printers. This
avoids the blank-output and page-size mismatch issues common with the
ZDesigner Windows driver.

### How it works

1. **Auto-detection**: When you click Print, the app checks if the selected
   printer is a Zebra/ZDesigner by name pattern ("zebra", "zdesigner",
   "GK420", "ZD4", etc.) and driver make/model. If detected, it routes
   through the ZPL renderer instead of QPrinter.
2. **DPI auto-detection**: The printer's DPI (203/300/600) is read from
   the driver and cached in settings. Each label is rendered at the exact
   printer resolution.
3. **Rendering**: The label is rendered to a full-color QImage (with
   antialiasing), then thresholded to monochrome and packed into ZPL
   `^GFA` image data.
4. **Transport**: ZPL data is sent via:
   - **USB**: Windows raw print spooler (`WritePrinter` with `RAW` datatype)
   - **Network**: Raw TCP socket to port 9100 (standard Zebra print port)
   - The app tries the preferred transport; if it fails, falls back to
     the other. If both fail, falls back to QPrinter.
5. **Preview dialog**: Before sending, a preview shows the exact rendered
   bitmap at printer DPI, with USB/Network radio buttons. The user's
   transport choice is saved per-printer.
6. **No separate button**: the old "Send to Zebra" button is gone. **Print** on
   the Print tab routes to ZPL automatically whenever the destination is a
   Zebra/ZDesigner printer (steps 1 to 5 above).

### Supported printers

Any Zebra/ZDesigner printer that accepts ZPL II commands, including:
- GK420d / GK420t / GK888
- ZD410 / ZD420 / ZD620
- ZT230 / ZT410 / ZT420
- And any printer with "Zebra" or "ZDesigner" in the name or driver

Non-Zebra printers (Canon, HP, PDF, etc.) use the normal Windows print
path unchanged.


## Custom Label Templates

### Creating custom templates

1. **File → New…** → click **Custom…** in the product dialog
2. The Template Designer wizard opens with three options:
   - **Copy existing product** — base a new template on an existing one
   - **New from scratch** — standard sheet-label wizard
   - **New Thermal / Roll Label** — for thermal printers (Zebra, Dymo, etc.)
3. For thermal labels: set width, height, corner radius, and margin
4. Complete the wizard → the template is registered and available

### Custom template tags

User-defined templates show a **[Custom]** badge in the product picker
(list mode) and a `*` suffix (icon mode).

### Editing custom templates

1. **File → New…** → select a custom template
2. Click **Edit…** (enabled only for user-defined templates)
3. The Template Designer opens pre-loaded with the template's dimensions
4. Modify and apply — the template is updated in place

### Thermal label behavior

Thermal templates create a 1-label-per-page layout (page size = label
size). On the Print tab, each row prints as a separate page — exactly
what thermal printers need. Each copy is one physical label fed through
the printer.
