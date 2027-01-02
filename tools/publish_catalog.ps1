# Stiahne cerstvu kopiu vetvy novy-katalog, podpise katalog skriptom z repozitara a po potvrdeni ho zverejni.
# Vasho priecinka s repozitarom sa nedotkne. Kluc ani heslo nikam neposiela, heslo si pyta priamo minisign.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$repo = if ($env:PODPIS_REPO) { $env:PODPIS_REPO } else { 'https://github.com/misko903/pocketbook-market.git' }
$key = if ($env:PODPIS_KEY) { $env:PODPIS_KEY } else { Join-Path $HOME '.minisign/knihovnicek-ed25519.key' }
$dir = Join-Path ([IO.Path]::GetTempPath()) ("market-podpis-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
function Fail([string]$why) { throw $why }
function Run-Git { & git @args; if ($LASTEXITCODE) { Fail "git $($args -join ' ') zlyhal" } }
try {
    if ($PSVersionTable.PSVersion -lt [version]'7.4') { Fail 'Treba PowerShell 7.4 alebo novsi.' }
    foreach ($tool in 'git', 'minisign') {
        if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { Fail "Chyba program $tool." }
    }
    if (-not (Test-Path -LiteralPath $key)) { Fail "Nenasiel som kluc $key" }

    Write-Host '1/3 Stahujem pripraveny katalog...' -ForegroundColor Cyan
    Run-Git clone --quiet -c core.autocrlf=false --branch novy-katalog $repo $dir
    & git -C $dir merge-base --is-ancestor origin/main HEAD
    if ($LASTEXITCODE) {
        Write-Host '    V main su novsie zmeny, zlucujem ich.'
        & git -C $dir merge --quiet --no-edit origin/main
        if ($LASTEXITCODE) { Fail 'Zmeny v main sa nedaju zlucit samy, treba to spravit rucne.' }
    }
    & git -C $dir diff --quiet origin/main HEAD -- catalog/catalog.json
    if (-not $LASTEXITCODE) { Fail 'Nie je co podpisat, tento katalog uz je v main.' }

    Write-Host '2/3 Podpisujem. Zoznam appiek potvrdte slovom ano, potom zadajte heslo ku klucu.' -ForegroundColor Cyan
    & pwsh -NoProfile -ExecutionPolicy Bypass -File (Join-Path $dir 'tools/sign_catalog.ps1') -Key $key
    if ($LASTEXITCODE) { Fail 'Katalog nie je podpisany.' }
    $version = (Get-Content -Raw (Join-Path $dir 'catalog/catalog.json') | ConvertFrom-Json).version
    Run-Git -C $dir commit --quiet -m "Catalogue $version signed" -- catalog/catalog.json.minisig

    Write-Host "3/3 Katalog $version je podpisany. Zverejnenim ho dostanu vsetci pouzivatelia." -ForegroundColor Cyan
    if ((Read-Host 'Zverejnit? Napiste ano') -notin 'ano', 'áno') { Fail 'Nezverejnene, na GitHube sa nic nezmenilo.' }
    Run-Git -C $dir push --atomic origin HEAD:novy-katalog HEAD:main
    Write-Host "HOTOVO: katalog $version je zverejneny." -ForegroundColor Green
} catch {
    Write-Host "ZASTAVENE: $($_.Exception.Message)" -ForegroundColor Red
} finally {
    if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force -ErrorAction SilentlyContinue }
}
