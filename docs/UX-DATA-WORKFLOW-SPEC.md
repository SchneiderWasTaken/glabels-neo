# UX specification: data-driven labels in gLabels Neo

Status: research draft, 2026-11-27. Branch `feat/data-designer-polish`, code read at HEAD `bb41d19`
plus the uncommitted Content panel work in this worktree (it changes while this is written; where a
claim depends on it, it says so).

**Method.** Desk research (vendor documentation, support forums, review sites, regulators), then a
read of this repo's code to check every claim about gLabels Neo. Citations are inline. Vendor
marketing is marked *(vendor)*. Anything I could not confirm is marked **[unverified]**.
The screenshot folder `glabels-neo-toolchain/shots/data-polish/` was **empty** when I looked, so
nothing here is based on the w01 to w06 screenshots.

---

## (a) Personas and the top 10 jobs

### Personas

| Persona | Who | Designs? | What they need from the app |
|:--|:--|:--|:--|
| **Setter-upper** (Sam) | Office manager, ops lead, lab manager, shop owner. Builds the template once, connects the sheet, hands it on. | Yes, rarely | Fast mapping, confidence the label is right for every row, a locked operator build. |
| **Operator** (Olu) | Warehouse picker, store associate, lab tech, event volunteer. Prints dozens of times a day. Never edits the layout. | No | Find the row, set a quantity, print, reprint. Errors in words they understand. Keyboard or barcode scanner, maybe gloves. |
| **Maker** (Mia) | Etsy/Shopify seller, small food producer. Does both roles alone, in batches, on sheet labels or a 4x6 thermal printer. | Yes | Avery-style sheets, partial sheets, ingredients and allergen text that fits, print exactly N of each product. |
| **Integrator** (Ivan) | IT or developer wiring labels into a system (Redash, ERP, LIMS). | Seldom | Reproducible jobs, a CLI, logs, the same checks in the GUI and the CLI. |

### Top 10 jobs (ranked by how often they show up and how costly the failure is)

