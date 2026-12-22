# Task 01 (TEMP): Configure Git Remote Repository & Verify CI

## Why This Was Deferred
Configuring a remote repository, pushing local commits, and verifying the GitHub Actions run requires a remote URL and user authentication that are not available locally.

## Steps
1. Run `git status` and review all uncommitted changes (including `third_party/ufbx*`, `.github/workflows/ci.yml`, `engine/`, `core/`, `app/`, `tests/`, and deletions under `app/assets/icons/`).
2. Ensure `.gitignore` excludes `build/`, `core/target/`, `dist/`, `.pytest_cache/`, and `.claude/tmp-prompts/` if temporary.
3. Ask the user for their Git remote URL (if not already configured).
4. Add remote (`git remote add origin <url>`), commit reviewed changes on `master`/`main`, and push.
5. Verify `.github/workflows/ci.yml` executes and passes (Rust tests, C++ build/tests, Python smoke tests). Fix any CI path/toolchain issues found.
6. Check off "Configure Git remote repository & verify CI run" in `.claude/docs/ROADMAP.md`.
