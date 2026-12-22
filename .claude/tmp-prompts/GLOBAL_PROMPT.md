# Global Prompt — Remaining Externally Blocked PrismView Tasks (TEMP)

> **TEMPORARY FILE:** Execute each task prompt below in order. Once a task is completed and verified, update `.claude/docs/ROADMAP.md` and `.claude/memory/` to reflect it. **After all tasks are completed, delete the entire `.claude/tmp-prompts/` directory.**

## Prerequisites
- Start by reading `.claude/memory/index.md`.
- Confirm local build & tests pass first:
  `powershell -ExecutionPolicy Bypass -File .\build.ps1 -SkipRust -RunTests`

## Tasks to Run Sequentially

1. Read and execute [01_git_remote_and_ci.md](01_git_remote_and_ci.md)
   - Requires the user's Git remote URL and repository authentication.
2. Read and execute [02_windows_installer_and_signing.md](02_windows_installer_and_signing.md)
   - Requires installer choice (Inno Setup vs. WiX) and optional code-signing certificate / secrets.
3. Read and execute [03_large_asset_qa_and_progressive_upload.md](03_large_asset_qa_and_progressive_upload.md)
   - Requires real-world large multi-texture glTF/HDR/FBX sample assets for visual QA & profiling.

## Cleanup
When all 3 task prompts are completed and verified:
1. Check off the remaining items in `.claude/docs/ROADMAP.md`.
2. Update `.claude/memory/overview.md` and `.claude/memory/conventions-and-limits.md`.
3. Delete `.claude/tmp-prompts/`.
