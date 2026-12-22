# Task 02 (TEMP): Windows Installer & Code Signing

## Why This Was Deferred
Requires choosing an installer format (Inno Setup / WiX / MSIX) and a Windows code-signing certificate (if signing releases).

## Steps
1. Confirm the existing portable bundle still builds cleanly:
   `powershell -ExecutionPolicy Bypass -File .\scripts\package_windows.ps1`
2. Ask the user which installer format they prefer (recommended: Inno Setup `.iss` script under `scripts/`).
3. Author the installer script bundling `dist/PrismView/` with Start Menu shortcut, desktop shortcut option, and uninstaller.
4. Optionally add `signtool` integration gated on an environment variable / certificate path so unsigned local builds still work.
5. Test install & uninstall locally and verify launch with bare system `PATH`.
6. Check off "Windows installer / code signing" in `.claude/docs/ROADMAP.md`.
