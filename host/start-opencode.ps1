[CmdletBinding(DefaultParameterSetName = 'Session')]
param(
    [Parameter(Position = 0)]
    [string] $Password,

    [ValidateNotNullOrEmpty()]
    [string[]] $Directory = @('.'),

    [Parameter(Mandatory, ParameterSetName = 'Handheld')]
    [switch] $Handheld,

    [Parameter(ParameterSetName = 'Handheld')]
    [string] $Port = 'COM9'
)

$ErrorActionPreference = 'Stop'

if (-not $Handheld -and $Directory.Count -ne 1) {
    throw 'Open one project per OpenCode terminal. Use -Handheld to watch several projects.'
}

$folders = @(foreach ($path in $Directory) {
    $folder = Get-Item -LiteralPath $path
    if ($folder -isnot [System.IO.DirectoryInfo]) {
        throw "OpenCode project path must be a folder: $path"
    }
    $folder.FullName
})

$previousPassword = $env:OPENCODE_PASSWORD
if (-not $Password) {
    $Password = $previousPassword
}
if (-not $Password) {
    $enteredPassword = Read-Host 'OpenCode server password' -AsSecureString
    $Password = [pscredential]::new('opencode', $enteredPassword).GetNetworkCredential().Password
    if (-not $Password) {
        throw 'Enter the OpenCode server password.'
    }
}

try {
    $env:OPENCODE_PASSWORD = $Password
    if ($Handheld) {
        $hostArgs = @('run', '--project', $PSScriptRoot, (Join-Path $PSScriptRoot 'host_serial.py'), $Port, '--opencode')
        foreach ($folder in $folders) {
            $hostArgs += @('--directory', $folder)
        }
        & uv @hostArgs
    } else {
        Push-Location -LiteralPath $folders[0]
        try {
            & opencode --server 'http://127.0.0.1:4096'
        } finally {
            Pop-Location
        }
    }
    exit $LASTEXITCODE
} finally {
    $env:OPENCODE_PASSWORD = $previousPassword
}