| # | Job | Who / how often / batch | Hardware | Data | What goes wrong | Evidence |
|:--|:--|:--|:--|:--|:--|:--|
| 1 | **Product / SKU / bin labels with barcodes** | Ops and makers; daily; 1 to 500 | Thermal roll (Zebra, Dymo, Brother QL) or sheets | Sheet or inventory export: SKU, name, price, **qty** | Copies-per-row missing: Dymo users duplicate rows by hand ("if you need to print 5 labels for an item, that item's row should be copied 5 times") | [Lightspeed/Dymo guide](https://shopkeep-support.lightspeedhq.com/?p=21491), [Square community](https://community.squareup.com/t5/Questions-How-To/Dymo-Batch-Printing/td-p/606883) |
| 2 | **Shipping and logistics labels** (incl. GS1 SSCC pallet labels) | Warehouse; per shipment; 1 to 100s | 4x6 thermal | Order or WMS export | An SSCC must be in a GS1-128 symbol, AI (00), human-readable text with AIs in brackets; a wrong check digit is a rejected pallet | [GS1 Logistic Label Guideline](https://www.gs1.org/standards/gs1-logistic-label-guideline), [GS1 AU fact sheet](https://www.gs1au.org/download/GS1au-fact-sheet-logistic-labels.pdf/file), [GS1 UK](https://www.gs1uk.org/knowledge-hub/barcodes/how-do-i-create-ssccs-and-logistics-labels) |
| 3 | **Retail price / shelf-edge labels** | Store associate; weekly price cycle, plus ad hoc; 10s to 1000s | Sheets or desktop thermal | Price-change export, often only the changed rows | The batch is "everything that changed since last week". It needs to be filtered, saved and reprinted | [Zebra on weekly ad cycles](https://zebra.com/us/en/blog/posts/2019/why-on-demand-shelf-labeling-is-in-demand-by-retailers.html) *(vendor)*, [Oracle Retail SIM batch printing](https://docs.oracle.com/cd/E12454_01/sim/pdf/160/html/store_user_guide/printing.htm), [Oracle Xstore saved batches](https://docs.oracle.com/en/industries/retail/retail-xstore-point-of-service/24.0/rpxmo/shelf-labels.htm) |
| 4 | **Mailing / address labels** | Office, nonprofits, makers; monthly or seasonal; 50 to 3000 | Laser/inkjet on Avery 5160/L7160 sheets | Contacts CSV, CRM export | Blank "Address 2" lines, ZIP codes that lose their leading zero, misaligned sheets, wasted half-used sheets | [OpenOffice blank lines](https://wiki.openoffice.org/wiki/Documentation/How_Tos/Suppressing_Blank_Address2_Fields_in_Mail_Merge_Documents), [TidBITS leading zeros](https://tidbits.com/2023/03/16/dealing-with-leading-zeroes-in-spreadsheet-data/), [Avery test sheet](https://www.avery.com/help/article/practice-test-sheet), [Touchpoint skip labels](https://docs.touchpointsoftware.com/BlueToolbar/labels_Avery.html) |
| 5 | **Food labels: ingredients, allergens, use-by, batch** | Small food business; daily production; 10 to 200 | Sheets or thermal | Product sheet + today's date and batch | UK PPDS (Natasha's Law): name, full ingredients, 14 allergens emphasised (bold, caps, colour or underline). Long text must fit a small label | [FSA PPDS guidance](https://www.food.gov.uk/business-guidance/labelling-guidance-for-prepacked-for-direct-sale-ppds-food-products) |
| 6 | **Asset tags with sequential numbers** | IT/office; at intake, plus top-ups; 50 to 1000 | Thermal (polyester/foil) or sheets | Asset register sheet, or "next number" | Two tags with the same number. The next run must continue from where the last one stopped | [Toshiba on sequential asset labelling](https://www.toshiba-business.com.au/label-printer/label-life/news/2020/june/asset-labelling-new) *(vendor)*, [EZO asset tags](https://blog.ezofficeinventory.com/asset-tags/) *(vendor)* |
| 7 | **Lab sample / tube labels** | Lab tech; daily; 10 to 500 | Thermal, cryo-rated stock | LIMS export | Tiny labels, 2D codes, two identifiers. A relabel after thawing harms the sample, so print-right-first-time matters | [LabTAG pitfalls](https://blog.labtag.com/9-common-labeling-pitfalls-to-avoid-in-the-lab/) *(vendor)*, [CASRAI barcode tracking](https://casrai.org/guides/barcode-rfid-lab-sample-inventory-tracking) |
| 8 | **Healthcare / pharmacy / specimen labels** | Nurses, pharmacy; per patient; 1 to 10 | Thermal | EHR/LIS | Published specimen labelling error rates are 0.1 to 6.5%; the Joint Commission requires two identifiers | [AHRQ PSNet](https://psnet.ahrq.gov/web-mm/right-patient-wrong-sample), [PA Patient Safety Advisory](https://patientsafety.pa.gov/ADVISORIES/Pages/201106_47.aspx). Neo is **not** a validated medical device; this job is here for its error-prevention lessons, not as a target market |
| 9 | **Manufacturing serial / lot labels** | Production line; per lot; 10 to 10,000 | Thermal | MES/ERP or counter | Wrong lot or strength printed causes recalls (e.g. ICU Medical potassium chloride, Fresenius morphine label mix-ups). Requires an audit trail | [AHA on ICU Medical recall](https://www.aha.org/news/headline/2025-02-19-icu-medical-recalls-certain-lots-potassium-chloride-injection-bags-due-mislabeling), [FDA Fresenius recall](https://www.fda.gov/safety/recalls-market-withdrawals-safety-alerts/fresenius-kabi-issues-voluntary-nationwide-recall-one-lot-morphine-sulfate-injection-usp-simplistr), [NiceLabel print logging](https://www.nicelabel.com/ja/Solutions/Applications/System-Management/Printing-logging) |
| 10 | **Name badges / event labels** | Event staff; bulk before, then walk-ins on the day; 20 to 2000 | Sheets before, thermal on site | Registration export | On site: find one person fast, print one, reprint a misspelt one | [Zoho Backstage](https://www.zoho.com/backstage/on-site-badge-printing-benefits.html) *(vendor)*, [Webex Events Onsite](https://help.webex.com/en-us/article/n4wuikt) *(vendor)* |

**What the jobs have in common.** (1) A row with a **quantity** is the unit of work. (2) Most runs are a
**subset** of the data, such as today's orders or changed prices. (3) **Reprint** is routine: one
label jammed, or one badge was misspelt. (4) The costly failures are **silent**: a wrong value, a
duplicate serial, a dropped zero, a barcode that will not scan. None of them crash the app. (5) Two
kinds of stock dominate: **sheets** (alignment, partial sheets) and **thermal rolls** (one label per page, DPI).

---

## (b) Competitor teardown

| App | Data merge and mapping | Qty per row / serials | Preview before print | Reprint / history | Operator mode | Users love / hate | Take or avoid |
|:--|:--|:--|:--|:--|:--|:--|:--|
| **BarTender** (Seagull) | Database connection; fields bound in designer; query prompts | Copies and serial numbers can come from a data field; serialisation per record is fiddly: one user's print button stayed disabled with database-defined serial quantities ([forum](https://support.seagullsoftware.com/hc/de/community/posts/213155368-Using-A-Query-Prompt-With-Db-Defined-Serialization)) | Print Preview pages through the job, but record browsing is a separate **Select Records** dialog with a sortable table ([help](https://help.seagullscientific.com/11.6/en/Content/Print_SelectRecordsDialog.htm)); Print Station shows only the first record by default ([forum](https://support.seagullsoftware.com/hc/es/community/posts/360007429034-Showing-preview-in-print-station)) | **Reprint Console** with a preview of already-printed items ([help](https://help.seagullscientific.com/2019/en/Subsystems/ReprintConsole/Content/HID_Pane_Preview.htm)) | Data entry forms at print time and Print Station ([help](https://help.seagullscientific.com/2021/en/Content/mod_prompt_prompt.htm)) | Love: power, barcodes. Hate: "frustrating to deal with all the ins and outs of formatting", steep curve for advanced use, support ([Capterra](https://www.capterra.com/p/80556/BarTender/reviews/), [G2](https://www.g2.com/products/BarTender/reviews)) | **Take** Reprint Console and Select Records. **Avoid** preview and record selection living in two places. |
| **NiceLabel / Loftware** | Designer binds database fields to objects ([help](https://help.nicelabel.com/hc/en-001/articles/4402152656273)) | Quantity "from variable", usually a database field ([NiceWatch manual](https://www.manualsdir.com/manuals/784251/quicklabel-nicewatch.html?page=47)); global counters shared across labels | Forms; step through every serialised label variation ([release notes](https://help.nicelabel.com/hc/en-001/articles/10989437429137-New-in-Managed-Design-Controlled-Print)) | **Print History**: status, label, quantity, time and every variable value, with filters and reprint ([help](https://help.nicelabel.com/hc/en-001/articles/4405497944209)); log has user, workstation, printer, template ([page](https://www.nicelabel.com/ja/Solutions/Applications/System-Management/Printing-logging)) | Web/desktop forms, controlled print | Enterprise price; heavy setup **[unverified, no review mined]** | **Take** the history record contents (each label's values) and global counters. |
| **ZebraDesigner 3** | Essentials (free): keyboard input, date/time, counters; one database and one table. Professional: database connectivity, data manipulation and concatenation ([fact sheet](https://www.zebra.com/content/dam/zebra_dam/en/fact-sheet/zebra-designer-fact-sheet-en-us.pdf)) | Counters in Essentials; database-driven in Pro | Basic | **[unverified]** | "Pick database records at print time" (Pro) | Paywall for data features | **Take** record picking at print time. Our free tier already beats Essentials. |
| **Brother P-touch Editor** | XLS/MDB/CSV/TXT; one database per template; up to 65,000 records ([Brother](https://support.brother.com/g/s/es/dev/en/print/database_editor/index.html)) | Record range (first to last) | Database pane beside the layout | **[unverified]** | Templates transferred to printer; print from the printer's LCD by record range | Windows-only depth | **Take** "print record range" and the database grid beside the layout. |
| **DYMO Connect** | Import Excel/CSV; one label per row | **No copies per row**: users duplicate rows or use "All / Current / 1-3,5" ([Square](https://community.squareup.com/t5/Questions-How-To/Dymo-Batch-Printing/td-p/606883)) | Smart Paste has no preview, users report | Address book lost in the move from DYMO Label ([Sam's Club reviews](https://www.samsclub.com/reviews/product/13879664629?page=9)) | None | Hate: "a giant pain", updates broke saved layouts, DYMO itself told users to go back to DLS 8.7.4 ([Staples](https://www.staples.com/ptd/review/796637)) | **Avoid** breaking saved files and dropping features users rely on. |
| **Avery Design & Print Online** | Upload spreadsheet; pick fields; limit about 3,000 rows, 20 columns, 600 KB ([Avery](https://avery.com/help/article/spreadsheet-error-message-when-uploading-file-too-big)) | No | Per-record view | Saved projects | None | Merges fail on dirty data (fix: paste values into a new sheet, [Avery](https://www.avery.com/help/article/merge-not-working)); times turn into dates ([Avery](https://avery.com/help/article/time-turns-into-a-date-mail-merge)); Google Contacts exports exceed 20 columns | **Take** the test-sheet habit. **Avoid** type guessing on import and arbitrary limits. |
| **Label LIVE** | Excel/CSV, Google Sheets link (beta) ([guide](https://label-live-web-v2.vercel.app/guides/how-to-print-labels-from-google-sheets)) | **Label Copies → pick any column**; a blank cell prints nothing ([FAQ](https://label-live-web-v2.vercel.app/faqs/printing/how-can-i-print-the-number-of-copies-from-an-excel-spreadsheet)) | Live update as you type | **[unverified]** | Print tab | Love: "really easy to import spreadsheet data" ([Capterra](https://www.capterra.com/p/182776/Label-LIVE/reviews/)). Rows by number, range (1-4), search, or matching column data ([FAQ](https://label-live-web-v2.vercel.app/faqs/data/how-can-i-select-rows-to-print)). Pages hosted on a vercel preview domain, so treat as **[unverified]** | **Take** copies from any column, blank = 0, row ranges and search. The closest competitor to our Fill page. |
| **Labeljoy** | Excel, Access, MySQL, Oracle, SQLite ([Capterra](https://www.capterra.com/p/143644/LabelJoy/)) | **[unverified]** | **[unverified]** | **[unverified]** | No | Windows only; trial watermark ([G2](https://g2.com/products/labeljoy/reviews)) | Shows the bar for data sources is wide. Not a design lead. |
| **Canva Bulk Create** | CSV/XLSX, Sheets; 300 rows ([Canva](https://www.canva.com/help/bulk-create/)) | No | One design per row | No | No | Paid tier; no sheet-label layout; overflow fixed by hand | **Avoid** one-design-per-row. Labels are a sheet of rows. |
| **Google Docs/Sheets add-ons** (Labelmaker etc.) | Header row = merge fields; 5000+ templates ([Marketplace](https://workspace.google.com/marketplace/app/labelmaker_create_print_labels/585829216542)) | No | Generates a Doc | No | No | Huge reach (vendor says 6M users); data stays in Google | **Take** "your sheet's first row are your fields". We already match this. |

**Where Neo can win:** free and offline, live Google Sheets and Redash, a quantity column, ZPL
direct, a kiosk build, a CLI with preflight. Paid tools get two things right that free tools do
not: **print history with reprint** and **checks before printing**. Those are the gaps to close.

---

## (c) Design principles

1. **The row is the unit of work; the label is a view of a row.** Every screen that shows a label
   can show it for a real row. Placeholders (`${price}`) are a design-time aid, never the default
   preview of a job.
2. **What you see is what prints.** The Fill preview, the designer's "Show row data" view and the
   printed output come from one renderer and one row set. If a preview cannot be exact (e.g. the
   driver scales), say so.
3. **Fail before paper.** Every print runs the same preflight as `glabelsneo` (`glabelsneo/Executor.cpp:862`).
   Errors block. Warnings are counted and shown once, with "Print anyway". A bad row in a batch of
   500 must not waste half a roll; this repeats the README's own promise for the CLI.
4. **Never change data silently.** Treat every cell as text. Never drop a leading zero, turn a time
   into a date, or round a number. Looser column matches are suggestions, never applied (already
   the case, `model/ColumnMatcher.cpp`).
5. **One data model.** Source → columns → bindings → rows (qty, print) → job. Merge, Variables and
   Fill are three views of it, not three features.
6. **The operator never sees the designer.** Kiosk and "Fill only" flows use task words (Find,
   Quantity, Print, Reprint) and never mention fields, merges or templates.
7. **Reprinting is cheaper than retyping.** Every job is recorded with its row values and can be
   reprinted whole or in part.
8. **Keyboard and scanner first.** Every action has a keyboard path. A barcode scanner (keyboard
   wedge: types characters, then Enter) can find a row and print it.
9. **Respect the stock.** Know whether it is a sheet or a roll. On sheets, track partial sheets and offer
   a plain-paper test. On rolls, one label per page and printer DPI.

---

## (d) Ideal end-to-end flows

Microcopy is in quotes and is final unless a translator objects. Sentence case, no exclamation
marks, no "please" (in line with `docs/ribbon-ui/SPEC.md` voice rules).

### F1. Connect or import

1. **Entry points:** Home → Data → "Add data…" (one split button: Google Sheets…, Redash…, CSV or
   Excel file…, Type rows by hand). The Content panel Data tab, when empty, shows the same choices.
2. **Empty state (Data tab, no source):**
   "Fill labels from a spreadsheet. Connect a Google Sheet, a Redash query or a CSV/Excel file, then
   drag a column onto the label." Buttons: "Google Sheets…", "Redash…", "File…", "Type rows".
3. **Dialog** asks for the source, then shows a **5-row preview grid** with the header row and the
   checkbox "First row is column names" (default on; auto-off when row 1 looks like data, e.g. all
   numeric).
4. **Loading:** inline spinner in the Data tab header: "Loading rows from *Stock list*…" with
   "Cancel". It does not block the window. Over 3 s: show the row count so far.
5. **Success:** "Connected to *Stock list* · 214 rows · 6 columns". Columns appear with a sample value.
6. **Errors** (each names the fix):
   - Not signed in: "Not signed in to Google on this computer. Sign in…" (button).
   - No access: "Your Google account can't open this sheet. Ask its owner to share it with *you@x*, or use a public link."
   - Empty: "The sheet *Orders* has no rows below the column names."
   - Duplicate headers: "Two columns are called *Name*. The second is shown as *Name (2)*."
   - File locked or open in Excel: "*stock.xlsx* is open in another program. Close it and try again."
7. **Data hygiene on import (never silent):** all values are read as text. Cells that look like
   numbers but have leading zeros keep them. If Excel stored a number in a column where other rows
   have leading zeros (e.g. ZIP `2134` among `02134`), show a warning chip on the column:
   "Some values may have lost leading zeros (e.g. 2134). Check the source." Excel's zero loss is a
   well-known trap ([TidBITS](https://tidbits.com/2023/03/16/dealing-with-leading-zeroes-in-spreadsheet-data/),
   [Microsoft forum](https://techcommunity.microsoft.com/discussions/excelgeneral/csv-file-is-dropping-zeros-on-zip-codes-when-imported/3717395/replies/3717544)).

### F2. Map columns to fields

1. Each column shows a status: "On label", "Fills ${price}", "Not on label", or "Quantity" / "Print".
2. **Needs a column** lists fields no column fills. Each has a combo box: the columns, "Leave blank",
   and "Type a fixed value…". A probable match shows as a one-click suggestion "Use *Unit price*",
   never applied on its own (as built).
3. **Quantity column** is chosen, not assumed: "Quantity comes from: [Qty ▾] / [Same for every row: 1]".
   Auto-pick a column named Qty, Quantity, Copies, Count (case- and punctuation-insensitive);
   otherwise default to 1. Blank or 0 means **print none** (Label LIVE does the same).
4. Mapping is saved in the `.glabels` file (as built) and survives a column being renamed in the
   source: if the saved column disappears, the field returns to "Needs a column" with
   "The column *Unit price* is no longer in the sheet."

### F3. Design with data

1. Drag a column onto empty canvas → new text `${column}`; onto text/barcode/image → bind (as built).
   Keyboard path: select an object, focus the column, press Enter (as built).
2. **Show row data** is **on by default once a source has rows.** The row stepper says
   "Row 3 of 214 · *SKU-0042*" (first column value as identifier). Shortcuts: Ctrl+Alt+Right / Left.
3. **Live problem markers on the canvas** for the shown row: a red outline and a tooltip on a barcode
   whose value is invalid for its symbology ("*12345* is not a valid EAN-13: it needs 12 or 13 digits"),
   an amber outline on text that overflows its box ("Text doesn't fit for this row").
4. **"Check all rows"** button in the Data tab: runs preflight across every row and lists the problem
   rows ("3 rows have problems"), clicking one jumps the stepper to it. This is the design-time
   twin of F6's preflight.
5. **Blank lines:** a text line that contains only fields that are all empty is removed (address
   line 2). Toggle per text object: "Remove lines whose fields are empty" (default on for new
   objects). **[unverified]** whether Neo kept upstream's skip-empty-line behaviour
   ([upstream docs](https://help.gnome.org/users/glabels/stable/mergeskipfields.html.en)); I did not find it in `model/`.

### F4. Preview

- One preview mode switch on the Fill page: "What will print" (default), "Selected row", "All rows" (as built).
- The page preview labels each label with its row number on hover, and the footer states:
  "Will print **37 labels** from **12 rows** on **2 sheets**, starting at position 5."
- Sheets: the preview greys out positions skipped by "Start at position".
- Thermal: preview at printer DPI (as built for Zebra). Same for any roll printer once DPI is known.

### F5. Choose rows and quantities

1. Table columns: ☐ Print, Qty, Status, then data columns. Status is "Not printed", "Printed 14:02",
   "Problem".
2. **Selecting rows:** header checkbox (all / none), "Select rows… " accepts `1-4, 9, 12-` (as Label
   LIVE does), a search box filters by any column (Ctrl+F), and "Only unprinted" is a toggle.
3. Qty edits accept 0. Bulk set: select rows, type a number, Ctrl+Enter applies it to all selected.
4. Paste from a spreadsheet (Ctrl+V) appends rows, mapping pasted columns by header if the first
   pasted line matches column names.

### F6. Print

1. **Preflight** (always, < 1 s for 1,000 rows, async with progress above that):
   - Errors (block): invalid barcode value; field with no column and not "Leave blank"; printer
     offline or missing; Qty is not a number; serial would repeat a number already printed.
   - Warnings (confirm): text overflow; empty value in a field marked "required"; data source refresh
     failed, so the last loaded rows are used (as built, `FillView.cpp:1730`).
2. **Confirm sheet** (skipped for jobs of ≤ 10 labels unless warnings exist, configurable):
   "Print 37 labels to *ZDesigner GK420d*?" with a summary line per problem and buttons
   "Print", "Fix problems", "Cancel". For sheets, also: "Print a test page on plain paper first" link
   (Avery recommends a plain-paper test; [Avery](https://www.avery.com/help/article/practice-test-sheet)).
3. **Progress:** non-modal bar in the status bar: "Printing 12 of 37…" with "Stop". Stop means no
   further labels are sent; the job record states what was sent.
4. **After printing:**
   - Printed rows get Status "Printed 14:02" and their Print box is **cleared**, to prevent a double print.
     One toast: "Printed 37 labels. Undo uncheck · View history".
   - Sheets: "Start at position" advances to the next free position when the last sheet was partial,
     with the note "Continuing on the partly used sheet (position 6). Reset to 1."
   - Counters store their next value in the project (see F7).

### F7. Reprint and audit

- **History** (Data → History, Ctrl+H on the Fill page): newest first. Each job: time, user (OS
  account), label file, printer, rows, labels, result. Expand to see each label's values (NiceLabel
  records each variable value, [help](https://help.nicelabel.com/hc/en-001/articles/4405497944209)).
- Actions: "Reprint all", "Reprint selected labels" (e.g. label 17 of 37 jammed), "Copy to Fill"
  (re-load those rows for editing).
- Reprints are recorded as new jobs with "Reprint of job #142". Serial counters do **not** advance
  on reprint; reprint must reproduce the same values.
- Storage: local file (JSON lines) next to the settings; retention setting (default 90 days, 10,000
  jobs). Export CSV. Not in the `.glabels` file.
- **Serial counters persist:** after a job the counter's next value is saved, and the next job
  starts from it. "Next serial: 1043 · Reset…".

### F8. Kiosk (operator)

1. Opens straight to a large search box: "Scan or type to find a product". A scanner's Enter selects the
   only match, sets Qty to 1 and focuses Qty. Enter again prints.
2. The table shows only operator columns (locked columns are read-only, as built).
3. Prominent buttons: "Print (Enter)", "Reprint last (Ctrl+R)", "Clear".
4. After a print: "Printed 3 × *Blue Jeans 32/34*" stays on screen for 5 s, and focus returns to search.
5. Errors use plain words: "This product has no barcode number. Ask a supervisor." Never a field name.
6. Printer offline: red banner "The printer *Zebra-Front* is not responding. Check it's on and has labels."

---

## (e) Behaviour checklist (testable requirements)

IDs are stable; tests should cite them.

### Home / designer

- **HD-1 MUST** Home → Data offers every source type (Sheets, Redash, CSV/Excel, typed rows) from one place.
- **HD-2 MUST** When a source has ≥1 row, Show row data is on by default for newly opened projects that have mappings.
- **HD-3 MUST** For the shown row, an invalid barcode value is drawn with a red outline plus a reason tooltip, not just "Invalid barcode data".
- **HD-4 SHOULD** Text that overflows its box for the shown row gets an amber outline.
- **HD-5 MUST** Row stepper: Ctrl+Alt+Left/Right; label reads "Row N of M · <first column value>".
- **HD-6 MUST** Dropping a column is one undo step (as built); the drop target is outlined during drag (as built).
- **HD-7 SHOULD** "Remove lines whose fields are empty" per text object, default on.

### Content panel → Data tab

- **DP-1 MUST** The empty state shows one sentence and the source buttons (copy in F1.2).
- **DP-2 MUST** Every column shows its name, a sample value from the current row, and one status.
- **DP-3 MUST** "Needs a column" offers columns, "Leave blank", "Type a fixed value…"; suggestions are never auto-applied.
- **DP-4 MUST** Quantity source is explicit and any column can be chosen; blank/0 prints none.
- **DP-5 MUST** Every column is reachable by Tab/arrow keys; Enter inserts into the selected object; each item has an accessible name "Column <name>, sample <value>, <status>".
- **DP-6 MUST** Loading and error states are inline in the tab, never modal; errors include the fix action as a button.
- **DP-7 SHOULD** "Check all rows" lists problem rows; activating one jumps the row stepper.
- **DP-8 SHOULD** A column whose values look like they lost leading zeros shows a warning chip.

### Data → Fill

- **FL-1 MUST** Preflight runs before every print path (Print, Send to Zebra, System dialog) and shares its checks with `glabelsneo`.
- **FL-2 MUST** Errors block printing and name the row and field ("Row 12, ${ean}: *12345* is not a valid EAN-13").
- **FL-3 MUST** Qty accepts 0; 0 or blank prints nothing for that row.
- **FL-4 MUST** After a successful print the printed rows are unchecked and marked "Printed <time>"; one Undo restores the checks.
- **FL-5 MUST** The footer states labels, rows, sheets/pages and start position before printing.
- **FL-6 MUST** On sheet stock, after a print ending on a partial sheet, Start at position advances, with a visible "Reset to 1".
- **FL-7 SHOULD** Row filter (Ctrl+F), range selection ("1-4, 9"), "Only unprinted".
- **FL-8 SHOULD** Ctrl+V pastes rows from a spreadsheet.
- **FL-9 MUST** A confirm sheet appears when the job is > 10 labels or has warnings, and always on the first print of a session to a given printer.
- **FL-10 MUST** Print progress is non-modal and stoppable; the record says how many were sent.
- **FL-11 MUST** History lists every job with its row values; Reprint all / selected works without the source being reachable.
- **FL-12 MUST** Serial counters persist their next value across jobs and app restarts; reprints do not advance them.
- **FL-13 SHOULD** "Print test page" on sheet stock prints page 1 with outlines on plain paper.
- **FL-14 SHOULD** Rows typed or edited by hand are saved with the project (or the user is warned on close that they will be lost).

### Kiosk

- **KI-1 MUST** Opens with focus in a "Scan or type to find" box; a scanner's Enter selects a unique match.
- **KI-2 MUST** Enter prints the selected row(s); Ctrl+R reprints the last job.
- **KI-3 MUST** Same preflight as FL-1; operator error copy never shows `${field}` names.
- **KI-4 MUST** Printer state is shown persistently; offline blocks Print with an explanation.
- **KI-5 SHOULD** Live sources (Sheets/Redash) refresh on open and before print, as in the designer.
- **KI-6 SHOULD** Admin can see history; operators can reprint only their own last N jobs.
- **KI-7 MUST** Buttons are at least 44 × 44 px; the app is usable at 150% scaling on a 1366×768 screen.

### Accessibility and keyboard (all screens)

- **A11Y-1 MUST** F6 / Shift+F6 cycle ribbon → canvas → Content panel → status bar (Microsoft says apps must implement F6 themselves, [Microsoft Learn](https://learn.microsoft.com/en-us/windows/apps/design/accessibility/keyboard-accessibility)).
- **A11Y-2 MUST** Every ribbon command has an access key (Alt key tips) and every icon-only button has an accessible name and tooltip (already required by `docs/ribbon-ui/SPEC.md` §11).
- **A11Y-3 MUST** No action needs drag-and-drop or a chord beyond standard modifiers ([Microsoft keyboard guidelines](https://learn.microsoft.com/en-ie/Windows/Win32/uxguide/inter-keyboard)).
- **A11Y-4 MUST** Status changes (loaded, printed, error) are announced to screen readers (Qt `QAccessibleEvent` or an accessible live label).
- **A11Y-5 MUST** Problem state is never colour-only: red/amber outlines also carry an icon and text.
- **A11Y-6 SHOULD** Table rows announce "Row 12, Qty 3, will print, SKU-0042".

---

## (f) Gap analysis vs. gLabels Neo today

> **Implementation status as of `ebe786e` (post-`v1.9.0`, PRs #43, #45, #46):**
> - **Closed (11 of 19):**
>   - **#1 (GUI portion):** Pre-print checks (unmapped fields, invalid barcodes, duplicate-batch warning) run in `FillView`. *(Still open: unify GUI, CLI, and kiosk into one shared `model/` preflight module and add barcode validity to `glabelsneo` CLI.)*
>   - **#2:** Opt-in runtime "Continue numbering from last job" with Reset.
>   - **#3:** Local JSONL Print History dialog with safe Reprint (unlinks live source, never auto-prints).
>   - **#4:** Quantity `0` prints nothing.
>   - **#5:** Duplicate-batch safeguard / printed state tracking.
>   - **#6:** Recognizes `Quantity`, `Copies`, `Count`, and `Print?` column aliases.
>   - **#7:** CSV, TSV, Excel, JSON, JSON Lines, colon-separated, and header-less files work as saved `File` sources in the `Object | Data` panel.
>   - **#8:** Data, Fill, Merge, and classic Print consolidated into `Object | Data` + unified **Print** tab + modal Variables (`Ctrl+4`); legacy `MergeView` and `PrintView` deleted in PR #46.
>   - **#9:** Row filter + Check all / Uncheck all in Print tab.
>   - **#10:** `Start at position` auto-advances on physical sheet printers (not PDF/virtual).
>   - **#16:** `F6` / `Shift+F6` pane cycling implemented.
> - **Still open (8 + partial #1):** #1 (shared `model/` preflight + CLI barcode validation), #11 (optional large-batch confirm on standard printers), #12 (kiosk search/scan, reprint, static Excel), #13 (`Ctrl+V` paste into Print table), #14 (persisting manually typed rows), #15 (text-overflow warning), #17 (Excel leading-zero check/warning), #18 (plain-paper test print & printer X/Y offset calibration), #19 (blank-line suppression verification).

Ranked by user impact (H/M/L) then effort (S ≤ 2 days, M ≤ 1–2 weeks, L > 2 weeks). *(Historical snapshot from 2026-11-27 prior to PRs #45–#46:)*

| # | Gap | What the code does today | Impact | Effort |
|:--|:--|:--|:--|:--|
| 1 | **No preflight in the GUI** | `FillView::onPrintButtonClicked` (`glabels/FillView.cpp:994`) refreshes the source, builds records and prints immediately. Unmapped fields only show a strip (`FillView.cpp:701`). An invalid barcode is drawn as a placeholder in the editor (`model/ModelBarcodeObject.cpp:412`); what it prints is **[unverified]**. The CLI preflight (`glabelsneo/Executor.cpp:862`) is not shared and does **not** check barcode validity either. | H | M: extract a `Preflight` into `model/` and use it from the GUI, kiosk and CLI |
| 2 | **Serial counters restart every job** | `PageRenderer` copies variables from the model per render (`model/PageRenderer.cpp:310,367,442`); the increments never go back to the model. Asset tags and lot serials repeat across runs. | H | M |
| 3 | **No print history / reprint** | No history or job log in `glabels/`, `model/` or `glabels-fill/` (searched for history/audit/reprint). | H | M (local JSONL log + dialog); L with per-label preview |
| 4 | **Qty 0 is forced to 1** | `FillJobModel::setData` sets `quantity = (q < 1) ? 1 : q` (`glabels/FillJobModel.cpp:269`). A row with 0 still prints one label. | H | S |
| 5 | **Print flags stay checked after printing** | Nothing in `FillView.cpp` clears checks or records a printed state after `mRenderer.print`. Easy to print the same batch twice. | H | S |
| 6 | **Quantity column must be named Qty** | `ColumnMatcher.cpp:48` recognises only "Qty" and "Print". "Quantity", "Copies" etc. are treated as data. | M | S |
| 7 | **CSV/Excel/typed rows are not a source in the Data tab** | The Data tab shows columns only when `externalDataSource().isValid()` (`glabels/ribbon/ContentPanel.cpp:985`); its copy names only Google Sheets and Redash (`ContentPanel.cpp:838`); Home → Data has only those two (`MainWindow.cpp:1013,1020`). CSV/Excel import lives only on the Fill page (`FillView.cpp:851,897`). The most common sources (CSV, Excel) miss the new designer flow. | H | M |
| 8 | **Three data concepts** | Merge page (nine legacy formats), Variables page and Fill page coexist (`docs/ribbon-ui/SPEC.md` §Data, Ctrl+3/4/5). Users must learn which to use. | M | L (merge into one Data model; keep legacy formats as importers) |
| 9 | **No row search / range / "only unprinted"** | No filter or search in `FillView.cpp`. Retail and badge jobs are subsets. | M | S–M |
| 10 | **Start position does not advance** | `startPositionSpin` is set only by its range (`FillView.cpp:596`); never advanced after a partial sheet. | M | S |
| 11 | **No confirm step on standard printers** | Zebra gets a bitmap preview dialog (`docs/FILL-AND-DEPLOY.md`, ZPL section); other printers print at once (`FillView.cpp:1031`). Inconsistent and risky for big runs. | M | S |
| 12 | **Kiosk: no find/scan, no reprint, CSV only** | `glabels-fill/FillWindow.cpp` has no search or lookup; Excel is omitted in the static build (`docs/FILL-AND-DEPLOY.md`); data source is a file chosen at build time. | M | M |
| 13 | **No paste into the Fill table** | No clipboard handling in `FillView.cpp` or `FillJobModel.cpp`. | M | S |
| 14 | **Fill rows are not saved with the project** | No fill rows written in `model/XmlLabelCreator.cpp`; rows live in `Model::fillRows()` (`model/Model.cpp:457`). Typed rows are lost on close **[partly verified: I did not run the app]**. Live sources survive because they re-fetch. | M | M |
| 15 | **No text-overflow warning** | Only "Shrink text to fit when printing" exists (ribbon spec). Long ingredient lists clip silently. | M | M |
| 16 | **Keyboard: no F6 pane cycling** | No `Key_F6` handling anywhere in `glabels/`. Only 5 `setAccessibleName` calls in `FillView.cpp` + `ContentPanel.cpp`. | M | S–M |
| 17 | **No leading-zero / type warning on import** | **[unverified]** whether QXlsx returns numeric cells as numbers (losing zeros). CSV import is text, so safe. | M | S |
| 18 | **No plain-paper test print / printer offset** | No print offset or calibration setting found (searched `glabels/`, `model/`, `printing/`). | L | S (test page) / M (offset) |
| 19 | **Blank-line suppression** | Not found in `model/` **[unverified]**; upstream documents it. | M if missing | S |

**Already right (keep):** suggestions never auto-applied, column choices saved in the project, one-undo
drops with an outlined target, refresh-before-print with a fallback dialog (`FillView.cpp:1730`),
credentials in the OS keychain, ZPL at native DPI, locked operator columns, "Will print N items on M
pages" (`FillView.cpp:756`).

**Recommended order:** 4, 5 (S, high impact, this branch) → 1 (shared preflight) → 7 (CSV/Excel into
the Data tab) → 2 and 3 together (counters and history share a job record) → 6, 10, 11, 13 → kiosk (12) → 8.

---

## (g) Open questions

1. **Who is the primary user for v1 of this flow:** the maker (sheets, mixed roles) or the operator (kiosk, thermal)? It changes the defaults for confirm dialogs and Show row data.
2. **History scope:** per machine (simple, offline) or shared (network folder or a server)? Regulated users (job 9) need tamper-evident, shared logs. Is that out of scope?
3. **Should typed Fill rows be saved in the `.glabels` file**, or in a sidecar file? Saving them makes files carry data (privacy for address lists).
4. **Counters vs. live sources:** if the sheet already holds serials, should the app ever own a counter? Proposal: a counter is only offered when no column fills that field.
5. **Merge page retirement:** which of the nine legacy merge formats have real users? We need telemetry-free evidence (issues, forum).
6. **Is "Qty blank = 0" safe for existing users** whose CSVs leave Qty blank and expect 1? Possibly default to 1 for blank, 0 for "0". Needs a decision and a migration note.
7. **Kiosk data refresh:** should a kiosk built with a Google Sheet need its own sign-in on each machine, or use a public link only?
8. **Barcode validation depth:** check digits and length only, or full GS1 AI syntax (job 2)? Zint can validate GS1; whether the Neo build enables it everywhere is **[unverified]**.
9. **Medical/lab use:** do we say clearly in the docs that Neo is not validated for patient-identification labelling?
10. The w01 to w06 screenshots were missing. Re-check the flows above against them when they exist.
