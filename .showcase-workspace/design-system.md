# PrismView Design System

```yaml
meta:
  status: review_required
  theme_direction: Dark-first studio look, with light and amber variants taken from the app's own themes
  brand_source_refs:
    - scripts/Themes/prism_dark.json (v2.0.0)
    - scripts/Themes/prism_light.json (v1.0.0)
    - scripts/Themes/midnight_amber.json (v1.0.0)
    - scripts/Qml/Theme.qml (not read in this pass)
    - .showcase-workspace/project-brief.json (branding_found)
  open_items: owner to confirm default theme and which accent to lead with (see end)
```

Tokens below come from the app's own theme files. Nothing is invented. Contrast ratios were calculated with the WCAG 2.x formula.

## color_tokens

### Dark (Prism Dark Studio, default candidate)

| Token | Hex | Maps to | Notes |
| :--- | :--- | :--- | :--- |
| `--bg-canvas` | `#000000` | `bg` | |
| `--bg-surface` | `#050506` | `surface` | |
| `--bg-surface-alt` | `#0e0e11` | `surfaceAlt` | cards |
| `--bg-surface-hover` | `#17171c` | `surfaceHover` | |
| `--border-subtle` | `#1c1c23` | `border` | |
| `--border-strong` | `#33333f` | `borderStrong` | |
| `--text-primary` | `#f5f5f7` | `text` | 19.29:1 on canvas |
| `--text-muted` | `#7d7d8a` | `textMuted` | 5.02:1 on surface |
| `--text-dim` | `#45454f` | `textDim` | decorative only, not for body text |
| `--accent-primary` | `#c6ff3d` | `accent` | 17.77:1 on canvas |
| `--accent-hover` | `#d9ff74` | `accentHover` | |
| `--text-on-accent` | `#050505` | `textOnAccent` | 17.25:1 on accent |
| `--state-danger` | `#ff4d5e` | `danger` | 6.48:1 on canvas |
| `--state-warn` | `#ffb020` | `warn` | |

### Light (Prism Light Studio)

| Token | Hex | Maps to | Notes |
| :--- | :--- | :--- | :--- |
| `--bg-canvas` | `#eaedf2` | `bg` | |
| `--bg-surface` | `#f7f8fb` | `surface` | |
| `--border-subtle` | `#cbd2df` | `border` | |
| `--text-primary` | `#171f2c` | `text` | 14.10:1 on canvas |
| `--text-muted` | `#4f5c72` | `textMuted` | 6.37:1 on surface |
| `--accent-primary` | `#2d6df6` | `accent` | 4.27:1 on surface. **Fill and UI only, not body text** |
| `--accent-text` | `#1d4ec4` | `accentText` | 6.73:1 on surface. **Use for links and accent text** |
| `--text-on-accent` | `#ffffff` | `textOnAccent` | 4.54:1 on accent fill |
| `--state-danger-text` | `#7d1727` | `dangerText` | use for danger text |
| `--state-danger` | `#d63b52` | `danger` | 4.29:1 on surface. **Icon and border use only** |

### Amber (Midnight Amber, alternate)

| Token | Hex | Maps to | Notes |
| :--- | :--- | :--- | :--- |
| `--bg-canvas` | `#0b0a09` | `bg` | |
| `--bg-surface` | `#13110e` | `surface` | |
| `--text-primary` | `#f3eee6` | `text` | 17.13:1 on canvas |
| `--text-muted` | `#a39684` | `textMuted` | 6.51:1 on surface |
| `--accent-primary` | `#eda13b` | `accent` | 9.20:1 on canvas |
| `--text-on-accent` | `#181105` | `textOnAccent` | 8.71:1 on accent |

### Viewport colors (shared across themes)

`--viewport-bg-dark` `#0e1118`, `--viewport-bg-light` `#d6dbe3`, grid `#575f70`, axes X `#e64747`, Y `#4cd95c`, Z `#478ff5`. Use only for the 3D preview frame.

