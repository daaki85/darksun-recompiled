# try_on_windows.ps1 ZIP: the computer check, run on a CI machine as a new user with no administrator rights.
# Run 1: Windows as it is, every file marked as downloaded; every step must work and only RESULT.txt be left.
# Runs 2 and 3: the bundled Python and any DLL in test-work are refused, by file permissions and then by
# AppLocker, as a company would; those steps must say BLOCKED.
# It changes the machine (a user, AppLocker rules): for CI's throwaway machines only.
param([string]$Zip)
$ErrorActionPreference = 'Stop'
if (-not $env:GITHUB_ACTIONS) { throw 'only for a CI machine' }
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
$plain = 'Pt-' + [guid]::NewGuid().ToString('N').Substring(0, 16) + '!'
$pw = ConvertTo-SecureString $plain -AsPlainText -Force
New-LocalUser player -Password $pw -PasswordNeverExpires | Out-Null
Add-LocalGroupMember -SID S-1-5-32-545 -Member player -ErrorAction SilentlyContinue
$cred = New-Object Management.Automation.PSCredential("$env:COMPUTERNAME\player", $pw)
$bad = 0

function Try-It($name, $prepare) {
  $top = "C:\Players folder $name"                      # (a space in the path, as Documents folders have)
  New-Item -ItemType Directory $top | Out-Null
  Expand-Archive $Zip $top
  icacls $top /grant 'player:(OI)(CI)M' /T /Q | Out-Null
  $dir = "$top\recompiled-test"
  Get-ChildItem $dir -Recurse -File | ForEach-Object { Set-Content -LiteralPath $_.FullName -Stream Zone.Identifier -Value "[ZoneTransfer]`r`nZoneId=3" }
  if ($prepare) { & $prepare $dir }
  $before = Get-ChildItem $dir -Recurse | ForEach-Object FullName
  $p = Start-Process "$dir\dsun.exe" -WorkingDirectory $dir -Credential $cred -PassThru
  $t0 = Get-Date
  do { Start-Sleep 1; $r = Get-Content "$dir\RESULT.txt" -Raw -Encoding UTF8 -ErrorAction SilentlyContinue }
  until (($r -match 'WHAT IT MEANS') -or ((Get-Date) - $t0).TotalSeconds -gt 240)
  Start-Sleep 2
  $b = [Windows.Forms.SystemInformation]::VirtualScreen
  $bmp = New-Object Drawing.Bitmap $b.Width, $b.Height
  [Drawing.Graphics]::FromImage($bmp).CopyFromScreen($b.Location, [Drawing.Point]::Empty, $b.Size)
  $png = "$PWD\$name.png"; $bmp.Save($png)
  $bmp.Dispose()
  Write-Host "=====RESULT $name====="; Write-Host $r
  Write-Host "=====SHOT-$name-BEGIN====="; Write-Host ([Convert]::ToBase64String([IO.File]::ReadAllBytes($png), 'InsertLineBreaks')); Write-Host "=====SHOT-$name-END====="
  Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
  $new = Get-ChildItem $dir -Recurse | ForEach-Object FullName | Where-Object { $before -notcontains $_ }
  Write-Host "new in the folder: $($new -join ', ')"
  if ("$new" -ne "$dir\RESULT.txt") { Write-Host '::error::something else was left in the folder'; $script:bad = 1 }
  return $r
}

function Want($r, $state, $words) {
  if ($r -notmatch "(?m)^ *\d+\. $state +$([regex]::Escape($words))") { Write-Host "::error::expected $state for: $words"; $script:bad = 1 }
}

$r = Try-It 'plain'
if (([regex]::Matches($r, '(?m)^ *\d+\. WORKED')).Count -ne 12) { Write-Host '::error::a step did not work on plain Windows'; $bad = 1 }
if ($r -notmatch 'administrator: no') { Write-Host '::error::it ran as an administrator'; $bad = 1 }
$left = Get-ChildItem C:\Users\player -Recurse -Force -File -ErrorAction SilentlyContinue |
  Where-Object { $_.FullName -match 'dsun|recompiled|gcc|tcc|innoextract|practice|\\Temp\\' } | ForEach-Object FullName
Write-Host "in the user's own folders, by name: $($left -join ', ')"

function Must-Block($r) {
  Want $r 'BLOCKED' 'Start the bundled Python'
  Want $r 'BLOCKED' 'Load the file that GCC just made'
  Want $r 'BLOCKED' 'Load the file that TinyCC just made'
  Want $r 'WORKED' 'Compile a small piece of C (GCC)'
  if ($r -notmatch 'would not run here as it is') { Write-Host '::error::the meaning is wrong'; $script:bad = 1 }
}

$r = Try-It 'permissions' {
  param($dir)
  icacls "$dir\builder\python\python.exe" /deny 'player:(X)' | Out-Null
  New-Item -ItemType Directory "$dir\test-work" | Out-Null
  icacls "$dir\test-work" /grant 'player:(OI)(CI)M' /deny 'player:(OI)(IO)(X)' | Out-Null
}
Must-Block $r

function Rule($name, $act, $path) { "<FilePathRule Id=`"$([guid]::NewGuid())`" Name=`"$name`" Description=`"`" UserOrGroupSid=`"S-1-1-0`" Action=`"$act`"><Conditions><FilePathCondition Path=`"$path`" /></Conditions></FilePathRule>" }
$at = '%OSDRIVE%\Players folder applocker\recompiled-test'
$xml = '<AppLockerPolicy Version="1"><RuleCollection Type="Exe" EnforcementMode="Enabled">' +
  (Rule 'all' 'Allow' '*') + (Rule 'python' 'Deny' "$at\builder\python\*") +
  '</RuleCollection><RuleCollection Type="Dll" EnforcementMode="Enabled">' +
  (Rule 'alldll' 'Allow' '*') + (Rule 'new' 'Deny' "$at\test-work\*") + '</RuleCollection></AppLockerPolicy>'
Set-Content "$PWD\policy.xml" $xml
appidtel.exe start | Out-Host
sc.exe start appidsvc | Out-Host
Set-AppLockerPolicy -XmlPolicy "$PWD\policy.xml"
gpupdate /force | Out-Host
Start-Sleep 30
Get-Service appidsvc, applockerfltr -ErrorAction SilentlyContinue | Format-Table | Out-Host
$r = Try-It 'applocker'
Get-WinEvent -LogName 'Microsoft-Windows-AppLocker/EXE and DLL' -MaxEvents 400 -ErrorAction SilentlyContinue |
  Where-Object { $_.Id -in 8001, 8004 } | Select-Object -First 8 | ForEach-Object { Write-Host $_.Id $_.Message }
Must-Block $r
exit $bad
