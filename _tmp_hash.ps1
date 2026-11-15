foreach ($d in @('Release','Release-new','Release-fix')) {
	$p = "f:\PrjUnity\SpaceMonger\build\vs2026-x64\$d\SpaceMonger.exe"
	Write-Host ($d + '  ' + (Get-FileHash $p -Algorithm MD5).Hash.Substring(0,8) + '  ' + (Get-Item $p).LastWriteTime.ToString('HH:mm:ss'))
}
