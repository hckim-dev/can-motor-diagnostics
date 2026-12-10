`timescale 1ns/1ps
module tb_real_test_demo;
    reg clk = 0, reset = 1, mode_test = 1, start = 0, stop = 0;
    reg a = 0, b = 0;
    wire pwm, tx, motor_led, test_led;
    always #5 clk = ~clk;
    real_test_demo #(
        .CLOCKS_PER_BIT(8), .DEBOUNCE_CYCLES(5),
        .PWM_PERIOD(8), .REAL_LIMIT(35),
        .REAL_SAMPLE_PERIOD(2), .TEST_SAMPLE_PERIOD(40), .REPORT_PERIOD(1900)
    ) dut (clk, reset, mode_test, start, stop, a, b, pwm, tx, motor_led, test_led);

    task wait_clocks(input integer n);
        repeat(n) @(negedge clk);
    endtask

    reg [7:0] incoming;
    reg [7:0] check = 0;
    integer byte_index = 0, received = 0, bit_index;
    initial forever begin
        @(negedge tx);
        #120;
        for (bit_index = 0; bit_index < 8; bit_index = bit_index + 1) begin
            incoming[bit_index] = tx;
            #80;
        end
        if (!tx) $fatal(1, "UART stop bit");
        case (byte_index)
            0: if (incoming != 8'hA5) $fatal(1, "UART sync 1");
            1: if (incoming != 8'h5A) $fatal(1, "UART sync 2");
            2: if (incoming != 1) $fatal(1, "UART version");
        endcase
        check = check ^ incoming;
        if (byte_index == 21) begin
            if (check != 0) $fatal(1, "UART checksum");
            received = received + 1;
            byte_index = 0;
        end else
            byte_index = byte_index + 1;
    end

    integer pwm_high_cycles;
    initial #200000 $fatal(1, "simulation timeout");
    always @(negedge clk)
        if (test_led && (pwm || motor_led))
            $fatal(1, "TEST must never enable motor drive");

    initial begin
        wait_clocks(4); reset = 0;
        wait_clocks(15);
        start = 1;
        wait_clocks(10);
        if (!dut.running || pwm) $fatal(1, "TEST start/PWM inhibit");
        start = 0;
        wait_clocks(2610);
        if (!dut.finished || dut.sample_count != 64 || dut.samples[63:0] !== {32{2'b10}})
            $fatal(1, "NO_EDGE should retain final level");

        start = 1;
        wait_clocks(10);
        mode_test = 0;
        wait_clocks(15);
        if (motor_led || test_led) $fatal(1, "held start must not arm REAL");
        start = 0;
        wait_clocks(12);
        start = 1;
        wait_clocks(12);
        if (!motor_led) $fatal(1, "fresh start required in REAL");
        pwm_high_cycles = 0;
        repeat (8) begin
            @(negedge clk);
            if (pwm) pwm_high_cycles = pwm_high_cycles + 1;
        end
        if (pwm_high_cycles != 8) $fatal(1, "REAL drive must stay high");
        start = 0;
        wait_clocks(4);
        if (pwm || motor_led) $fatal(1, "release should stop");
        wait_clocks(12);
        start = 1;
        wait_clocks(12);
        if (!motor_led) $fatal(1, "a second press after release must restart REAL");
        wait_clocks(48);
        if (pwm || motor_led) $fatal(1, "REAL limit should stop while held");
        wait_clocks(15);
        if (motor_led) $fatal(1, "held start must not restart after timeout");
        start = 0;
        wait_clocks(12);
        start = 1;
        wait_clocks(12);
        stop = 1;
        wait_clocks(4);
        if (pwm || motor_led) $fatal(1, "stop should inhibit PWM");
        stop = 0;
        wait_clocks(12);
        if (motor_led) $fatal(1, "held start must not restart after stop");
        start = 0;
        a = 1;
        b = 1;
        wait_clocks(150);
        if (dut.sample_count != 64 || dut.samples !== {64{2'b11}})
            $fatal(1, "REAL capture must use both external A/B pins");
        a = 0;
        wait_clocks(12);
        if (dut.samples[1:0] !== 2'b01)
            $fatal(1, "REAL capture must follow external A/B changes");

        start = 1;
        wait_clocks(12);
        if (!motor_led) $fatal(1, "REAL drive before switching");
        mode_test = 1;
        wait_clocks(4);
        if (pwm || motor_led) $fatal(1, "switching to TEST must inhibit PWM before debounce ends");
        wait_clocks(15);
        if (!test_led || dut.running) $fatal(1, "held start must not launch TEST");

        wait (received == 2);
        wait_clocks(2);
        mode_test = 0;
        start = 0;
        wait_clocks(12);
        start = 1;
        wait_clocks(12);
        if (!motor_led) $fatal(1, "REAL drive before reset");
        reset = 1;
        wait_clocks(4);
        if (pwm || motor_led) $fatal(1, "reset must inhibit PWM");
        reset = 0;
        wait_clocks(20);
        if (pwm || motor_led) $fatal(1, "held start must not restart after reset");
        start = 0;
        mode_test = 1;
        wait_clocks(12);
        start = 1;
        wait_clocks(12);
        start = 0;
        if (!dut.running || dut.finished || dut.sample_count != 0)
            $fatal(1, "next TEST must begin with a clean capture");
        wait (dut.sample_count == 32);
        wait_clocks(1);
        if (!dut.running || dut.samples[63:0] !== 64'h0055ffaa0055ffaa)
            $fatal(1, "first half must contain the normal A/B sequence");
        wait (dut.finished);
        wait_clocks(1);
        if (dut.sample_count != 64 || dut.samples[63:0] !== {32{2'b10}})
            $fatal(1, "repeated NO_EDGE must hold the final value");

        start = 1;
        wait_clocks(80);
        if (!dut.running) $fatal(1, "TEST must start again after completion");
        stop = 1;
        wait_clocks(4);
        if (dut.running || dut.finished || dut.sample_count != 0)
            $fatal(1, "BTNR must clear the interrupted TEST");
        $display("PASS repeating TEST and BTNR, REAL continuous drive and A/B, rearm, mode/reset inhibit, UART framing");
        $finish;
    end
endmodule
