param(
    [string]$Root = "."
)

$ErrorActionPreference = "Stop"

$utf8Strict = New-Object System.Text.UTF8Encoding($false, $true)
$extensions = @(
    ".c", ".h", ".conf", ".overlay", ".dts", ".dtsi",
    ".yml", ".yaml", ".cmake", ".md", ".rst", ".txt"
)

$skipDirs = @("\.git\", "\build\")
$badFiles = @()
$bomFiles = @()

function Test-SkipPath {
    param([string]$Path)

    foreach ($dir in $skipDirs) {
        if ($Path -like "*$dir*") {
            return $true
        }
    }

    return $false
}

Get-ChildItem -Path $Root -Recurse -File | ForEach-Object {
    $fullPath = $_.FullName
    $ext = $_.Extension.ToLowerInvariant()

    if (Test-SkipPath -Path $fullPath) {
        return
    }

    if ($extensions -notcontains $ext -and $_.Name -ne "CMakeLists.txt") {
        return
    }

    $bytes = [System.IO.File]::ReadAllBytes($fullPath)

    if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) {
        $bomFiles += $fullPath
    }

    try {
        [void]$utf8Strict.GetString($bytes)
    } catch {
        $badFiles += $fullPath
    }
}

if ($bomFiles.Count -gt 0) {
    Write-Host "UTF-8 BOM files:" -ForegroundColor Yellow
    $bomFiles | Sort-Object | ForEach-Object { Write-Host "  $_" }
    Write-Host ""
}

if ($badFiles.Count -gt 0) {
    Write-Host "Non-UTF-8 or invalid UTF-8 files:" -ForegroundColor Red
    $badFiles | Sort-Object | ForEach-Object { Write-Host "  $_" }
    exit 1
}

Write-Host "All checked files are valid UTF-8." -ForegroundColor Green
exit 0
