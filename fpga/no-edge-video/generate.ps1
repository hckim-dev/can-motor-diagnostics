param(
    [Parameter(Mandatory)]
    [string]$VivadoBin,
    [string]$OutputDir,
    [string]$Font = (Join-Path ([Environment]::GetFolderPath('Fonts')) 'malgun.ttf')
)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$project = Join-Path $repo 'fpga/can_do_encoder_test/can_do_encoder_test.srcs'
$rtl = Join-Path $project 'sources_1/new'
$vivado = (Resolve-Path -LiteralPath $VivadoBin).Path
$fontPath = (Resolve-Path -LiteralPath $Font).Path
if (!$OutputDir) {
    $OutputDir = Join-Path $repo '.local/no-edge-video/fpga-waveform'
}
$out = (New-Item -ItemType Directory -Force -Path $OutputDir).FullName
Copy-Item -LiteralPath (Join-Path $rtl 'pwm_profile.mem') -Destination $out -Force

$sources = @(Get-ChildItem -LiteralPath $rtl -Filter '*.v' | ForEach-Object FullName)
$sources += Join-Path $project 'sources_1/imports/rtl/event_uart_pipeline.sv'
$sources += Join-Path $PSScriptRoot 'no_edge_video_trace.sv'

Push-Location $out
try {
    & (Join-Path $vivado 'xvlog.bat') -sv @sources
    if ($LASTEXITCODE -ne 0) { throw "xvlog failed ($LASTEXITCODE)" }
    & (Join-Path $vivado 'xelab.bat') -debug typical no_edge_video_trace -s no_edge_video_trace_sim
    if ($LASTEXITCODE -ne 0) { throw "xelab failed ($LASTEXITCODE)" }
    & (Join-Path $vivado 'xsim.bat') no_edge_video_trace_sim -runall *> simulation.log
    Get-Content simulation.log -Tail 12
    if ($LASTEXITCODE -ne 0 -or !(Select-String -Quiet 'PASS: 2840 production RTL edges' simulation.log)) {
        throw 'NO_EDGE simulation failed'
    }
    & python (Join-Path $PSScriptRoot 'render_waveform.py') $out --font $fontPath
    if ($LASTEXITCODE -ne 0) { throw "Waveform rendering failed ($LASTEXITCODE)" }
} finally {
    Pop-Location
}
