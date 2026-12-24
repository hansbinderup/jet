# Installs jet-cli on Windows from a Jet release, and adds it to your user's PATH:
#
#   irm https://hansbinderup.github.io/jet/install.ps1 | iex
#   & ([scriptblock]::Create((irm https://hansbinderup.github.io/jet/install.ps1))) 0.8.0
#
# The argument is the release to install [default: the latest].
#
# $env:JET_CLI_DIR        where to put jet-cli.exe [default: %LOCALAPPDATA%\Programs\jet-cli]
# $env:JET_CLI_RELEASES   a copy of the GitHub releases to download from
param([string]$Version = 'latest')

# In a script block, so that it changes no settings of the shell it runs in.
& {
  $ErrorActionPreference = 'Stop'
  $releases = if ($env:JET_CLI_RELEASES) { $env:JET_CLI_RELEASES } else { 'https://github.com/hansbinderup/jet/releases' }
  $dir = if ($env:JET_CLI_DIR) { $env:JET_CLI_DIR } else { Join-Path $env:LOCALAPPDATA 'Programs\jet-cli' }
  $url = if ($Version -eq 'latest') { "$releases/latest/download" }
    elseif ($Version -match '^v?[0-9]') { "$releases/download/v$($Version -replace '^v', '')" }
    else { throw "expected a version such as 0.8.0, got '$Version'" }

  $tmp = Join-Path ([IO.Path]::GetTempPath()) "jet-cli-$([Guid]::NewGuid())"
  New-Item -ItemType Directory -Force $tmp, $dir | Out-Null
  try {
    $zip = Join-Path $tmp 'jet-cli.zip'
    # curl.exe comes with Windows 10 and later.
    curl.exe -fsSL "$url/jet-cli-windows-x64.zip" -o $zip
    if ($LASTEXITCODE -ne 0) { throw "cannot download $url/jet-cli-windows-x64.zip" }
    $sums = curl.exe -fsSL "$url/jet-cli-sha256.txt"
    if ($LASTEXITCODE -ne 0) { throw "cannot download $url/jet-cli-sha256.txt" }
    if ($sums -notcontains "$((Get-FileHash $zip -Algorithm SHA256).Hash.ToLower())  jet-cli-windows-x64.zip") {
      throw "jet-cli-windows-x64.zip doesn't match its checksum, so nothing was installed"
    }
    Expand-Archive $zip $tmp
    Copy-Item (Join-Path $tmp 'jet-cli.exe') $dir -Force
  } finally {
    Remove-Item $tmp -Recurse -Force
  }

  Write-Host "Installed $(& (Join-Path $dir 'jet-cli.exe') --version) to $dir"
  # Through the registry: [Environment] would replace every %NAME% in PATH by its value today.
  $key = [Microsoft.Win32.Registry]::CurrentUser.CreateSubKey('Environment')
  $path = [string]$key.GetValue('Path', '', 'DoNotExpandEnvironmentNames')
  if (($path -split ';') -notcontains $dir) {
    $key.SetValue('Path', (@($path.TrimEnd(';'), $dir) -ne '' -join ';'), 'ExpandString')
    # Setting any variable, here one that doesn't exist, tells new terminals to read PATH again.
    [Environment]::SetEnvironmentVariable('JET_CLI_NONE', $null, 'User')
    Write-Host "Added $dir to your PATH; open a new terminal to use it."
  }
  $key.Close()
}