### Accessibility check

- Body text on canvas and surface: all three themes pass AA (4.5:1).
- Light theme: `--accent-primary` as text fails AA (4.27:1), so the design uses `--accent-text` instead. This is the error-handling rule from the skill.
- Light theme: `--state-danger` on surface is 4.29:1, so danger text uses `--state-danger-text`.
- UI controls and large text at 3:1 or more: all accents pass.

## typography

- **Display and body:** `Segoe UI`, falling back to `system-ui, sans-serif`. The app uses Segoe UI.
- **Monospace:** `Consolas`, falling back to `ui-monospace, monospace`.
- **Scale (from app metrics):** display 26px, heading 20px, title 15px, body 14px, small 13px, micro 12px.
- **Line height:** 1.5 for body, 1.2 for headings. These values are recommendations, not app values.

## layout_and_spacing

- **Spacing scale:** 4, 8, 12, 16, 24, 32px (from app tokens `spacingXs` to `spacingXxl`).
- **Radii:** 2, 4, 5, 7, 10, 12, 18px, and 999px for pills. Dark uses 0 for the window and 18px for panels. Light and amber use 10px and 12px.
- **Max content width:** 1120px. Recommendation, not an app value.
- **Breakpoints:**
  - Mobile: about 360–480px, single column.
  - Tablet: about 768px, two columns for feature cards.
  - Desktop: 1024px and up, asymmetric hero with the preview frame beside the copy.

## section_wireframe

1. Sticky minimal header: "All Projects" back link, section anchors, "Open PrismView" CTA.
2. Hero: app name, tagline (owner placeholder until supplied), 2-sentence intro, primary CTA, GitHub link.
3. Visual preview frame: owner placeholder until a real screenshot exists (see asset-manifest `missing_slots`).
4. Feature highlights: 3-column card grid on desktop, one column on mobile.
5. Tech stack pills.
6. Privacy, status and download block, with the download placeholder.
7. Footer colophon with licence placeholder.

## component_specs

- **Navigation:** height 42px (light/amber) or 40px (dark). Background `--bg-surface`. Bottom border `--border-subtle`.
- **Cards:** background `--bg-surface-alt`, border `--border-subtle`, radius 12px (light/amber) or 18px (dark panel). Hover uses `--bg-surface-hover`.
- **Primary button:** fill `--accent-primary`, text `--text-on-accent`, hover `--accent-hover`, pressed `--accent-pressed`. Radius 7px.
- **Secondary button:** transparent, border `--border-strong`, text `--text-primary`.
- **Placeholder or disabled button:** border dashed `--border-subtle`, text `--text-muted`, `aria-disabled="true"`. Used when a download URL is pending.
- **Stack pill:** radius 999px, background `--bg-surface-alt`, mono font 12px.
- **Media frame:** 1px `--border-strong`, radius 12px. Caption in `--text-muted` 13px.
- **Focus-visible:** 2px outline in `--accent-text` (light) or `--accent-primary` (dark and amber), with 2px offset.

## motion_and_reduced_motion

- Durations from the app: fast 120ms, normal 180ms, panel 220ms.
- Use ease-out for entrances and ease-in-out for hover.
- Under `prefers-reduced-motion: reduce`, drop transforms and keep colour fades at 0–120ms.

## accessibility_requirements

- Semantic landmarks: `header`, `nav`, `main`, `section` with headings, `footer`.
- All interactive targets are at least 44px tall on mobile.
- Keyboard: every control is reachable by Tab, with visible focus.
- Alt text comes from `asset-manifest.json` (no alt text for the ICO originals yet).

## owner_input_required

1. Default theme: dark, light, or a system toggle.
2. Whether the site should lead with the lime `#c6ff3d` accent (dark) or the blue `#2d6df6` accent (light).
3. Whether to keep the three-theme story or show only the default.
4. Web font choice: system stack (recommended) or a webfont.
