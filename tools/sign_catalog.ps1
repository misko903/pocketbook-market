#requires -Version 7.4
<#
Checks and signs catalog/catalog.json, which tools/build_catalog.py made:
    pwsh tools/sign_catalog.ps1
Needs git and minisign. minisign asks for the password of the key itself. It commits and publishes nothing.
#>
param(
    [string]$Key = (Join-Path $HOME '.minisign\knihovnicek-ed25519.key')
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$root = Split-Path $PSScriptRoot
$list = Join-Path $root 'catalog/catalog.json'
function Stop-Signing([string]$why) { Write-Host "STOPPED: $why" -ForegroundColor Red; exit 1 }

foreach ($tool in 'git', 'minisign') {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { Stop-Signing "the program $tool is missing" }
}
if (-not (Test-Path $Key)) { Stop-Signing "no key $Key" }
# git would change the line ends and the signature would no longer fit
if ([IO.File]::ReadAllBytes($list) -contains 13) { Stop-Signing 'catalog.json must have LF line ends' }

$catalog = Get-Content -Raw $list | ConvertFrom-Json
$serial = [long]$catalog.serial
git -C $root fetch --quiet origin main
$published = 0
if (git -C $root ls-tree --name-only origin/main catalog/catalog.json.minisig) {
    $published = [long](git -C $root show origin/main:catalog/catalog.json | Out-String | ConvertFrom-Json).serial
}
$changed = $published -and [bool](git -C $root diff --name-only origin/main -- catalog/catalog.json)
if ($serial -lt $published -or ($changed -and $serial -eq $published)) {
    Stop-Signing "the catalogue ($serial) is not newer than the published one ($published); make it again with tools/build_catalog.py"
}

function Format-Serial([long]$n) {  # YYYYMMDDhhmm; the first eight were only counted
    if ($n -lt 200000000000) { return "no. $n" }
    'of ' + [datetime]::ParseExact("$n", 'yyyyMMddHHmm', [cultureinfo]::InvariantCulture).ToString("d' 'MMMM' 'yyyy' 'HH':'mm", [cultureinfo]::InvariantCulture)
}
$name = "$($catalog.version) $(Format-Serial $serial)".Trim()
Write-Host "Catalogue $name (published: $(Format-Serial $published))" -ForegroundColor Cyan
foreach ($app in $catalog.apps) {
    Write-Host "  $($app.id) $($app.version)"
    foreach ($b in $app.builds) { Write-Host "      $($b.url)`n      $($b.sha256)" }
}
if ($published) { git -C $root --no-pager diff --stat origin/main -- catalog }
if ((Read-Host "`nDo you know all these applications, versions and addresses? Type yes") -notin 'yes', 'ano', 'áno') { Stop-Signing 'not confirmed' }

$keys = @(Select-String '"(RW[^"]+)"' (Join-Path $root 'src/core/trusted_keys.inc') |
        ForEach-Object { $_.Matches[0].Groups[1].Value })
$prefix = (Select-String 'SIGNED_COMMENT_PREFIX = "([^"]+)"' (Join-Path $root 'src/core/brand.h')).Matches[0].Groups[1].Value
$comment = "$prefix$serial"
$new = "$list.minisig.new"
try {
    Write-Host "`nSigning, minisign asks for the password of the key:" -ForegroundColor Cyan
    minisign -S -s $Key -t $comment -x $new -m $list
    # check it the way the reader does: one of the keys, pre-hashed, the exact comment
    $lines = Get-Content $new
    if ([Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($lines[1]), 0, 2) -cne 'ED') {
        Stop-Signing 'another format of the signature: make the key with the option -E'
    }
    if ($lines[2] -cne "trusted comment: $comment") { Stop-Signing 'the signed comment does not match' }
    $valid = $false
    foreach ($k in $keys) {
        try { minisign -V -H -q -P $k -x $new -m $list; $valid = $true; break } catch { }
    }
    if (-not $valid) { Stop-Signing 'the signature fits none of the keys in the application' }
    [IO.File]::WriteAllText("$list.minisig", ($lines -join "`n") + "`n")
} finally {
    if (Test-Path $new) { Remove-Item $new }
}
Write-Host "Catalogue $name is signed. Commit it with its signature and bring it to the branch main." -ForegroundColor Green
