# Only these two private opening tracks may enter the two packages.
function Get-OpeningHashes {
    $items = (Get-Content -LiteralPath "$PSScriptRoot\opening.json" -Raw | ConvertFrom-Json).PSObject.Properties
    $tracks = @{}
    foreach ($item in $items) {
        if ($item.Name -cnotin @('Introduction_generique_trailer.wav','Jungle_v1_Remastered.wav') -or
            $item.Value -notmatch '^[a-fA-F0-9]{64}$') { throw 'Unexpected opening manifest' }
        $tracks[$item.Name] = $item.Value
    }
    if ($tracks.Count -ne 2) { throw 'Two opening tracks required' }
    return $tracks
}

function Copy-OpeningAudio([string]$Destination) {
    $tracks = Get-OpeningHashes
    New-Item -ItemType Directory -Path $Destination -Force | Out-Null
    foreach ($name in $tracks.Keys) {
        $source = Join-Path "$PSScriptRoot\..\Private\Audio\Opening" $name
        if ((Get-FileHash -LiteralPath $source).Hash -ne $tracks[$name]) { throw "Invalid source $name" }
        Copy-Item -LiteralPath $source -Destination $Destination -Force
    }
}

function Test-OpeningAudio($Archive, [string]$Prefix) {
    $tracks = Get-OpeningHashes
    $audio = @($Archive.Entries | Where-Object { $_.FullName -match '\.wav$' })
    if ($audio.Count -ne 2) { throw 'Expected exactly two WAV files' }
    foreach ($entry in $audio) {
        $name = $entry.Name
        if (!$tracks.ContainsKey($name) -or $entry.FullName -cne "$Prefix/$name" -or
            $name -cnotin $tracks.Keys) { throw "Unexpected WAV $($entry.FullName)" }
        $stream = $entry.Open()
        $sha = [Security.Cryptography.SHA256]::Create()
        try {
            $actual = [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','')
            if ($actual -ne $tracks[$name]) { throw "Corrupt WAV $name" }
        } finally { $stream.Dispose(); $sha.Dispose() }
        $tracks.Remove($name)
    }
}
