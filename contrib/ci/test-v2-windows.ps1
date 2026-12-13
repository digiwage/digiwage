param(
    [Parameter(Mandatory)]
    [ValidateSet('runtime', 'tests')]
    [string]$Mode
)

$ErrorActionPreference = 'Stop'

function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Program exited with code $LASTEXITCODE"
    }
}

$sha = (git rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Could not read the source commit' }
$name = "digiwage-v2.0.1-$($sha.Substring(0, 12))-windows-x86_64"
$inputPath = Resolve-Path 'v2-windows-input'
$archive = Join-Path $inputPath "dist/$name.zip"
$checksum = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
$manifest = (Get-Content -LiteralPath (Join-Path $inputPath 'dist/SHA256SUMS.txt') -Raw).TrimEnd()
if ($manifest -cne "$checksum  $name.zip") { throw 'Windows package checksum mismatch' }

$work = Join-Path $env:RUNNER_TEMP "v2-windows-$Mode"
Expand-Archive -LiteralPath $archive -DestinationPath $work
$package = Join-Path $work $name
if ((Get-Content -LiteralPath (Join-Path $package 'SOURCE_COMMIT.txt') -Raw).Trim() -cne $sha) {
    throw 'Windows package source commit mismatch'
}
$bin = Join-Path $package 'bin'
$daemon = Join-Path $bin 'digiwaged.exe'
$cli = Join-Path $bin 'digiwage-cli.exe'
$daemonVersion = (& $daemon -version) -join [Environment]::NewLine
if ($LASTEXITCODE -ne 1 -or $daemonVersion -notmatch '^DIGIWAGE Core Daemon version 2\.0\.1 ') {
    throw 'Unexpected daemon version'
}
$cliVersion = (& $cli -version) -join [Environment]::NewLine
if ($LASTEXITCODE -ne 1 -or $cliVersion -notmatch '^DIGIWAGE Core RPC client version 2\.0\.1 ') {
    throw 'Unexpected CLI version'
}
if ($Mode -eq 'tests') {
    Invoke-Checked (Join-Path $inputPath 'src/test/test_digiwage.exe') @('--log_level=test_suite')
    Invoke-Checked (Join-Path $inputPath 'src/qt/test/test_digiwage-qt.exe') @()

    # The utility harness reads the native source and binary paths from test/config.ini.
    $source = (Get-Location).Path
    Copy-Item -LiteralPath (Join-Path $bin 'digiwage-tx.exe') -Destination 'src/digiwage-tx.exe'
    @"
[environment]
SRCDIR=$source
BUILDDIR=$source
EXEEXT=.exe
RPCAUTH=$source/share/rpcauth/rpcauth.py
"@ | Set-Content -Encoding utf8NoBOM 'test/config.ini'
    Invoke-Checked 'python' @('test/util/bitcoin-util-test.py')
    Invoke-Checked 'python' @('test/util/rpcauth-test.py')
    return
}

# Windows handles -version with a modal dialog. Start the actual installed
# wallet in regtest and check the loopback RPC before requesting shutdown.
$installer = Join-Path $package 'digiwage-2.0.1-win64-setup.exe'
$installDir = Join-Path $work 'installed'
$setup = Start-Process -FilePath $installer -ArgumentList "/S /D=$installDir" -Wait -PassThru
if ($setup.ExitCode -ne 0) { throw "NSIS installer exited with code $($setup.ExitCode)" }
$installedGui = Join-Path $installDir 'digiwage-qt.exe'
foreach ($binary in @('digiwage-qt.exe', 'digiwaged.exe', 'digiwage-cli.exe')) {
    $installed = Join-Path $installDir $binary
    if ($binary -ne 'digiwage-qt.exe') { $installed = Join-Path $installDir "daemon/$binary" }
    if (-not (Test-Path -LiteralPath $installed -PathType Leaf)) {
        throw "Installer did not install $binary"
    }
    if ((Get-FileHash (Join-Path $bin $binary)).Hash -ne (Get-FileHash $installed).Hash) {
        throw "Installed $binary differs from the portable binary"
    }
}
$dataDir = (New-Item -ItemType Directory -Path (Join-Path $work 'regtest-data')).FullName
$common = "-datadir=$dataDir", '-regtest', '-rpcport=29443', '-rpcclienttimeout=3'
$guiArguments = @(
    ('"-datadir={0}"' -f $dataDir), '-regtest', '-rpcport=29443', '-server=1',
    '-listen=0', '-connect=0', '-dnsseed=0', '-discover=0', '-upnp=0', '-splash=0'
)
# A fresh GUI wallet opens a modal tutorial before Core startup. Create the
# disposable wallet using the installed daemon, then test the real GUI with it.
$daemonArguments = @(
    ('"-datadir={0}"' -f $dataDir), '-regtest', '-rpcport=29443', '-server=1',
    '-listen=0', '-connect=0', '-dnsseed=0', '-discover=0', '-upnp=0'
)
$installedDaemon = Join-Path $installDir 'daemon/digiwaged.exe'
$bootstrap = Start-Process -FilePath $installedDaemon -ArgumentList $daemonArguments -PassThru
try {
    $bootstrapReady = $false
    for ($attempt = 0; $attempt -lt 60; $attempt++) {
        if ($bootstrap.HasExited) { throw "Bootstrap daemon exited with code $($bootstrap.ExitCode)" }
        $result = & $cli @common getblockchaininfo 2>$null
        if ($LASTEXITCODE -eq 0) {
            if ((($result -join [Environment]::NewLine) | ConvertFrom-Json).chain -ne 'regtest') { throw 'Unexpected bootstrap RPC chain' }
            $bootstrapReady = $true
            break
        }
        Start-Sleep -Seconds 2
    }
    if (-not $bootstrapReady) { throw 'Bootstrap daemon did not start its regtest RPC' }
    Invoke-Checked $cli ($common + 'stop')
    if (-not $bootstrap.WaitForExit(30000) -or $bootstrap.ExitCode -ne 0) {
        throw 'Bootstrap daemon did not shut down cleanly'
    }
    if (-not (Test-Path -LiteralPath (Join-Path $dataDir 'regtest/wallet.dat') -PathType Leaf)) {
        throw 'Bootstrap daemon did not create a wallet'
    }
} finally {
    if (-not $bootstrap.HasExited) { $bootstrap.Kill(); $bootstrap.WaitForExit() }
    $log = Join-Path $dataDir 'regtest/debug.log'
    if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Tail 100 }
}
$process = Start-Process -FilePath $installedGui -ArgumentList $guiArguments -PassThru
try {
    $ready = $false
    for ($attempt = 0; $attempt -lt 60; $attempt++) {
        if ($process.HasExited) { throw "Qt wallet exited with code $($process.ExitCode)" }
        $result = & $cli @common getblockchaininfo 2>$null
        if ($LASTEXITCODE -eq 0) {
            if ((($result -join [Environment]::NewLine) | ConvertFrom-Json).chain -ne 'regtest') { throw 'Unexpected RPC chain' }
            $ready = $true
            break
        }
        Start-Sleep -Seconds 2
    }
    if (-not $ready) { throw 'Qt wallet did not start its regtest RPC' }
    Invoke-Checked $cli ($common + 'stop')
    if (-not $process.WaitForExit(30000) -or $process.ExitCode -ne 0) {
        throw 'Qt wallet did not shut down cleanly after RPC stop'
    }
} finally {
    if (-not $process.HasExited) { $process.Kill() }
    $log = Join-Path $dataDir 'regtest/debug.log'
    if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Tail 100 }
}
