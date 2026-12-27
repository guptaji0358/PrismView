# SEO Report

```yaml
meta:
  status: review_required
  audited_at: 2026-12-27
  pages_checked: 1 (website/index.html)
  canonical_domain_status: owner_input_required
```

## metadata_checklist

| Check | Result | Notes |
| :--- | :--- | :--- |
| `<html lang>` | Pass | `lang="en"` (existing) |
| `<title>` | Pass | "PrismView - 3D Model Viewer and Converter" (unique) |
| Meta description | Pass | 145 characters, within the 140–160 target |
| Viewport | Pass | Existing |
| Canonical | Owner input | Not written. No confirmed production domain |
| Open Graph | Partial | `og:title`, `og:description`, `og:type` added. `og:url` and `og:image` omitted |
| Twitter card | Partial | `summary` card with title and description. No image |
| Favicon | Pass | 256px PNG (existing) |

## structured_data

JSON-LD `SoftwareApplication` added to `<head>`, parsed as valid JSON.

- Included, all from verified evidence: `name`, `description`, `applicationCategory` ("MultimediaApplication"), `operatingSystem` ("Windows"), `softwareVersion` ("0.1.0", from CMake), `codeRepository` (git remote).
- Deliberately omitted: `offers`, `downloadUrl`, `aggregateRating`, `review`, `license`. None is verified.
- `applicationCategory` is my choice from schema.org's list, not a value confirmed by the owner. Owner to confirm.

## heading_and_semantic_audit

- One `<h1>` (the app name) — pass.
- Sections use `<h2>`, cards use `<h3>`. No skipped levels — pass.
- Landmarks: `header`, `nav` (labelled), `main`, `section` with headings, `footer` — pass.
- Images: the header icon has `alt=""` because the brand name sits next to it (decorative). The screenshot frame is a labelled `role="img"` placeholder.

## sitemap_and_robots_status

- `website/robots.txt`: created. `User-agent: *` and `Allow: /`. No `Sitemap:` line.
- `sitemap.xml`: **not created**. It needs a confirmed production domain, and no domain is verified. Not guessed.

## issues_found_and_fixed

1. Title was the bare app name. Changed to include a descriptor for search results.
2. Description was too short for the target range. Rewritten to 145 characters.
3. Added Open Graph and Twitter tags, JSON-LD, and `robots.txt`.
4. No edits to visible copy or to the design.

## owner_input_required

1. Production canonical domain (needed for `canonical`, `og:url`, and `sitemap.xml`).
2. Open Graph image at 1200x630. None exists yet (see `asset-manifest.json` missing slots). Add `og:image` and `twitter:image` once a real image is supplied.
3. Confirm `applicationCategory` and the `softwareVersion` used in the JSON-LD.
4. Search-engine verification meta tags, if the owner wants them.

## follow_up

- `quality-assurance`: confirm the JSON-LD and meta changes, and the Open Graph preview once an image exists.
- `asset-management`: a 1200x630 OG image is a missing slot.
