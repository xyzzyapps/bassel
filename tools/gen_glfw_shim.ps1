<#
.SYNOPSIS
    Regenerates src/platform/glfw_iat_shim.cpp from a raylib static library.

.DESCRIPTION
    libraylib.a as shipped by MSYS2 is compiled against GLFW's import library.
    All 73 GLFW entry points raylib uses are therefore indirect calls through IAT
    slots named `__imp_glfw*`. The static libglfw3.a exports the real functions but
    not those slots, so linking fails with a diagnostic-free `ld returned 5`, and
    linking the import library instead makes glfw3.dll a hard runtime dependency.

    This script emits a translation unit that defines each `__imp_glfw*` slot as a
    pointer to the corresponding static function. Link that TU in and the plugin
    no longer needs glfw3.dll. Run it if raylib is upgraded.

.EXAMPLE
    pwsh tools/gen_glfw_shim.ps1
#>
[CmdletBinding()]
param(
    [string] $RaylibLib = (Join-Path $PSScriptRoot '..\third_party\raylib\lib\libraylib.a'),
    [string] $OutFile   = (Join-Path $PSScriptRoot '..\src\platform\glfw_iat_shim.cpp'),
    [string] $Nm        = 'C:/msys64/ucrt64/bin/nm.exe'
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path $RaylibLib)) { throw "raylib static lib not found: $RaylibLib" }
if (-not (Test-Path $Nm))        { throw "nm not found: $Nm" }

$syms = & $Nm $RaylibLib 2>$null |
    Select-String -Pattern '^\s*U __imp_glfw' |
    ForEach-Object { ($_.Line.Trim() -replace '^U\s+__imp_', '') } |
    Sort-Object -Unique

if ($syms.Count -eq 0) { throw "no __imp_glfw* symbols found in $RaylibLib" }

$sb = [System.Text.StringBuilder]::new()
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('
[void]$sb.AppendLine('')
[void]$sb.AppendLine('#define GLFW_EXPOSE_NATIVE_WIN32')
[void]$sb.AppendLine('#include <GLFW/glfw3.h>')
[void]$sb.AppendLine('#include <GLFW/glfw3native.h>')
[void]$sb.AppendLine('')
# Define each IAT slot as a pointer to the real static function. No `extern`:
# these are definitions, and a non-const global already has external linkage,
# which is what the linker needs to resolve raylib's `__imp_glfw*` references.
foreach ($s in $syms) {
    [void]$sb.AppendLine("void *__imp_$s = reinterpret_cast<void *>(&$s);")
}

$dir = Split-Path -Parent $OutFile
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
Set-Content -Path $OutFile -Value $sb.ToString() -NoNewline

Write-Host "wrote $OutFile ($($syms.Count) GLFW IAT slots)"
