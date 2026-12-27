# PrismView Website Architecture

```yaml
meta:
  status: review_required
  decided_at: 2026-12-27
  inputs:
    - .showcase-workspace/project-brief.json
    - .showcase-workspace/design-system.md
    - .showcase-workspace/content-deck.md
    - .showcase-workspace/asset-manifest.json
```

## stack_evaluation

Repository evidence: the repo has no `package.json` and no web project. It is a Qt/C++/Rust desktop app. So no existing web stack constrains the choice.

| Option | Repo fit | Complexity | Bundle weight | Hosting fit | Maintainability | Verdict |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Plain HTML, CSS and a little vanilla JS | No conflict; no toolchain | Very low | Smallest | Any static host | High for one page | **Selected** |
| Lightweight static site generator (for example Eleventy or Astro) | Adds Node tooling to a C++/Rust repo | Low to medium | Small | Any static host | Medium; a toolchain to keep updated | Fallback, if more pages are added |
| SPA framework (React or Vue with a bundler) | Adds Node tooling and a runtime | Medium to high | Largest | Any static host | Low for a single landing page | Rejected: over-engineered |

## selected_stack

- **Choice:** plain semantic HTML5, one stylesheet using CSS custom properties from `design-system.md`, and one small JS file (no framework).
- **Why:** one landing page with no routing, no backend and no state. The design tokens map cleanly to CSS variables, and the site needs no build step.
- **Tooling:** none required. An optional HTML and CSS linter can be added later.
- **Build command:** none.
- **Preview command:** any static server, for example `python -m http.server` from the site folder.
- **Fallback:** adopt Eleventy only if a second page or a multi-project index is added.

## site_map_and_routes

| Route | Purpose | Notes |
| :--- | :--- | :--- |
| `/` | PrismView showcase page | Single page |
| `/#overview` | Overview | Anchor, matches `navigation_anchors` |
| `/#features` | Features | Anchor |
| `/#tech-stack` | Tech stack | Anchor |
| `/#download` | Download | Anchor; shows placeholder until owner input |
| `/#privacy-status` | Privacy and status | Anchor |

Standalone page. No nested multi-project index is defined here. That is an open decision.

## directory_structure

```text
website/
  index.html            # the single page (sections from content-deck.md)
  css/
    tokens.css          # CSS custom properties from design-system.md
    site.css            # layout, components, breakpoints, reduced-motion
  js/
    site.js             # renders features from data/site.json; nav focus handling
  data/
    site.json           # content data (see data_schema)
  assets/
    icons/              # web copies of icons (asset-manifest brand_assets, optimized copies)
    screenshots/        # owner-supplied screenshots (none yet)
```

Rules: source files stay in `css/`, `js/` and `data/`. Public files stay in `assets/`. No original application resources (`app/resources/`) are copied in place.

## component_hierarchy

Mapped to `design-system.md` section wireframe and `content-deck.md` sections.

- `SiteHeader` (sticky): `BackLink`, `SectionNav`, `PrimaryButton` ("Open PrismView"). Maps to wireframe step 1.
- `Hero`: `AppMark`, `Tagline` (owner placeholder), `IntroText`, `PrimaryButton` (placeholder when no download), `SecondaryLink` (GitHub). Maps to step 2.
- `PreviewFrame`: `Media` (placeholder until a screenshot is supplied), `Caption`. Maps to step 3.
- `FeatureGrid` containing `FeatureCard` ×6 (F-001, F-002, F-003, F-005, F-006, F-007). F-004 is a card only after owner review. Maps to step 4.
- `StackPills`: one `Pill` per tech stack entry. Maps to step 5.
- `StatusBlock`: `PlatformBadge`, `ReleaseBadge` (owner placeholder), `PrivacyNote` (placeholder), `DownloadPlaceholder`. Maps to step 6.
- `SiteFooter`: `Colophon` (copyright and licence placeholders). Maps to step 7.

## data_schema

`data/site.json`:

```json
{
  "app": {
    "name": "PrismView",
    "category": "3D model viewer and converter",
    "tagline": null,
    "repository_url": "https://github.com/guptaji0358/PrismView",
    "download_url": null,
    "release_status": null,
    "licence": null
  },
  "features": [
    { "id": "F-001", "title": "Inspect models in a live viewport", "body": "...", "source": "F-001", "status": "verified" }
  ],
  "tech_stack": [
    { "layer": "UI", "name": "Qt Quick / QML", "version": "6.5+" }
  ],
  "placeholders": {
    "download": "Installation and distribution details are reserved for the project owner to add when ready."
  }
}
```

Rules: a `null` value means an owner placeholder. The page must render a placeholder, never a fake link. The `source` and `status` fields keep the trace back to `project-brief.json`.

## performance_and_build_budget

- Target: under 100 KB total for HTML, CSS and JS (excluding images).
- Images: optimized copies in WebP with PNG fallbacks. Use `loading="lazy"` on screenshots below the fold.
- Icons: SVG or PNG. Do not ship the `.ico` originals to the web.
- Caching: static files, so the host's default cache headers apply.

## open_decisions

1. **Hosting:** not chosen. GitHub Pages is a possible option, but the owner must confirm it. No hosting config is created here.
2. **Site location:** default plan is a `website/` folder inside this repo. A separate repo is also possible. Owner to confirm.
3. **Domain:** none set.
4. **Multi-project index:** not defined. Only needed if sibling projects are added.
5. **Stack escape hatch:** switch to Eleventy only if more pages are added.
