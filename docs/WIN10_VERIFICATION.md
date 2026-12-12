# Windows 10 retest · AttendanceApp 2.1.3 LTS

Use the PC that showed desktop-wide pointer lag. Do not change scaling,
transparency, drivers, power options or timer settings.

1. Extract the ZIP to a new folder. Open the folder containing AttendanceApp.exe.
2. Open PowerShell there. Paste the following block for one isolated run.
   No administrator rights are needed. It creates a new test folder under TEMP.
   This run does not open your normal workbook or use your normal preferences.

```powershell
$test = Join-Path $env:TEMP ('Attendance213-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $test | Out-Null
$oldData = $env:ATTENDANCEAPP_DATA_DIR
$oldDiag = $env:ATTENDANCEAPP_DIAGNOSTICS
try {
    $env:ATTENDANCEAPP_DATA_DIR = $test
    $env:ATTENDANCEAPP_DIAGNOSTICS = '1'
    Start-Process -FilePath '.\AttendanceApp.exe' -Wait
} finally {
    $env:ATTENDANCEAPP_DATA_DIR = $oldData
    $env:ATTENDANCEAPP_DIAGNOSTICS = $oldDiag
}
Get-Content (Join-Path $test 'performance-2.1.3.txt')
```

3. Confirm version 2.1.3 and an opaque background. The native title bar may
   differ from Windows 11. Move the pointer across the desktop and another app.
   Drag the title bar for 30 seconds, then resize for 30 seconds.
4. Open Settings. Scroll in both directions and release the wheel. Open the
   theme menu, click Pure white and check that both windows change. Switch
   back to Pure black. Open the course menu, cancel with Escape and switch
   away with Alt+Tab.
   Check the pointer outside the app again. Minimize and restore, then leave
   the app untouched for a minute and close it normally.
5. If the desktop starts to lag, stop immediately and close the app with Alt+F4.
   Note whether closing restores the pointer. If needed, repeat in a fresh test
   run using Animation Off to separate motion from ordinary window painting.

Please report the Windows build, graphics adapter, when lag began or stopped
and the printed counters. Do not send attendance files or the entire folder.
The summary uses milliseconds for queue age (1001 means at least 1001 ms)
and microseconds for total paint and layout costs. Internal paints cannot
measure desktop presentation, hardware pointer latency or other applications.
