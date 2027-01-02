# Build Log

```yaml
meta:
  status: review_required
  built_at: 2026-12-27
  rebuilt_with: FolioKit frontend-development (project-level .claude/Skills/FolioKit)
  output_dir: website/
  stack_used: plain semantic HTML5, CSS custom properties, one small vanilla JS progressive-enhancement file, Lucide icons via CDN, no build step
```

## files_created_or_modified

- `website/index.html`: rebuilt. Sticky header with mobile drawer and theme toggle, hero, overview, features, tech stack, download placeholder, privacy and status, footer, toast region. Lucide icons on nav, eyebrow, CTAs, highlights, card icons, status rows and placeholders. Copy is unchanged from the previous build.
- `website/css/tokens.css`: dark tokens (default) plus a `:root[data-theme="light"]` override set from the Prism Light values in `design-system.md`. Adds `--ease-out` and `--ease-in-out` cubic-bezier tokens and `--display-tracking`.
- `website/css/site.css`: rewritten. Adds `focus-visible`, card lift, button press feedback, scroll reveal, toast styles, a mobile drawer at 860px and below, and a reduced-motion block.
- `website/js/site.js`: new. Theme toggle persisted via `localStorage` in `try/catch`, mobile drawer with `aria-expanded` and Escape to close, toast for theme switch and the disabled download control, scroll reveal through IntersectionObserver (shown immediately under reduced motion). Never calls `alert()`.
- `website/assets/icons/prismview_256.png`: unchanged from the previous build.

## implemented_sections

| Rendered section | content-deck.md | design-system.md |
| :--- | :--- | :--- |
| Sticky header, anchor nav, drawer, theme toggle | navigation_anchors | Sticky minimal header, navigation spec |
| Hero with CTAs | hero | Hero, primary/secondary/placeholder buttons |
| Preview frame | hero (placeholder) | Media frame |
| Overview | overview_and_highlights | Section list |
| Features (6 cards with icons) | features | Card spec |
| Tech stack pills | tech_stack_summary | Stack pill spec |
| Download placeholder | download_and_install | Placeholder state |
| Privacy and status | privacy_and_status | Status block |
| Footer | footer_and_colophon | Colophon |

## placeholder_items_rendered

- Tagline is shown as present in the previous build, unchanged.
- Download CTA: dashed, `aria-disabled="true"`, no link. Clicking it shows a toast, not a navigation.
- Screenshot frame: labelled placeholder, no image.
- Release status, privacy statements, copyright and licence: unchanged from the previous build.
- Converter feature card (F-004): dashed border and owner-review note, because the format pairs are unconfirmed.

## verification_commands_run

- `python -m http.server 8766` in `website/`. HTTP 200 for `index.html`, `css/tokens.css`, `css/site.css`, `js/site.js`, `assets/icons/prismview_256.png`, and the three credit icons.
- `node --check js/site.js`: syntax OK.
- Browser check of `http://localhost:8766/index.html`: page renders, 26 Lucide SVGs replaced their `<i>` placeholders, no horizontal overflow at the pane width. Clicking the theme toggle set `data-theme="light"` and stored `prismview-theme=light`. Console showed no errors.
- Not run: mobile drawer at 375px, reduced-motion emulation, HTML validator, Lighthouse or accessibility audit. Mobile and reduced-motion checks are open. The audits belong to `quality-assurance`.

## deviations

- **Font.** `frontend-development` asks for Inter with a Segoe UI fallback. `design-system.md` lists Segoe UI only. I followed the skill and kept Segoe UI as the fallback. Inter is not loaded from a CDN, so the page uses Inter only if it is installed locally. Owner to confirm whether to add a webfont (`design-system.md` owner item 4).
- **Icons.** Lucide 0.460.0 loads from unpkg. Header toggle and menu icons are inline SVG so the chrome still renders if the CDN fails. Other icons are blank until Lucide loads.
- **Line height.** Body is 1.6 per the skill. `design-system.md` recommended 1.5.
- **Tokens.** Display tracking is -0.03em and headings -0.025em, per the skill. The old build did not set these.
- **Earlier deviation resolved.** The previous build had no JavaScript. The rebuild adds `js/site.js` for the theme toggle, drawer, toast and reveal, as the skill requires. Features are still written into the HTML, not rendered from `data/site.json`.
- **Unused images.** `assets/icons/antigravity.png`, `claude-code.png` and `claude.png` are used in the footer credits, as before. They are not in `asset-manifest.json`. Owner to confirm their licence and use.

## fix_applied_TASK-FE-002

- Feature card "Open FBX, GLB, glTF, OBJ and STL files" body: "Open 3D model files, including FBX, and each supported file type gets its own icon." Carried into the rebuild. Wording is my choice; the owner has not confirmed it.

## follow_up_handoffs

- `seo-optimization`: needs `<meta>` description and Open Graph tags. Those are not yet in the page beyond a description. The new page does not change this.
- `quality-assurance`: needs mobile drawer and reduced-motion checks, an HTML/contrast/responsive audit, and a focus-style check.

## sync_2026-12-31

- `website/index.html`: intro, overview, feature cards (9), tech stack, meta, Open Graph and JSON-LD descriptions brought in line with the app. Converter review notice removed (formats verified in source). PLY, Draco, measure, section cut, animation, converter and reload added. File-type icons now described as an optional script.
- `website/css/site.css`: removed the unused `.card--review` and `.placeholder` rules.
- Footer, tagline, release status, licence, download notice and privacy statements unchanged.

## sync_2027-01-01

- `website/index.html`: meta, Open Graph, Twitter and JSON-LD descriptions, overview, animation and converter cards and tech stack now cover the Assimp formats and the Blender-backed .blend, USD and Alembic.
- File-type icons card unchanged: the registration script still covers GLB, glTF, FBX, OBJ and STL only.
- Added a Supported formats section (`#formats`) and nav link; extension lists generated from `scripts/Cpp/include/ModelFormats.h`.
- Six nav links wrapped at 900px, so the menu drawer now starts at 1024px.
- Formats section reworked from uneven cards into aligned rows (`.format-table`).
- Hero rebuilt (centred, full-width app capture) and a Screenshots section added. Captures in `website/assets/screenshots/` are real PrismView windows showing demo models generated in Blender.
- Hero is side by side on landscape screens 900px and wider; page max width is 1600px.

## sync_2027-01-02

- `website/index.html`: converter card and "Converts to" row now mention converting to all formats at once. Format lists unchanged (`ModelFormats.h` not changed since the last sync). Screenshots not retaken.
- Format tags restyled as icon tiles (`.format-list`); icons in `website/assets/filetypes/` are 96px PNGs exported from `scripts/Resources/filetypes/`.
