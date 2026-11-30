param(
  [Parameter(Mandatory=$true)][string]$BackupJson,
  [string]$Work = "$env:USERPROFILE\grimoire-p0"
)
$ErrorActionPreference = "Stop"
if (!(Test-Path $BackupJson)) { throw "M-Flasher backup metadata not found: $BackupJson" }
$meta = Get-Content $BackupJson -Raw | ConvertFrom-Json
foreach($k in @("model","firmware","chip key","flash","sha256","tool")) {
  if (!($meta.PSObject.Properties.Name -contains $k)) { throw "backup metadata missing '$k'" }
}
if ($meta.model -notmatch "FM-1") { throw "refusing non-FM-1 backup metadata: $($meta.model)" }
if ($meta.'chip key' -notmatch '^0x[0-9A-Fa-f]{4}$') { throw "invalid chip key: $($meta.'chip key')" }
if ($meta.flash -notin @("0x856014","0xB36014")) { throw "flash ID not in qualified planning set: $($meta.flash)" }
$bin=[IO.Path]::ChangeExtension((Resolve-Path $BackupJson).Path,".bin")
if (!(Test-Path $bin)) { throw "matching backup .bin not found: $bin" }
$actual=(Get-FileHash $bin -Algorithm SHA256).Hash.ToLower()
if ($actual -ne $meta.sha256.ToLower()) { throw "backup SHA-256 mismatch" }
New-Item -ItemType Directory -Force -Path $Work | Out-Null
$receipt=[ordered]@{
  model=$meta.model; firmware=$meta.firmware; bootloader=$meta.bootloader
  chip_key=$meta.'chip key'; flash=$meta.flash; backup_sha256=$actual
  mflasher=$meta.tool; status="PREFLIGHT PASS; NO DEVICE WRITE PERFORMED"
}
$receipt | ConvertTo-Json | Set-Content "$Work\owner-preflight.json" -Encoding utf8
Write-Host "Grimoire P0 owner preflight PASS"
Write-Host "  model: $($meta.model)"
Write-Host "  firmware: $($meta.firmware)"
Write-Host "  flash: $($meta.flash)"
Write-Host "  chip key: $($meta.'chip key')"
Write-Host "  backup SHA-256: $actual"
Write-Host "Receipt: $Work\owner-preflight.json"
Write-Host "No firmware was built or written."
