---
name: build-and-verify
description: >-
  Configure, build, and run headless smoke tests for RvelentEditor, RvelentGame,
  external SDK packages, and shipping security builds. Use after editing CMakeLists.txt
  or C++ code in Rvelent.
---

# Rvelent Build & Verification Workflow

## 1. Standard Dev Build (`RVELENT_SHARED_RUNTIME=ON`)

If `CMakeLists.txt` changed, reconfigure first, then build targets **sequentially** (avoids parallel `ZERO_CHECK` races in Visual Studio generators):

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64-debug --target RvelentEditor -j
cmake --build --preset windows-x64-debug --target RvelentGame -j
cmake --build --preset windows-x64-debug --target Sample_Profiler Sample_Telemetry Sample_SceneStats -j
```

Never clean or place build files inside `ThirdParty/`. Intermediates stay in `build/`, outputs in `Bin/Debug/`.

## 2. Headless Boot Smoke Test

Verify clean startup without crashes, stderr output, or unexpected missing-interface warnings:

```powershell
$p = Start-Process -FilePath ".\Bin\Debug\RvelentEditor.exe" -ArgumentList @("--project", "Templates/ShowcaseProject/ShowcaseProject.rproj") -RedirectStandardOutput "$env:TEMP\ed.out" -RedirectStandardError "$env:TEMP\ed.err" -PassThru
Start-Sleep -Seconds 3
$alive = -not $p.HasExited
if ($alive) { $p.Kill(); $p.WaitForExit() }
Get-Content "$env:TEMP\ed.out"
if (Test-Path "$env:TEMP\ed.err") { Get-Content "$env:TEMP\ed.err" }
```

Verify `RvelentGame.exe` similarly (`EditorOnly` `.rextension` binaries must NOT load in `RvelentGame`).

## 3. Shipping Security Verification (`RVELENT_SHIPPING=ON`)

To verify shipping builds strip Editor/Developer modules and ignore external binaries / `Config/TrustedPackages.json`:

```powershell
cmake -S . -B build -DRVELENT_SHIPPING=ON -DRVELENT_SHARED_RUNTIME=OFF -DRVELENT_BUILD_EDITOR=OFF
cmake --build --preset windows-x64-debug --target RvelentGame -j
```

Look for:
- `Initializing Rvelent Kernel (Shipping mode)...`
- `Shipping mode active: external module/plugin discovery disabled`

Restore the dev shared build afterward with `cmake --preset windows-x64 -DRVELENT_SHIPPING=OFF -DRVELENT_BUILD_EDITOR=ON -DRVELENT_SHARED_RUNTIME=ON` and rebuild `RvelentEditor` + `RvelentGame`.
