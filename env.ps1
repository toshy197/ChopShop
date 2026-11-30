# Dot-source to put the portable Windows toolchain on PATH:  . .\env.ps1
# Layout expected under $env:CHOPSHOP_TOOLS (default E:\chopshop-tools):
#   msvc\ (portable-msvc.py output), cmake\, ninja\, mingit\, juce\, pluginval\
$tools = if ($env:CHOPSHOP_TOOLS) { $env:CHOPSHOP_TOOLS } else { 'E:\chopshop-tools' }
$msvc  = Join-Path $tools 'msvc'
if (-not (Test-Path "$msvc\VC\Tools\MSVC")) { throw "No toolchain at $msvc" }

$vc   = (Get-ChildItem "$msvc\VC\Tools\MSVC" -Directory | Select-Object -First 1).FullName
$kit  = "$msvc\Windows Kits\10"
$sdk  = (Get-ChildItem "$kit\bin" -Directory | Select-Object -First 1).Name
$cm   = (Get-ChildItem "$tools\cmake" -Directory | Select-Object -First 1).FullName

$env:INCLUDE = "$vc\include;$kit\Include\$sdk\ucrt;$kit\Include\$sdk\shared;$kit\Include\$sdk\um;$kit\Include\$sdk\winrt;$kit\Include\$sdk\cppwinrt"
$env:LIB     = "$vc\lib\x64;$kit\Lib\$sdk\ucrt\x64;$kit\Lib\$sdk\um\x64"
$env:VCToolsInstallDir = "$vc\"
$env:WindowsSdkBinPath = "$kit\bin\"
$env:WindowsSDKVersion = "$sdk\"

$front = "$vc\bin\Hostx64\x64;$kit\bin\$sdk\x64;$kit\bin\$sdk\x64\ucrt;$cm\bin;$tools\ninja;$tools\mingit\cmd"
if (-not $env:PATH.StartsWith($front)) { $env:PATH = "$front;$env:PATH" }

# keep compiler scratch files off the system drive
$tmp = Join-Path $tools 'tmp'
New-Item -ItemType Directory -Force $tmp | Out-Null
$env:TEMP = $tmp
$env:TMP  = $tmp

$env:CHOPSHOP_JUCE = (Get-ChildItem "$tools\juce" -Directory | Select-Object -First 1).FullName
