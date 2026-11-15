$p = 'f:\PrjUnity\SpaceMonger\build\vs2026-x64\Release\sm_keys.log'
Get-Content $p -Encoding Unicode | ForEach-Object { Write-Host $_ }
