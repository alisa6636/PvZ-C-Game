Start-Process -FilePath 'C:\homework\pvz_game.exe' -WorkingDirectory 'C:\homework'
Start-Sleep -Seconds 3
$p = Get-Process pvz_game -ErrorAction SilentlyContinue
if ($p) {
    Write-Host 'RUNNING OK'
    Stop-Process -Name pvz_game -Force
} else {
    Write-Host 'CRASHED'
}
