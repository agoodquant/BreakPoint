# Run after "Play Unreal.cmd" -test with the prepared player assets.
$ErrorActionPreference = "Stop"
$Saved = Join-Path $PSScriptRoot "../Saved"
$Court = Get-Content -LiteralPath (Join-Path $Saved "CourtTest.log") -Raw
foreach ($Slot in @("Home", "Visitor")) {
    if ($Court -notmatch "BREAKPOINT_FACE $Slot sections=[3-9] ") {
        throw "The $Slot player is using the original mesh. Review the face-generation log."
    }
}
if ($Court -notmatch "BREAKPOINT_SMOKE PASS" -or $Court -notmatch "BREAKPOINT_POINTER PASS") {
    throw "Match or pointer checks failed."
}
if ($Court -notmatch "BREAKPOINT_FREEZE PASS" -or $Court -notmatch "BREAKPOINT_BLINK 1\.000" -or $Court -notmatch "BREAKPOINT_REPLAY PASS contacts=4") {
    throw "Blink or replay camera check failed."
}
foreach ($Player in @(0,1)) {
    if ($Court -notmatch "BREAKPOINT_BODY player=$Player vertices=\d{5}") {
        throw "Missing fitted limb geometry for player $Player."
    }
    if ($Court -notmatch "BREAKPOINT_RIG player=$Player visible=(\d+) source=(\d+) kit=1" -or
        [int]$Matches[1] -le 0 -or [int]$Matches[1] -ge [int]$Matches[2]) {
        throw "Player $Player needs the new kit and compact body mesh."
    }
}
foreach ($Frame in @("Blink","Menu","Windup","Serve","Impact","Return","Replay","Drive")) {
    if ($Court -notmatch ('Tracing Screenshot "Harbour' + $Frame + '"')) {
        throw "The latest match did not capture $Frame."
    }
}
if ($Court -match "Failed to compile Material.*(/Game/Harbour|M_MatchKit)") {
    throw "Player shader compilation failed."
}
$HomePlayer = Get-FileHash -LiteralPath (Join-Path $Saved "Players/Home.bin")
$Visitor = Get-FileHash -LiteralPath (Join-Path $Saved "Players/Visitor.bin")
if ($HomePlayer.Hash -eq $Visitor.Hash) {
    throw "Players have identical geometry."
}
Write-Output "Two distinct local faces loaded in the rendered match."
& (Join-Path $PSScriptRoot "CheckScreens.ps1")
