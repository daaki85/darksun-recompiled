# try_on_windows.ps1 ZIP: the computer check, run on a CI machine as a new user with no administrator rights.
# Run 1: Windows as it is, every file marked as downloaded; every step must work and only RESULT.txt be left.
# Run 2: AppLocker rules refuse the bundled Python and any DLL in test-work; those steps must say BLOCKED.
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

function Try-It($name) {
  $top = "C:\Players folder $name"                      # (a space in the path, as Documents folders have)
  New-Item -ItemType Directory $top | Out-Null
  Expand-Archive $Zip $top
  icacls $top /grant 'player:(OI)(CI)M' /T /Q | Out-Null
  $dir = "$top\recompiled-test"
  Get-ChildItem $dir -Recurse -File | ForEach-Object { Set-Content -LiteralPath $_.FullName -Stream Zone.Identifier -Value "[ZoneTransfer]`r`nZoneId=3" }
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

$all = '<Conditions><FilePathCondition Path="*" /></Conditions>'
function Rule($id, $name, $act, $cond) { "<FilePathRule Id=`"$id`" Name=`"$name`" Description=`"`" UserOrGroupSid=`"S-1-1-0`" Action=`"$act`">$cond</FilePathRule>" }
$xml = '<AppLockerPolicy Version="1"><RuleCollection Type="Exe" EnforcementMode="Enabled">' +
  (Rule ([guid]::NewGuid()) 'all' 'Allow' $all) +
  (Rule ([guid]::NewGuid()) 'python' 'Deny' '<Conditions><FilePathCondition Path="*\builder\python\*" /></Conditions>') +
  '</RuleCollection><RuleCollection Type="Dll" EnforcementMode="Enabled">' +
  (Rule ([guid]::NewGuid()) 'alld' 'Allow' $all) +
  (Rule ([guid]::NewGuid()) 'new' 'Deny' '<Conditions><FilePathCondition Path="*\test-work\*" /></Conditions>') +
  '</RuleCollection></AppLockerPolicy>'
Set-Content policy.xml $xml
Set-AppLockerPolicy -XmlPolicy policy.xml
sc.exe start appidsvc | Out-Null
gpupdate /force | Out-Null
Start-Sleep 20
$r = Try-It 'blocked'
Want $r 'BLOCKED' 'Start the bundled Python'
Want $r 'BLOCKED' 'Load the file that GCC just made'
Want $r 'BLOCKED' 'Load the file that TinyCC just made'
Want $r 'WORKED' 'Compile a small piece of C (GCC)'
if ($r -notmatch 'would not run here as it is') { Write-Host '::error::the meaning is wrong'; $bad = 1 }
exit $bad
