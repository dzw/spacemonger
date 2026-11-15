$dirs = @('Release','Release-new','Release-fix','Debug')
foreach ($d in $dirs) {
	$p = "f:\PrjUnity\SpaceMonger\build\vs2026-x64\$d\SpaceMonger.exe"
	if (Test-Path $p) {
		$state = 'UNLOCKED'
		try { $fs = [IO.File]::Open($p,'Open','ReadWrite','None'); $fs.Close() } catch { $state = 'LOCKED' }
		Write-Host ("{0,-12} {1}  {2}" -f $d, (Get-Item $p).LastWriteTime.ToString('HH:mm:ss'), $state)
	}
}
Get-CimInstance Win32_Process -Filter "Name='SpaceMonger.exe'" | ForEach-Object {
	Write-Host ('RUNNING PID=' + $_.ProcessId + ' started=' + $_.CreationDate.ToString('HH:mm:ss') + ' path=' + $_.ExecutablePath)
}
