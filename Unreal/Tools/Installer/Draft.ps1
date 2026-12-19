function Get-VerifiedDraft {
    if ($env:RELEASE_ID -notmatch '^[1-9][0-9]{0,18}$' -or $env:ZIP_HASH -notmatch '^[a-fA-F0-9]{64}$') {
        throw 'Expected a numeric release ID and SHA-256 digest.'
    }
    $response = gh api "repos/$env:GITHUB_REPOSITORY/releases/$env:RELEASE_ID"
    if ($LASTEXITCODE) { throw 'Could not read the draft release.' }
    $draft = $response | ConvertFrom-Json
    if (!$draft.draft -or $draft.target_commitish -ne $env:GITHUB_SHA -or
        $draft.tag_name -cnotmatch '^v[0-9]{1,4}\.[0-9]{1,4}\.[0-9]{1,4}$') {
        throw 'Use a vX.Y.Z draft targeting the exact SHA of this workflow run.'
    }
    $inputZip = @($draft.assets | Where-Object name -CEQ 'BreakPoint-Windows.zip')
    if ($inputZip.Count -ne 1 -or $inputZip[0].state -ne 'uploaded' -or
        $inputZip[0].digest -ne "sha256:$env:ZIP_HASH") {
        throw 'The original Windows build is missing or changed.'
    }
    return $draft
}
