@echo off
rem Makes StopWatch Mic the sound input of this PC, for every app that follows the system input.
rem Double-click it while Talk is open on the watch. It installs nothing and needs no administrator rights.
set "SELF=%~f0"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$t = Get-Content -Raw -LiteralPath $env:SELF; iex $t.Substring($t.LastIndexOf('#powershell#'))"
pause
exit /b
#powershell#
$wanted = 'StopWatch Mic'
$nameKey = '{b3f8fa53-0004-438e-9003-51a46e139bfc},6'
$capture = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\MMDevices\Audio\Capture'
$active = 1

$device = Get-ChildItem $capture | Where-Object {
    $_.GetValue('DeviceState') -eq $active -and
    (Get-ItemProperty -LiteralPath (Join-Path $_.PSPath 'Properties')).$nameKey -like "*$wanted*"
} | Select-Object -First 1
if (-not $device) {
    Write-Host "$wanted was not found. Open Talk on the watch, then run this again."
    return
}

# Windows has no public way to set the default device. This is the interface that its own sound settings use.
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

[ComImport, Guid("f8679f50-850a-41cf-9c72-430f290290c8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IPolicyConfig {
    void Unused1(); void Unused2(); void Unused3(); void Unused4(); void Unused5();
    void Unused6(); void Unused7(); void Unused8(); void Unused9(); void Unused10();
    [PreserveSig] int SetDefaultEndpoint([MarshalAs(UnmanagedType.LPWStr)] string id, int role);
}

[ComImport, Guid("870af99c-171d-4f9e-af0d-e63df40c2bc9")]
class PolicyConfig { }

public static class SoundInput {
    public static int Set(string id) {
        var config = (IPolicyConfig)new PolicyConfig();
        int result = 0;
        for (int role = 0; role < 3 && result == 0; role++) result = config.SetDefaultEndpoint(id, role);
        return result;
    }
}
'@
$result = [SoundInput]::Set('{0.0.1.00000000}.' + $device.PSChildName)
if ($result -eq 0) {
    Write-Host "The sound input is now $wanted."
} else {
    Write-Host ("Windows did not accept it (0x{0:X8}). Choose $wanted in Settings > System > Sound > Input." -f $result)
}
