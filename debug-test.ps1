# Debug build and the six tests, with JUCE's debug output captured.
#   .\debug-test.ps1 [-BuildDir E:\chopshop-build-debug]
# JUCE writes assertion failures and leak reports with OutputDebugString, which a console never shows.
# This listens for it (the DBWIN buffer) while the tests run, and fails if any test hit one.
param([string] $BuildDir = 'E:\chopshop-build-debug')
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\env.ps1"

& "$PSScriptRoot\build.ps1" -BuildDir $BuildDir -Config Debug
if ($LASTEXITCODE) { exit $LASTEXITCODE }

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Text;
using System.Threading;

public static class DbWin
{
    static volatile bool stop;
    static Thread thread;
    public static readonly List<string> Lines = new List<string>();

    public static void Start()
    {
        var bufferReady = new EventWaitHandle (false, EventResetMode.AutoReset, "DBWIN_BUFFER_READY");
        var dataReady = new EventWaitHandle (false, EventResetMode.AutoReset, "DBWIN_DATA_READY");
        var mmf = MemoryMappedFile.CreateNew ("DBWIN_BUFFER", 4096);
        var view = mmf.CreateViewAccessor (0, 4096);
        thread = new Thread (() =>
        {
            var bytes = new byte[4092];
            while (! stop)
            {
                bufferReady.Set();
                if (! dataReady.WaitOne (200)) continue;
                int pid = view.ReadInt32 (0);
                view.ReadArray (4, bytes, 0, bytes.Length);
                int n = Array.IndexOf (bytes, (byte) 0);
                if (n < 0) n = bytes.Length;
                lock (Lines) Lines.Add (pid + ": " + Encoding.Default.GetString (bytes, 0, n).TrimEnd());
            }
            view.Dispose();
            mmf.Dispose();
        });
        thread.IsBackground = true;
        thread.Start();
    }

    public static void Stop() { stop = true; thread.Join(); }
}
'@

[DbWin]::Start()
ctest --test-dir $BuildDir --output-on-failure
$code = $LASTEXITCODE
Start-Sleep -Milliseconds 500
[DbWin]::Stop()

$out = Join-Path $BuildDir 'debug-output.txt'
[DbWin]::Lines | Set-Content $out
$bad = [DbWin]::Lines | Where-Object { $_ -match 'Assertion failure|Leaked objects' }
if ($bad) {
    Write-Output "JUCE debug output reported problems (all of it is in $out):"
    $bad | Select-Object -First 20
    exit 1
}
Write-Output "No JUCE assertion or leak report ($([DbWin]::Lines.Count) debug lines in $out)."
exit $code
