# 构建并运行全部测试。自动加载 VS DevShell，修补 sandbox 下为空的 INCLUDE。
param(
    [string]$BuildPreset = 'Build Debug',
    [string]$TestPreset  = 'Test Debug',
    [switch]$CleanTarget
)

$ErrorActionPreference = 'Stop'

function Resolve-VsInstallPath {
    if ($env:VSINSTALLDIR) {
        $probe = Join-Path $env:VSINSTALLDIR 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
        if (Test-Path $probe) { return $env:VSINSTALLDIR }
    }
    $candidates = @(
        'D:\Program Files\Microsoft Visual Studio\2022\Community',
        'C:\Program Files\Microsoft Visual Studio\2022\Community',
        'D:\Program Files\Microsoft Visual Studio\2022\Professional',
        'C:\Program Files\Microsoft Visual Studio\2022\Professional',
        'D:\Program Files\Microsoft Visual Studio\2022\Enterprise',
        'C:\Program Files\Microsoft Visual Studio\2022\Enterprise'
    )
    foreach ($candidate in $candidates) {
        if (Test-Path (Join-Path $candidate 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')) {
            return $candidate
        }
    }
    throw '未找到 Visual Studio。请设置 VSINSTALLDIR，或把安装路径加入候选列表。'
}

$install = Resolve-VsInstallPath
Import-Module (Join-Path $install 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $install -SkipAutomaticLocation `
    -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null

if ($CleanTarget) {
    cmake --build --preset $BuildPreset --clean-first
} else {
    cmake --build --preset $BuildPreset
}
if ($LASTEXITCODE -ne 0) { throw "构建失败：$BuildPreset" }

# 视图/编辑器测试必须在 offscreen 平台下运行。
$env:QT_QPA_PLATFORM = 'offscreen'
ctest --preset $TestPreset --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "测试失败：$TestPreset" }

Write-Host '构建与测试全部通过。' -ForegroundColor Green
