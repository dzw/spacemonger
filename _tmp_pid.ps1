$p = Get-CimInstance Win32_Process -Filter 'ProcessId=18380' -ErrorAction SilentlyContinue
if ($p) {
	Write-Host ('exe=' + $p.ExecutablePath)
	Write-Host ('cmd=' + $p.CommandLine)
	Write-Host ('started=' + $p.CreationDate)
} else {
	Write-Host 'PID 18380 not found'
}
# Also list all SpaceMonger processes with paths via CIM
Get-CimInstance Win32_Process -Filter "Name='SpaceMonger.exe'" | ForEach-Object {
	Write-Host ('PID=' + $_.ProcessId + '  exe=' + $_.ExecutablePath + '  started=' + $_.CreationDate.ToString('HH:mm:ss'))
}
