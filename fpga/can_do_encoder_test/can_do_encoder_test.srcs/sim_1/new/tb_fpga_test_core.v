`timescale 1ns / 1ps
module tb_fpga_test_core;
    reg clk=0, reset=1, batch_start=0, batch_stop=0, test_ready=0, diag_fault=0;
    wire enc_a, enc_b, uart_tx;
    wire [3:0] an;
    wire [7:0] seg, scenario, phase;
    wire [15:0] run_seq;
    wire invalid;
    always #500 clk=~clk; // 1 MHz

    fpga_test_core #(
        .CLK_HZ(1_000_000), .BAUD(100_000), .US_BASELINE(10),
        .US_NO_EDGE_END(20), .US_GAP_END(20), .US_NORMAL_END(30),
        .US_GAP(5), .QUAD_STEP_US(2)
    ) dut(
        .clk(clk), .reset(reset), .batch_start(batch_start), .batch_stop(batch_stop),
        .test_ready(test_ready), .diag_fault(diag_fault), .enc_a(enc_a), .enc_b(enc_b),
        .uart_tx(uart_tx), .an(an), .seg(seg), .scenario(scenario), .phase(phase),
        .run_seq(run_seq), .invalid(invalid)
    );

    task wait_us(input integer n);
        begin repeat(n) @(posedge clk); end
    endtask
    task arm_next;
        begin
            test_ready=0; diag_fault=0; wait_us(5);
            test_ready=1; wait_us(5);
        end
    endtask

    initial begin
        $display("TEST: protocol-independent FPGA scenario engine");
        wait_us(4); reset=0; wait_us(5);
        test_ready=1; wait_us(5); batch_start=1; wait_us(1); batch_start=0;
        wait_us(4);
        if (scenario!=1 || phase!=1 || run_seq!=1) $fatal(1,"NORMAL baseline not entered");
        wait_us(7);
        if (phase!=2 || (enc_a===1'bx) || (enc_b===1'bx)) $fatal(1,"NORMAL waveform invalid");
        wait_us(20);
        if (scenario!=1 || phase!=3) $fatal(1,"NORMAL did not end");
        arm_next();
        if (scenario!=2 || run_seq!=2) $fatal(1,"NO_EDGE did not start");
        wait_us(12);
        if (phase!=2) $fatal(1,"NO_EDGE observation not entered");
        wait_us(4); diag_fault=1; wait_us(5);
        if (!dut.timing_valid || dut.latency_us==0) $fatal(1,"DIAG edge was not captured");
        wait_us(10);
        if (scenario!=2 || phase!=3) $fatal(1,"NO_EDGE did not end");
        arm_next();
        if (scenario!=3 || run_seq!=3) $fatal(1,"GAP_500 did not start");
        wait_us(12);
        if (phase!=2) $fatal(1,"GAP observation not entered");
        wait_us(4); diag_fault=1; wait_us(4); diag_fault=0;
        wait_us(12);
        if (scenario!=3 || phase!=3) $fatal(1,"GAP_500 did not end");
        $display("PASS: NORMAL, NO_EDGE, GAP_500 sequencing and DIAG capture");
        $finish;
    end
    initial begin #2000000; $fatal(1,"timeout"); end
endmodule
