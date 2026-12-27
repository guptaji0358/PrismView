# QA Report

```yaml
meta:
  status: pass_with_owner_items
  audited_at: 2026-12-27
  target_checked: website/index.html, website/css/tokens.css, website/css/site.css, website/robots.txt
  limitations: no sitemap.xml (needs domain); no visual screenshot review; desktop and mobile checked live at 375px
release_readiness: ready_pending_owner_inputs
```

## checks_executed

| Check | Method | Result | Evidence and notes |
| :--- | :--- | :--- | :--- |
| Local links and anchors | File inspection (script) | PASS | All 5 `href="#..."` targets exist as `id`s |
| Local asset references | File inspection (script) | PASS | Icon and both stylesheets exist |
| Served over HTTP | Live server | PASS | HTTP 200 for index, CSS and icon |
| HTML structure | Live render (read_page) | PASS | One `<h1>`, landmarks present, `lang="en"` |
| Images have dimensions | File inspection (script) | PASS | Header icon has width and height |
| Placeholder and dead-link hygiene | File inspection (script) | PASS | No `href="#"`, lorem or TODO. Download is `aria-disabled`, no link |
| Robots file | File inspection | PASS | `robots.txt` valid, no sitemap line |
| JSON-LD syntax | Script parse | PASS | Valid JSON (from SEO step) |
| Meta description length | Script count | PASS | 145 characters |
| Contrast: placeholder text on canvas | Calculated (WCAG) | PASS | 11.48:1 |
| Contrast: muted text on surface | Calculated (WCAG) | PASS | 4.75:1 (AA body) |
| Contrast: body text and accent | Calculated (WCAG) | PASS | 19.29:1 and 17.77:1, from design-system |
| Responsive layout, 375px | Live emulation | PASS | No horizontal overflow (scrollWidth 375). Nav targets 44px |
| Skip link present | Live render | PASS | `.skip-link` exists |
| Focus-visible styling | Static CSS inspection | WARN | Rule present. Not tested with a keyboard in a browser |
| Visual rendering on desktop | Live render | WARN | Page renders. No pixel-level review |
| Visual check of 375px layout | Live emulation | NOT_RUN | Overflow measured; no screenshot reviewed |
| Factual integrity of copy | Cross-check vs brief | WARN | One overstated claim (issue M-1) |
| sitemap.xml | Not applicable | NOT_RUN | Needs production domain |
| Light and amber themes | Not applicable | NOT_RUN | Only dark theme is implemented |

## factual_integrity_audit

- All features, tech stack items, platform and version match `project-brief.json` evidence, except as listed below.
- F-004 converter card is shown with an owner-review note, as the brief requires.
- The tagline, download, release status, privacy statements, licence and copyright are rendered as owner placeholders. No fake values.
- Owner-review wording check: the GitHub link is the verified remote.
- Issue M-1: "Models open through dedicated loaders, and each supported file type gets its own icon" overstates F-003. The brief confirms only a model loader and an FBX loader. It does not confirm a dedicated loader for GLB, glTF, OBJ or STL.

## issues

| ID | Severity | File and location | Expected | Actual | Owning skill |
| :--- | :--- | :--- | :--- | :--- | :--- |
| M-1 | major | `website/index.html`, feature card "Open FBX, GLB, glTF, OBJ and STL files" | Copy matches the evidence (F-003 and F-005) | Claims dedicated loaders for all five formats. Only the model loader and FBX loader are verified | frontend-development (copy) |
| m-1 | minor | `website/index.html`, `<script type="application/ld+json">` | `applicationCategory` confirmed by owner | Chosen by SEO step, unconfirmed | seo-optimization (owner confirm) |
| m-2 | minor | `website/index.html`, preview frame | Real screenshot | Placeholder. Expected until owner supplies one | asset-management |
| m-3 | minor | `website/css/site.css` | Focus styles tested | Rule present, not tested with a keyboard | quality-assurance (retest) |
| O-1 | owner_input_required | `website/index.html` hero and status | Tagline, download link, release status, privacy, licence, copyright | Placeholders rendered | owner |
| O-2 | owner_input_required | Whole site | Hosting and site location | Not chosen. Default is `website/` in repo | owner |
| O-3 | owner_input_required | `website/` | Production domain (canonical, sitemap, og:url) | Not set | owner |
| O-4 | owner_input_required | `<head>` | Open Graph image 1200x630 | Missing | asset-management and owner |

## recommended_handoffs

- **TASK-FE-002** (frontend-development): correct M-1 in the feature card, so it says only what the evidence supports, for example "Open FBX models and common mesh files". Ask the owner whether to keep the per-format icon wording (F-005 confirms icons exist for all five formats).
- No critical defects, so no blocking handoff. The handoff file is written at `.showcase-workspace/handoffs/HANDOFF-TASK-FE-002.json`.

## release_readiness

`ready_pending_owner_inputs`. There are no critical defects. Before any public release, the owner must supply the O-1 to O-4 items, and M-1 should be fixed.
