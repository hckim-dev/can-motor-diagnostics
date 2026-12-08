`timescale 1ns/1ps
module tb_local_profile;
    reg clk=0, reset=1, btnU=0, btnD=0, test_ready=1, diag_fault=0;
    reg [2:0] sw=0;
    wire uart_tx, enc_a, enc_b;
    wire [3:0] an;
    wire [7:0] seg;
    wire [15:0] led;
    top dut(.*);
    defparam dut.controls.STABLE_CYCLES=3;
    always #5 clk=~clk;
    reg [1:0] held;
    integer local_events=0;
    always @(posedge clk) if(!reset && dut.event_requests) local_events=local_events+1;
    task cycles(input integer n);
        repeat(n) @(negedge clk);
    endtask
    task start_local(input [1:0] selected);
        sw={1'b1,selected}; cycles(10);
        btnU=1; cycles(10); btnU=0; cycles(10);
        if(dut.scenario!=selected || dut.phase!=1 || dut.wave_cmd!=2)
            $fatal(1,"local selection/start %0d",selected);
    endtask
    task jump_to_us(input [31:0] relative_us);
        // Fast-forward only the shared timer, retaining the real controller FSM.
        dut.clock_us.tick_us=dut.controller.run_start_us+relative_us;
        cycles(4);
    endtask
    initial begin
        cycles(5); reset=0; sw=4; cycles(12);
        start_local(1);
        if(dut.measured_encoder.index!=0) $fatal(1,"capture did not restart");
        dut.measured_encoder.elapsed=dut.measured_encoder.next_event[31:2]-2;
        cycles(2);
        if({enc_a,enc_b}!==2'b10) $fatal(1,"local outputs are not captured A/B");
        jump_to_us(2_000_000);
        if(dut.phase!=2 || dut.wave_cmd!=2) $fatal(1,"NORMAL two-second boundary");
        jump_to_us(7_000_000);
        if(dut.wave_cmd!=0 || {enc_a,enc_b}!==0) $fatal(1,"NORMAL seven-second end");

        start_local(2); jump_to_us(2_000_000);
        if(dut.wave_cmd!=3) $fatal(1,"NO_EDGE two-second hold");
        held={enc_a,enc_b}; cycles(50);
        if({enc_a,enc_b}!==held) $fatal(1,"NO_EDGE output changed");
        jump_to_us(7_000_000);
        if(dut.wave_cmd!=0) $fatal(1,"NO_EDGE end");

        start_local(3); jump_to_us(2_000_000);
        if(dut.wave_cmd!=3) $fatal(1,"GAP hold");
        held={enc_a,enc_b}; jump_to_us(2_499_999);
        if(dut.wave_cmd!=3 || {enc_a,enc_b}!==held) $fatal(1,"GAP resumed early");
        jump_to_us(2_500_000);
        if(dut.wave_cmd!=2 || {enc_a,enc_b}!==2'b10) $fatal(1,"GAP resume edge");
        jump_to_us(7_500_000);
        if(dut.wave_cmd!=0 || {enc_a,enc_b}!==0) $fatal(1,"GAP end");

        start_local(1); sw=0; cycles(10);
        if(dut.local_active || {enc_a,enc_b}!==0) $fatal(1,"mode exit");
        if(dut.run_seq!=0 || local_events!=0) $fatal(1,"local capture altered batch records");
        $display("PASS: local measured mux, 2s injection, 7s replay, 500ms GAP, 7.5s end and batch isolation");
        $finish;
    end
    initial begin #100_000; $fatal(1,"local profile timeout"); end
endmodule
