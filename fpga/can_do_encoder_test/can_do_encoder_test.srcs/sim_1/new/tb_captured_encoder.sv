`timescale 1ns/1ps
module tb_captured_encoder;
    reg clk=0, reset=1;
    reg [2:0] wave_cmd=0;
    wire enc_a, enc_b;
    captured_encoder dut(.*);
    always #5 clk=~clk;
    reg [31:0] expected [0:32767];
    reg [1:0] previous;
    reg [29:0] frozen;
    integer i;
    initial begin
        $readmemh("pwm_profile.mem", expected);
        repeat(3) @(negedge clk);
        reset=0; wave_cmd=1;
        repeat(2) @(negedge clk); wave_cmd=2;
        previous=0;
        for(i=0;i<=26655;i=i+1) begin
            // Advance past the synchronous ROM prefetch, then jump only the
            // idle counter; check both clocks around every real captured edge.
            repeat(2) @(negedge clk);
            dut.elapsed=expected[i][31:2]-2;
            @(posedge clk); #1;
            if({enc_a,enc_b}!==previous) $fatal(1,"early edge at %0d",i);
            @(posedge clk); #1;
            if({enc_a,enc_b}!==expected[i][1:0]) $fatal(1,"replay mismatch at %0d",i);
            previous=expected[i][1:0];
        end
        if(!dut.finished) $fatal(1,"profile must stop at seven seconds");
        repeat(5) @(negedge clk);
        if({enc_a,enc_b}!==previous) $fatal(1,"profile looped");
        wave_cmd=0; repeat(3) @(negedge clk);
        if({enc_a,enc_b}!==0) $fatal(1,"IDLE");
        wave_cmd=1; repeat(2) @(negedge clk); wave_cmd=2;
        repeat(10) @(negedge clk); wave_cmd=3;
        frozen=dut.elapsed; previous={enc_a,enc_b};
        repeat(20) @(negedge clk);
        if(dut.elapsed!==frozen || {enc_a,enc_b}!==previous) $fatal(1,"HOLD");
        wave_cmd=4; @(negedge clk);
        if({enc_a,enc_b}!==expected[0][1:0] || dut.index!=1) $fatal(1,"RESUME");
        repeat(3) @(negedge clk);
        if(dut.index!=1) $fatal(1,"repeated RESUME");
        reset=1; @(negedge clk);
        if({enc_a,enc_b}!==0 || dut.index!=0) $fatal(1,"reset");
        $display("PASS: all 26655 captured edges, 10ns timing, terminal hold, HOLD/RESUME and reset");
        $finish;
    end
    initial begin #5_000_000; $fatal(1,"captured encoder timeout"); end
endmodule
