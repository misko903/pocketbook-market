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
function Stop-Signing([string]$why) { Write-Host "ZASTAVENÉ: $why" -ForegroundColor Red; exit 1 }

foreach ($tool in 'git', 'minisign') {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { Stop-Signing "chýba program $tool" }
}
if (-not (Test-Path $Key)) { Stop-Signing "nenašiel som kľúč $Key" }
# git would change the line ends and the signature would no longer fit
if ([IO.File]::ReadAllBytes($list) -contains 13) { Stop-Signing 'catalog.json musí mať konce riadkov LF' }

$catalog = Get-Content -Raw $list | ConvertFrom-Json
$serial = [long]$catalog.serial
git -C $root fetch --quiet origin main
$published = 0
if (git -C $root ls-tree --name-only origin/main catalog/catalog.json.minisig) {
    $published = [long](git -C $root show origin/main:catalog/catalog.json | Out-String | ConvertFrom-Json).serial
}
$changed = $published -and [bool](git -C $root diff --name-only origin/main -- catalog/catalog.json)
if ($serial -lt $published -or ($changed -and $serial -eq $published)) {
    Stop-Signing "katalóg ($serial) nie je novší ako zverejnený ($published); zostavte ho znova cez tools/build_catalog.py"
}

function Format-Serial([long]$n) {  # YYYYMMDDhhmm; the first eight were only counted
    if ($n -lt 200000000000) { return "č. $n" }
    'z ' + [datetime]::ParseExact("$n", 'yyyyMMddHHmm', [cultureinfo]::InvariantCulture).ToString("d'. 'M'. 'yyyy' 'HH':'mm")
}
$name = "$($catalog.version) $(Format-Serial $serial)".Trim()
Write-Host "Katalóg $name (zverejnený: $(Format-Serial $published))" -ForegroundColor Cyan
foreach ($app in $catalog.apps) {
    Write-Host "  $($app.id) $($app.version)"
    foreach ($b in $app.builds) { Write-Host "      $($b.url)`n      $($b.sha256)" }
}
if ($published) { git -C $root --no-pager diff --stat origin/main -- catalog }
if ((Read-Host "`nPoznáte všetky tieto appky, verzie a adresy? Napíšte ano") -notin 'ano', 'áno') { Stop-Signing 'nepotvrdené' }

$keys = @(Select-String '"(RW[^"]+)"' (Join-Path $root 'src/core/trusted_keys.inc') |
        ForEach-Object { $_.Matches[0].Groups[1].Value })
$prefix = (Select-String 'SIGNED_COMMENT_PREFIX = "([^"]+)"' (Join-Path $root 'src/core/brand.h')).Matches[0].Groups[1].Value
$comment = "$prefix$serial"
$new = "$list.minisig.new"
try {
    Write-Host "`nPodpisujem, minisign si vypýta heslo ku kľúču:" -ForegroundColor Cyan
    minisign -S -s $Key -t $comment -x $new -m $list
    # check it the way the reader does: one of the keys, pre-hashed, the exact comment
    $lines = Get-Content $new
    if ([Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($lines[1]), 0, 2) -cne 'ED') {
        Stop-Signing 'iný formát podpisu: kľúč treba vytvoriť s voľbou -E'
    }
    if ($lines[2] -cne "trusted comment: $comment") { Stop-Signing 'nesedí podpísaná poznámka' }
    $valid = $false
    foreach ($k in $keys) {
        try { minisign -V -H -q -P $k -x $new -m $list; $valid = $true; break } catch { }
    }
    if (-not $valid) { Stop-Signing 'podpis nesedí so žiadnym kľúčom v aplikácii' }
    [IO.File]::WriteAllText("$list.minisig", ($lines -join "`n") + "`n")
} finally {
    if (Test-Path $new) { Remove-Item $new }
}
Write-Host "Katalóg $name je podpísaný. Zapíšte ho do gitu aj s podpisom a dostaňte do vetvy main." -ForegroundColor Green
