#requires -Version 7.2
# Only provision a compiler on a fresh, GitHub-hosted runner. Local builds
# use the path of an existing ISCC.exe supplied directly to Build-Setup.
$ErrorActionPreference = 'Stop'
if (!$IsWindows -or $env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted') {
    throw 'Provisioning is only supported on a fresh GitHub-hosted Windows VM.'
}
$uri = 'https://github.com/jrsoftware/issrc/releases/download/is-6_7_4/innosetup-6.7.4.exe'
$sha = 'a549929319f9120716677c685535ca4671e4b937b5fdc87e2585f32d8eb30e8c'
$exe = Join-Path $env:RUNNER_TEMP 'inno-compiler.exe'
$folder = Join-Path $env:RUNNER_TEMP 'Inno'
$ProgressPreference = 'SilentlyContinue'
Invoke-WebRequest -Uri $uri -OutFile $exe -MaximumRetryCount 2
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $sha) {
    throw 'Inno Setup download did not match the pinned release.'
}
if ((Get-AuthenticodeSignature -LiteralPath $exe).Status -ne 'Valid') {
    throw 'Compiler installer signature validation failed.'
}
$options = @('/CURRENTUSER', '/SP-', '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/NOICONS', "/DIR=""$folder""")
$run = Start-Process -FilePath $exe -WindowStyle Hidden -ArgumentList $options -Wait -PassThru
if ($run.ExitCode -or !(Test-Path -LiteralPath (Join-Path $folder 'ISCC.exe'))) {
    throw "Could not install Inno Setup ($($run.ExitCode))."
}
