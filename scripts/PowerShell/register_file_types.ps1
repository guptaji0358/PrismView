# Registers (or removes) PrismView file associations for the current user only (HKCU, no admin).
#
#   Register:    .\scripts\PowerShell\register_file_types.ps1
#   Uninstall:   .\scripts\PowerShell\register_file_types.ps1 -Uninstall
#   Export .reg: .\scripts\PowerShell\register_file_types.ps1 -ExportReg .\scripts\PowerShell\register_file_types.reg
#
# Keys written under HKCU\Software\Classes for each extension:
#   <ext>                   default -> ProgID; OpenWithProgids entry
#   <ProgID>                friendly type name
#   <ProgID>\DefaultIcon    <IconDir>\prismview_<ext>.ico
#   <ProgID>\shell\open\command  "<AppExe>" "%1"
# and, for extensions another packaged app also claims ($IconOnExt):
#   <ext>\DefaultIcon       the same icon. Microsoft Photos declares .mdc, so until the user
#                           picks a default, Explorer ignores the ProgID and shows a blank icon.
param(
    [string]$AppExe = (Join-Path $PSScriptRoot "..\..\out\dist\PrismView\PrismView.exe"),
    [string]$IconDir = (Join-Path $PSScriptRoot "..\..\out\dist\PrismView\icons"),
    [switch]$Uninstall,
    [string]$ExportReg = ""
)

$ErrorActionPreference = "Stop"
$AppName = "PrismView"
$Version = "1"
$Types = @(
    @{ Ext = "glb";  Desc = "glTF 2.0 Binary Model" },
    @{ Ext = "gltf"; Desc = "glTF 2.0 Model" },
    @{ Ext = "fbx";  Desc = "Autodesk FBX Model" },
    @{ Ext = "obj";  Desc = "Wavefront OBJ Model" },
    @{ Ext = "stl"; Desc = "STL Mesh" },
    @{ Ext = "ply"; Desc = "PLY Mesh" },
    @{ Ext = "blend"; Desc = "Blender Scene" },
    @{ Ext = "usd"; Desc = "USD Scene" },
    @{ Ext = "usda"; Desc = "USD ASCII Scene" },
    @{ Ext = "usdc"; Desc = "USD Binary Scene" },
    @{ Ext = "usdz"; Desc = "USDZ Package" },
    @{ Ext = "abc"; Desc = "Alembic Scene" },
    @{ Ext = "3ds"; Desc = "3D Studio Model" },
    @{ Ext = "ase"; Desc = "3D Studio ASCII Scene" },
    @{ Ext = "dae"; Desc = "Collada Model" },
    @{ Ext = "x"; Desc = "DirectX Model" },
    @{ Ext = "x3d"; Desc = "X3D Scene" },
    @{ Ext = "xgl"; Desc = "XGL Model" },
    @{ Ext = "zgl"; Desc = "Compressed XGL Model" },
    @{ Ext = "ac"; Desc = "AC3D Model" },
    @{ Ext = "cob"; Desc = "TrueSpace Model" },
    @{ Ext = "lwo"; Desc = "LightWave Object" },
    @{ Ext = "lws"; Desc = "LightWave Scene" },
    @{ Ext = "b3d"; Desc = "Blitz3D Model" },
    @{ Ext = "iqm"; Desc = "Inter-Quake Model" },
    @{ Ext = "md2"; Desc = "Quake II Model" },
    @{ Ext = "md3"; Desc = "Quake III Model" },
    @{ Ext = "md5mesh"; Desc = "Doom 3 Mesh" },
    @{ Ext = "mdc"; Desc = "Return to Castle Wolfenstein Model" },
    @{ Ext = "mdl"; Desc = "Quake Model" },
    @{ Ext = "ms3d"; Desc = "MilkShape 3D Model" },
    @{ Ext = "pmx"; Desc = "MikuMikuDance Model" },
    @{ Ext = "q3o"; Desc = "Quick3D Object" },
    @{ Ext = "q3s"; Desc = "Quick3D Scene" },
    @{ Ext = "smd"; Desc = "Valve SMD Model" },
    @{ Ext = "off"; Desc = "OFF Mesh" },
    @{ Ext = "nff"; Desc = "Neutral File Format Model" },
    @{ Ext = "ndo"; Desc = "Nendo Model" },
    @{ Ext = "sib"; Desc = "Silo Model" },
    @{ Ext = "irr"; Desc = "Irrlicht Scene" },
    @{ Ext = "irrmesh"; Desc = "Irrlicht Mesh" },
    @{ Ext = "hmp"; Desc = "3D GameStudio Terrain" },
    @{ Ext = "ter"; Desc = "Terragen Terrain" },
    @{ Ext = "3mf"; Desc = "3MF Model" },
    @{ Ext = "amf"; Desc = "AMF Model" },
    @{ Ext = "dxf"; Desc = "DXF Drawing" },
    @{ Ext = "ifc"; Desc = "IFC Building Model" }
)

$IconOnExt = @("mdc")

$AppExe = [System.IO.Path]::GetFullPath($AppExe)
$IconDir = [System.IO.Path]::GetFullPath($IconDir)

function Get-ProgId([string]$ext) { "$AppName.$($ext.Substring(0,1).ToUpper() + $ext.Substring(1))File.$Version" }

