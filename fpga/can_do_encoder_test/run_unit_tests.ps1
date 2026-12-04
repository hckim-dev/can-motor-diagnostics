param(
    [string]$VivadoBin = 'C:\Xilinx\Vivado\2020.2\bin'
)

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$rtl = Join-Path $PSScriptRoot 'can_do_encoder_test.srcs\sources_1\new'
$sim = Join-Path $PSScriptRoot 'can_do_encoder_test.srcs\sim_1'
$scratch = Join-Path $repoRoot '.local\vivado-unit-tests'
New-Item -ItemType Directory -Force -Path $scratch | Out-Null

$tests = @(
    @{
        Name = 'tb_input_test_control'
        Sources = @(
            (Join-Path $rtl 'input_conditioner.v'),
            (Join-Path $rtl 'scenario_ctrl.v'),
            (Join-Path $rtl 'encoder_ab.v'),
            (Join-Path $rtl 'diag_capture.v'),
            (Join-Path $sim 'new\tb_input_test_control.v')
        )
    },
    @{
        Name = 'event_uart_pipeline_tb'
        Sources = @(
            (Join-Path $rtl 'event_fifo.v'),
            (Join-Path $rtl 'frame_encoder.v'),
            (Join-Path $rtl 'uart_tx.v'),
            (Join-Path $PSScriptRoot 'can_do_encoder_test.srcs\sources_1\imports\rtl\event_uart_pipeline.sv'),
            (Join-Path $sim 'imports\sim\event_uart_pipeline_tb.sv')
        )
    },
    @{
        Name = 'tb_fnd_controller'
        Sources = @(
            (Join-Path $rtl 'fnd_controller.v'),
            (Join-Path $sim 'new\tb_fnd_controller.v')
        )
    },
    @{
        Name = 'tb_top_integrated'
        Sources = @(
            Get-ChildItem -LiteralPath $rtl -Filter '*.v' | ForEach-Object FullName
        ) + @(
            (Join-Path $PSScriptRoot 'can_do_encoder_test.srcs\sources_1\imports\rtl\event_uart_pipeline.sv'),
            (Join-Path $sim 'new\tb_top_integrated.sv')
        )
    },
    @{
        Name = 'tb_event_scheduler'
        Sources = @(
            (Join-Path $rtl 'event_scheduler.v'),
            (Join-Path $sim 'new\tb_event_scheduler.sv')
        )
    },
    @{
        Name = 'tb_board_controls'
        Sources = @(
            (Join-Path $rtl 'board_controls.v'),
            (Join-Path $sim 'new\tb_board_controls.sv')
        )
    },
    @{
        Name = 'tb_captured_encoder'
        Sources = @(
            (Join-Path $rtl 'captured_encoder.v'),
            (Join-Path $sim 'new\tb_captured_encoder.sv')
        )
    },
    @{
        Name = 'tb_local_profile'
        Sources = @(
            Get-ChildItem -LiteralPath $rtl -Filter '*.v' | ForEach-Object FullName
        ) + @(
            (Join-Path $PSScriptRoot 'can_do_encoder_test.srcs\sources_1\imports\rtl\event_uart_pipeline.sv'),
            (Join-Path $sim 'new\tb_local_profile.sv')
        )
    }
)

$failedTests = @()
foreach ($test in $tests) {
    $runDir = Join-Path $scratch $test.Name
    New-Item -ItemType Directory -Force -Path $runDir | Out-Null
    Copy-Item -LiteralPath (Join-Path $rtl 'pwm_profile.mem') -Destination $runDir -Force
    Push-Location $runDir
    try {
        Write-Host "=== $($test.Name): xvlog ==="
        & (Join-Path $VivadoBin 'xvlog.bat') -sv @($test.Sources)
        if ($LASTEXITCODE -ne 0) { throw "xvlog failed for $($test.Name) ($LASTEXITCODE)" }

        Write-Host "=== $($test.Name): xelab ==="
        & (Join-Path $VivadoBin 'xelab.bat') $test.Name -s "$($test.Name)_sim"
        if ($LASTEXITCODE -ne 0) { throw "xelab failed for $($test.Name) ($LASTEXITCODE)" }

        Write-Host "=== $($test.Name): xsim ==="
        & (Join-Path $VivadoBin 'xsim.bat') "$($test.Name)_sim" -runall
        if ($LASTEXITCODE -ne 0) { throw "xsim failed for $($test.Name) ($LASTEXITCODE)" }
    }
    catch {
        $failedTests += $test.Name
        Write-Error $_ -ErrorAction Continue
    }
    finally {
        Pop-Location
    }
}

if ($failedTests.Count -gt 0) {
    throw "Failed test areas: $($failedTests -join ', ')"
}

Write-Host 'PASS: all FPGA test areas completed.'
