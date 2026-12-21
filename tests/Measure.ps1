param([string]$State,[int]$Samples=6)
$app=Get-Process JarvisIsland
$idApp=$app.Id
$cpu=$app.TotalProcessorTime.TotalSeconds
$watch=[Diagnostics.Stopwatch]::StartNew()
$data=for ($i=0;$i -lt $Samples;$i++){
 Start-Sleep -Seconds 1
 $app.Refresh()
 $gpu=(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -Filter "Name like 'pid_${idApp}_%'" | Where-Object Name -Like "pid_${idApp}_*" | Measure-Object UtilizationPercentage -Maximum).Maximum
 $vram=(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory -Filter "Name like 'pid_${idApp}_%'" | Where-Object Name -Like "pid_${idApp}_*" | Measure-Object DedicatedUsage -Sum).Sum
 [pscustomobject]@{gpu=$gpu;ram=$app.WorkingSet64/1MB;vram=$vram/1MB}
}
$app.Refresh()
[pscustomobject]@{state=$State;seconds=$watch.Elapsed.TotalSeconds;cpu=100*($app.TotalProcessorTime.TotalSeconds-$cpu)/$watch.Elapsed.TotalSeconds/[Environment]::ProcessorCount;gpu=($data|Measure-Object gpu -Average).Average;ram=($data|Measure-Object ram -Average).Average;vram=($data|Measure-Object vram -Average).Average} | ConvertTo-Json -Compress

