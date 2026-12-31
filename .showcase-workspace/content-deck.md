# PrismView Content Deck

```yaml
meta:
  status: review_required
  tone_profile: calm, direct, developer-focused; no superlatives
  source_brief_status: review_required (.showcase-workspace/project-brief.json)
```

## project_index_card

- **Category badge:** 3D model viewer and converter
- **Title:** PrismView
- **Summary (26 words):** A Windows desktop viewer for inspecting 3D models with an orbit camera, converting between mesh formats, and opening model files with custom icons. [source: F-001, F-002, F-004 inferred]
- **Attribution line:** owner_input_required
- **CTA label:** Open PrismView

## navigation_anchors

1. Overview
2. Features
3. Tech stack
4. Download
5. Privacy and status

## hero

- **App name:** PrismView
- **Tagline:** owner_input_required (no tagline in repository; brief unknown #1)
- **Intro:** PrismView is a Windows desktop app built with Qt 6 and C++. It loads 3D models into a viewport you can orbit, and it ships with a Rust core library. [source: overview]
- **Primary CTA:** owner_input_required (download link not published)
- **Secondary CTA:** View source on GitHub [source: identity.repository_url, verified]

## overview_and_highlights

- A 3D viewport rendered with OpenGL 3.3 Core and 4x MSAA. [F-001]
- An orbit camera for inspecting models from any angle. [F-002]
- Custom document icons for FBX, GLB, glTF, OBJ and STL files. [F-005]
- Three UI themes: dark, light and midnight amber. [F-006]

## features

### Inspect models in a live viewport [source: F-001]
Load a 3D model and view it in an OpenGL viewport with antialiasing.

### Orbit around any model [source: F-002]
Rotate the camera around a model to check its shape from every side.

### Open FBX, GLB, glTF, OBJ and STL files [source: F-003, F-005]
Models open through dedicated loaders, and each supported file type gets its own icon.

### Convert between mesh formats [source: F-004, inferred]
Converter modules for GLB, PLY, and read and write operations are present. **Owner review required:** the supported input and output pairs are not confirmed.

### Choose a theme [source: F-006]
Switch between prism dark, prism light and midnight amber.

### Shared core library [source: F-007]
A Rust library handles file validation, format detection and session state.

## tech_stack_summary

Qt 6.5 or later with QML for the interface. C++17 for the application. OpenGL 3.3 Core for rendering. Rust for the shared core library. CMake and Cargo for the build. C++ unit tests live in the tests folder. [source: tech_stack]

## privacy_and_status

- **Platform:** Windows [source: platforms_and_distribution]
- **Release status:** owner_input_required (brief unknown #5)
- **Privacy and offline claims:** owner_input_required (brief unknown #8). No claim is made until the code is reviewed for network or telemetry behavior.

## download_and_install

Installation and distribution details are reserved for the project owner to add when ready.

## footer_and_colophon

- **Copyright:** owner_input_required
- **Licence:** owner_input_required (the core library declares MIT, but no LICENSE file exists at the repository root)
- **Sibling project links:** none verified

## owner_input_required

1. Tagline and short description.
2. Download or installer link, and install instructions.
3. Release status (beta, released or upcoming).
4. Privacy and offline statements, after a code review.
5. Licence: add a LICENSE file, or confirm the MIT licence the core library declares.
6. Converter input and output format list, to confirm feature F-004.
7. Screenshots or demo media (none exist in the repository).
8. Attribution line for the index card.

## sync_2026-12-31

The sections above are the 2026-12-27 draft. For hero intro, overview, features and tech stack, `website/index.html` is now the current copy, grounded in project-brief.json F-001 to F-011. The F-004 owner review is resolved from source code.
