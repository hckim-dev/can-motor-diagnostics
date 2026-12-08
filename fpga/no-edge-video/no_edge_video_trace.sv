`timescale 1ns/1ps
module no_edge_video_trace;
    reg clk=0, reset=1, btnU=0, btnD=0, test_ready=0, diag_fault=0;
    reg [2:0] sw=0;
    wire uart_tx, enc_a, enc_b;
    wire [3:0] an;
    wire [7:0] seg;
    wire [15:0] led;
    top dut(.*);
    defparam dut.controls.STABLE_CYCLES=3;
    always #5 clk=~clk;

    reg [31:0] profile [0:32767];
    reg [31:0] event_tick;
    reg [1:0] held;
    integer out, index;

    task cycles(input integer n);
        repeat(n) @(negedge clk);
    endtask

    initial begin
        $readmemh("pwm_profile.mem", profile);
        out = $fopen("no-edge-trace.csv", "w");
        if (!out) $fatal(1, "could not open trace");
        $fdisplay(out, "time_ns,a,b,event");
        cycles(5); reset=0; sw=3'b110; cycles(20);
        btnU=1; cycles(10); btnU=0; cycles(10);
        if (dut.scenario != 2 || dut.wave_cmd != 2 || {enc_a,enc_b} != 0)
            $fatal(1, "NO_EDGE did not start");
        $fdisplay(out, "0,%0d,%0d,START", enc_a, enc_b);

        // Jump through idle clock spans only. Execute each recorded edge in the
        // production ROM reader and observe the actual A/B outputs of top.
        index=0;
        while ((profile[index] >> 2) < 200_000_000) begin
            event_tick=profile[index] >> 2;
            cycles(2);
            if (dut.measured_encoder.index != index || dut.measured_encoder.elapsed >= event_tick)
                $fatal(1, "unexpected ROM progress at edge %0d", index);
            dut.measured_encoder.elapsed=event_tick-1;
            cycles(1);
            if ({enc_a,enc_b} !== profile[index][1:0])
                $fatal(1, "A/B mismatch at edge %0d", index);
            $fdisplay(out, "%0d,%0d,%0d,EDGE", event_tick*64'd10, enc_a, enc_b);
            index=index+1;
        end

        held={enc_a,enc_b};
        dut.clock_us.tick_us=dut.controller.run_start_us+2_000_000;
        cycles(4);
        if (dut.wave_cmd != 3 || {enc_a,enc_b} !== held)
            $fatal(1, "NO_EDGE boundary failed");
        $fdisplay(out, "2000000000,%0d,%0d,HOLD", enc_a, enc_b);

        // If HOLD failed, the next ROM edge would appear within these clocks.
        dut.measured_encoder.elapsed=(profile[index] >> 2)-1;
        cycles(50);
        if (dut.measured_encoder.index != index || {enc_a,enc_b} !== held)
            $fatal(1, "edge leaked during HOLD");
        dut.clock_us.tick_us=dut.controller.run_start_us+6_999_999;
        cycles(4);
        if (dut.wave_cmd != 3 || {enc_a,enc_b} !== held)
            $fatal(1, "HOLD did not persist to end");
        dut.clock_us.tick_us=dut.controller.run_start_us+7_000_000;
        cycles(4);
        if (dut.wave_cmd != 0 || {enc_a,enc_b} !== 0)
            $fatal(1, "NO_EDGE did not return to idle");
        $fdisplay(out, "7000000000,%0d,%0d,END", enc_a, enc_b);
        $fclose(out);
        $display("PASS: %0d production RTL edges, HOLD at 2 s, END at 7 s", index);
        $finish;
    end
    initial begin
        #1_000_000;
        $fatal(1, "capture timeout");
    end
endmodule