# Refresh Explorer's file-association and icon cache without a reboot.
# The P/Invoke type is compiled lazily so -ExportReg does not need it.
function Invoke-AssocRefresh {
    if (-not ([System.Management.Automation.PSTypeName]'Win32.ShellNotify').Type) {
        Add-Type -Namespace Win32 -Name ShellNotify -MemberDefinition @"
[System.Runtime.InteropServices.DllImport("shell32.dll")]
public static extern void SHChangeNotify(int wEventId, uint uFlags, System.IntPtr dwItem1, System.IntPtr dwItem2);
"@
    }
    $SHCNE_ASSOCCHANGED = 0x08000000
    $SHCNF_IDLIST = 0x0000
    [Win32.ShellNotify]::SHChangeNotify($SHCNE_ASSOCCHANGED, $SHCNF_IDLIST, [IntPtr]::Zero, [IntPtr]::Zero)
}

if ($ExportReg -ne "") {
    # Emit the same key layout as a .reg file (absolute paths, escaped for REG format).
    $esc = { param($p) $p.Replace('\', '\\').Replace('"', '\"') }
    $lines = @("Windows Registry Editor Version 5.00", "")
    foreach ($t in $Types) {
        $ext = $t.Ext; $pid_ = Get-ProgId $ext
        $lines += "[HKEY_CURRENT_USER\Software\Classes\.$ext]"
        $lines += "@=`"$pid_`""
        $lines += "[HKEY_CURRENT_USER\Software\Classes\.$ext\OpenWithProgids]"
        $lines += "`"$pid_`"=hex(0):"
        $lines += ""
        if ($IconOnExt -contains $ext) {
            $lines += "[HKEY_CURRENT_USER\Software\Classes\.$ext\DefaultIcon]"
            $lines += "@=`"$(& $esc (Join-Path $IconDir "prismview_$ext.ico"))`""
            $lines += ""
        }
        $lines += "[HKEY_CURRENT_USER\Software\Classes\$pid_]"
        $lines += "@=`"$($t.Desc)`""
        $lines += ""
        $lines += "[HKEY_CURRENT_USER\Software\Classes\$pid_\DefaultIcon]"
        $lines += "@=`"$(& $esc (Join-Path $IconDir "prismview_$ext.ico"))`""
        $lines += ""
        $lines += "[HKEY_CURRENT_USER\Software\Classes\$pid_\shell\open\command]"
        $lines += "@=`"\`"$(& $esc $AppExe)\`" \`"%1\`"`""
        $lines += ""
    }
    Set-Content -Path $ExportReg -Value $lines -Encoding Unicode
    Write-Host "Exported registry keys to $ExportReg" -ForegroundColor Green
    return
}

if ($Uninstall) {
    foreach ($t in $Types) {
        $ext = $t.Ext; $pid_ = Get-ProgId $ext
        Remove-Item -Path "HKCU:\Software\Classes\$pid_" -Recurse -ErrorAction SilentlyContinue
        $extKey = "HKCU:\Software\Classes\.$ext"
        if (Test-Path $extKey) {
            # Only remove what we set; leave other apps' associations alone.
            if ((Get-ItemProperty -Path $extKey -ErrorAction SilentlyContinue).'(default)' -eq $pid_) {
                Remove-ItemProperty -Path $extKey -Name "(default)" -ErrorAction SilentlyContinue
            }
            Remove-ItemProperty -Path "$extKey\OpenWithProgids" -Name $pid_ -ErrorAction SilentlyContinue
            $extIcon = (Get-ItemProperty -Path "$extKey\DefaultIcon" -ErrorAction SilentlyContinue).'(default)'
            if ($IconOnExt -contains $ext -and $extIcon -like "*\prismview_$ext.ico") {
                Remove-Item -Path "$extKey\DefaultIcon" -Recurse
            }
            $remaining = (Get-Item $extKey).Property.Count + (Get-ChildItem $extKey -ErrorAction SilentlyContinue).Count
            if ($remaining -eq 0) { Remove-Item -Path $extKey -Recurse -Force }
        }
    }
    Invoke-AssocRefresh
    Write-Host "PrismView file associations removed for the current user." -ForegroundColor Green
    return
}

if (-not (Test-Path $AppExe)) { throw "App executable not found: $AppExe (build/package first, or pass -AppExe)." }

foreach ($t in $Types) {
    $ext = $t.Ext; $pid_ = Get-ProgId $ext
    $icon = Join-Path $IconDir "prismview_$ext.ico"
    if (-not (Test-Path $icon)) { throw "Missing icon: $icon" }

    $progRoot = "HKCU:\Software\Classes\$pid_"
    New-Item -Path $progRoot -Force | Out-Null
    Set-Item -Path $progRoot -Value "$($t.Desc)"
    New-Item -Path "$progRoot\DefaultIcon" -Force | Out-Null
    Set-Item -Path "$progRoot\DefaultIcon" -Value $icon
    New-Item -Path "$progRoot\shell\open\command" -Force | Out-Null
    Set-Item -Path "$progRoot\shell\open\command" -Value "`"$AppExe`" `"%1`""

    $extKey = "HKCU:\Software\Classes\.$ext"
    New-Item -Path $extKey -Force | Out-Null
    Set-Item -Path $extKey -Value $pid_
    New-Item -Path "$extKey\OpenWithProgids" -Force | Out-Null
    New-ItemProperty -Path "$extKey\OpenWithProgids" -Name $pid_ -PropertyType None -Value ([byte[]]@()) -Force | Out-Null
    if ($IconOnExt -contains $ext) {
        New-Item -Path "$extKey\DefaultIcon" -Force | Out-Null
        Set-Item -Path "$extKey\DefaultIcon" -Value $icon
    }
}

Invoke-AssocRefresh
Write-Host "PrismView file associations registered for: $($Types.Ext -join ', ')" -ForegroundColor Green
Write-Host "Executable: $AppExe"
