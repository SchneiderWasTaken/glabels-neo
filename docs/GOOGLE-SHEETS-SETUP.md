# Google Sheets OAuth & Picker Setup Guide

gLabels Neo supports two ways to read live Google Sheets, from **Home → Data → Connect → Google Sheets…** or **Print → Live data → Connect → Google Sheets…**:

1. **Public link (zero setup)** — Works immediately for any spreadsheet shared as *"Anyone with the link can view"*.
2. **Sign in with Google (any Gmail or Google Workspace user)** — Uses OAuth 2.0 (RFC 8252 loopback + PKCE) with the non-sensitive `drive.file` scope + Google Picker so any Google user can link private or Workspace spreadsheets and always print from the latest version without triggering Google's annual CASA security audit.

---

## One-Time Google Cloud Setup

### 1. Create a Google Cloud Project
1. Go to [Google Cloud Console](https://console.cloud.google.com/) and create a project (e.g. `glabels-neo`).

### 2. Enable APIs (*APIs & Services → Library*)
Enable these three APIs:
- **Google Sheets API**
- **Google Drive API**
- **Google Picker API**

### 3. Configure the OAuth Consent Screen (*Google Auth Platform → Branding / Audience / Data Access*)
- **App name:** `gLabels Neo`
- **User support email:** your contact email
- **Audience:** **External** (allows both personal Gmail and any Google Workspace account)
- **App home page:** `https://glabelsneo.johnschneider.dev/` (a domain the project owner controls: see the note below)
- **Privacy policy link:** `https://glabelsneo.johnschneider.dev/privacy/` (built automatically by `site/build.py`)
- **Authorized domains:** `johnschneider.dev`
- **Scopes (Data Access):**
  - `openid`
  - `email`
  - `https://www.googleapis.com/auth/drive.file` *(non-sensitive — avoids CASA audit)*
- **Test users:** Add your Google accounts while in **Testing** mode (note: refresh tokens expire after 7 days in Testing mode until you click **Publish App** and finish standard brand verification).

**Checklist: exactly what to paste into Google Auth Platform → Branding** (before you click **Publish App**):
- [ ] **App name:** `gLabels Neo`
- [ ] **User support email:** the support address you want users to see (your choice)
- [ ] **Application home page:** `https://glabelsneo.johnschneider.dev/`. Google's review checks that this page links to the privacy policy; the footer of every page now does.
- [ ] **Application privacy policy link:** `https://glabelsneo.johnschneider.dev/privacy/`
- [ ] **Authorized domains:** `johnschneider.dev` (the domain the home page is on; see the note below)
- [ ] **Developer contact information:** your email address. Google sends review and policy notices here.

> **Note: the home page must be on a domain you own.** Google checks that you own the home page's domain (in Google Search Console, with the same Google account that owns the Cloud project) and rejects a `github.io` address with *"The website of your home page URL is not registered to you"*, because `github.io` is a public suffix that nobody can verify. What works, and what this project uses:
> 1. Point a subdomain of a domain you control at GitHub Pages with a `CNAME` record (here `glabelsneo` → `schneiderwastaken.github.io`), then set it as the custom domain in the repository's **Settings → Pages** and enforce HTTPS once GitHub has issued the certificate.
> 2. Build the site for that domain by setting the repository variables `SITE_ORIGIN` to the origin (here `https://glabelsneo.johnschneider.dev`) and `SITE_BASE` to `/`. Do not leave `SITE_BASE` empty: the workflow treats an empty variable as unset and falls back to `/glabels-neo`. (In Git Bash, `gh variable set SITE_BASE --body "/"` is rewritten to a Windows path; run it with `MSYS_NO_PATHCONV=1`.) Then run the **Site** workflow.
> 3. Verify the domain (a DNS TXT record) in Search Console, add it under Branding → Authorized domains, and use the home page and privacy URLs above. After saving, choose **Request re-verification** and allow up to 24 hours.

### 4. Create the Desktop OAuth Client ID (*Credentials → Create Credentials → OAuth client ID*)
- **Application type:** **Desktop app** (automatically allows `http://127.0.0.1:<port>/callback` loopback redirects)
- **Name:** `gLabels Neo Desktop`
- Save the generated **Client ID** and **Client Secret**.

### 5. Create the Google Picker API Key (*Credentials → Create Credentials → API key*)
- Click **Edit API key**:
  - **API restrictions:** Restrict the key to **Google Picker API** only. This is the restriction that matters.
  - **Application restrictions:** **None**. The picker page is served by gLabels Neo itself at `http://127.0.0.1:<random port>/picker`, so there is no fixed website to list. The key is compiled into the app and is not a secret; restricting it to the Picker API keeps it from being used for anything else.
- Optionally set a low daily quota on the Picker API for this project.
- Save the **API Key**.

#### How the picker works
"Pick a Google Sheet…" starts a one-off web server on `127.0.0.1` (random port) and opens
`http://127.0.0.1:<port>/picker?n=<one-time code>` in the browser. The app serves that page once, with the
short-lived access token inside the page itself, so the token never appears in a URL, browser history,
process arguments or any website. The page loads Google's Picker script, and the chosen sheet comes back to
`/picked` on the same port. The server only answers requests whose `Host` is `127.0.0.1`, and both the
sign-in and picker listeners close after 5 minutes or when the dialog closes.

---

## Wiring Into Builds & Releases

### GitHub Actions Release Builds (`.github/workflows/release.yml`)
Add these in **GitHub Repository Settings → Secrets and variables → Actions**:

| Kind | Name | Value |
| :--- | :--- | :--- |
| **Secret** | `GOOGLE_CLIENT_ID` | Your Desktop OAuth Client ID (`<projectNumber>-...apps.googleusercontent.com`) |
| **Secret** | `GOOGLE_CLIENT_SECRET` | Your Desktop OAuth Client Secret |
| **Variable** | `GOOGLE_PICKER_API_KEY` | Your Picker-API-restricted Google Picker API key |

Also ensure GitHub Pages is enabled (`PAGES_ENABLED = true`) so `/privacy/` is live (Google requires it for the consent screen).

### Local Development / Testing Without Rebuilding
You can test Google Sign-In and Picker locally at any time by exporting environment variables before launching `glabels-qt`:

```powershell
$env:GLABELS_GOOGLE_CLIENT_ID     = "<your-client-id>"
$env:GLABELS_GOOGLE_CLIENT_SECRET = "<your-client-secret>"
$env:GLABELS_GOOGLE_PICKER_API_KEY = "<your-picker-api-key>"
```
