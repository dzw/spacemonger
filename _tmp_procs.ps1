Get-Process SpaceMonger -ErrorAction SilentlyContinue | ForEach-Object {
	$m = $_.Modules | Where-Object { $_.ModuleName -eq 'SpaceMonger.exe' } | Select-Object -First 1
	if ($m) {
		Write-Host ($_.Id.ToString() + ' base=0x' + $m.BaseAddress.ToString('X') + ' size=0x' + $m.ModuleMemorySize.ToString('X') + ' exe=' + $_.MainModule.FileName + ' started=' + $_.StartTime.ToString('HH:mm:ss'))
	} else {
		Write-Host ($_.Id.ToString() + ' modules inaccessible')
	}
}
Write-Host '---done---'
