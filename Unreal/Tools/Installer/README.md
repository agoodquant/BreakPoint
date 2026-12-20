# Windows installer

Players can [download Setup](https://github.com/agoodquant/BreakPoint/releases/latest/download/BreakPoint-Setup.exe)
or [get the portable ZIP](https://github.com/agoodquant/BreakPoint/releases/latest/download/BreakPoint-Windows.zip).
Both contain the same Windows x64 game. No Unreal Editor or Epic account is needed.
The game and Setup are unsigned. Compare downloads with the release's
[SHA-256 checksums](https://github.com/agoodquant/BreakPoint/releases/latest/download/SHA256SUMS.txt).

## Produce a release

Use a trusted Windows machine with Unreal Engine 5.9, the prepared local
character and court content, PowerShell 7.2 or later and GitHub CLI.
[Prepare the project](../../README.md) before packaging. Git stores the
generator code. The cooked character data is included in the game only.
The GitHub-hosted job builds Setup from that game on a fresh Windows VM.

1. Commit the code, push it to the default branch and check that you have
   no local edits. Run from the repository root. Choose an unused version
   number and a new, empty output directory outside the checkout.

   ```powershell
   $version = '0.1.0'
   $out = Join-Path $env:TEMP "BreakPoint-$version"
   $zip = Join-Path $out 'BreakPoint-Windows.zip'
   $tools = './Unreal/Tools/Installer'
   ./Unreal/Tools/PackageWindows.ps1 -Configuration Shipping -StageOnly
   $stage = './Unreal/Saved/StagedBuilds/Windows'
   ./Unreal/Tools/VerifyWindows.ps1 -GameDirectory $stage -Check Match -Bootstrap
   & "$tools/New-GameArchive.ps1" -GameDirectory $stage -Archive $zip
   ```

   The archive contains exactly the paths in [WindowsFiles.txt](WindowsFiles.txt).
   If a new engine build changes its dependencies, review the list against a
   clean stage. If the Shipping executable embeds a user profile, rebuild
   using an engine path outside the user profile. A temporary Windows drive
   mapping to the engine directory also works. Keep the working copy, source
   assets, debugging files, settings and captures out of the archive.

2. Sign in to the intended GitHub repository with GitHub CLI. Supply release
   notes with instructions and known limitations. Leave the release in draft.

   ```powershell
   $tag = "v$version"
   $commit = git rev-parse HEAD
   $hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
   gh release create $tag --draft --target $commit --title "Break Point $version" --notes-file "$out/notes.md" $zip
   if ($LASTEXITCODE) { throw 'Could not create the draft.' }
   $id = gh release view $tag --json databaseId --jq .databaseId
   gh workflow run windows-installer.yml --ref main -f release_id=$id -f package_sha256=$hash
   ```

   Alternatively use **Actions → Windows installer → Run workflow** on
   `main` with the draft's numeric ID and the original ZIP's SHA-256.
   The target must be the exact commit used for the run.

3. Review the [workflow run](../../../.github/workflows/windows-installer.yml).
   It checks the draft, download hash and paths, compiles Setup and installs
   into a directory with spaces. It compares all game files, launches a
   headless rally through the installed launcher, repairs a damaged file,
   checks the optional desktop shortcut and uninstalls while preserving an
   unrelated file. During silent repair, the test waits for the game to
   exit and [prevents Setup from closing or restarting other programs](https://jrsoftware.org/inno-setup/documentation/topic_setupcmdline.htm).
   It uploads Setup and checksums to the draft and compares
   GitHub's digests. It never publishes automatically.

4. Check the assets and publish the tested draft from **Releases**. Setup
   uses the same application ID across versions. To update, close the game
   and run the newer installer. To remove it, use **Windows Settings → Apps**.
   Saves and preferences live outside the per-user program directory.

## Build Setup locally

With Inno Setup 6.7.4 already installed, the same compiler step works without
GitHub. Use a new output directory. All dependencies for play are in the
installer, including Unreal's copy of the Microsoft runtime.

```powershell
& "$tools/Build-Setup.ps1" -Archive $zip -SHA256 $hash -GameVersion $version `
    -Compiler 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe' -Destination "$out/Build"
```

The automated installation and removal test is reserved for disposable
GitHub-hosted Windows runners. For a graphics check, run
[VerifyWindows.ps1](../VerifyWindows.ps1) against the installed game on
a PC with a Direct3D-capable GPU.
