# What Apple Music says it plays; "now.ps1 pause" / "play" / "next" sends that one command to Apple Music only.
param([string]$do = "", [double]$at = 0)
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null=[Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager,Windows.Media.Control,ContentType=WindowsRuntime]
$as=([System.WindowsRuntimeSystemExtensions].GetMethods() | ? { $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1' })[0]
function Wait-Op($op,$t){ $k=$as.MakeGenericMethod($t).Invoke($null,@($op)); $null=$k.Wait(8000); $k.Result }
$m=Wait-Op ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager]::RequestAsync()) ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager])
foreach ($s in $m.GetSessions()) {
  if ($s.SourceAppUserModelId -notlike 'AppleInc.AppleMusicWin*') { continue }
  if ($do -eq 'play') { $null=Wait-Op ($s.TryPlayAsync()) ([bool]); Start-Sleep 2 }
  if ($do -eq 'pause') { $null=Wait-Op ($s.TryPauseAsync()) ([bool]); Start-Sleep 2 }
  if ($do -eq 'next') { $null=Wait-Op ($s.TrySkipNextAsync()) ([bool]); Start-Sleep 3 }
  if ($do -eq 'seek') { "seek: " + (Wait-Op ($s.TryChangePlaybackPositionAsync([long]($at * 1e7))) ([bool])); Start-Sleep 1 }
  if ($do -eq 'restart') { $null=Wait-Op ($s.TrySkipPreviousAsync()) ([bool]); Start-Sleep 2 }
  $p=Wait-Op ($s.TryGetMediaPropertiesAsync()) ([Windows.Media.Control.GlobalSystemMediaTransportControlsSessionMediaProperties])
  "{0} | {1} - {2} | {3} | next {4}" -f $s.GetPlaybackInfo().PlaybackStatus,$p.Title,$p.Artist,$s.GetTimelineProperties().Position,$s.GetPlaybackInfo().Controls.IsNextEnabled
}
