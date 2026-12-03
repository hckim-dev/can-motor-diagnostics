`timescale 1ns/1ps
module tb_board_controls;
    reg clk=0, reset=1, start_button=0, stop_button=0;
    reg [2:0] sw=0;
    wire [2:0] selection;
    wire start_pulse, stop_pulse;
    integer starts=0, stops=0;
    board_controls #(.STABLE_CYCLES(3)) dut(.*);
    always #5 clk=~clk;
    always @(posedge clk) begin
        if(start_pulse) starts=starts+1;
        if(stop_pulse) stops=stops+1;
    end
    task cycles(input integer n);
        repeat(n) @(negedge clk);
    endtask
    initial begin
        cycles(2); reset=0; cycles(8);
        start_button=1; cycles(1); start_button=0; cycles(1);
        start_button=1; cycles(1); start_button=0; cycles(8);
        if(starts!=0) $fatal(1,"bounce created start");
        start_button=1; cycles(15);
        if(starts!=1) $fatal(1,"held button must emit one start");
        sw=7; cycles(10);
        if(selection!=7 || starts!=1) $fatal(1,"mode entry with held button");
        start_button=0; cycles(8);
        start_button=1; stop_button=1; cycles(8);
        if(starts!=2 || stops!=1) $fatal(1,"new start/stop pulses");
        start_button=0; stop_button=0; cycles(8);
        sw=0; stop_button=1; cycles(10);
        if(selection!=0 || stops!=2) $fatal(1,"fresh STOP lost on mode change");
        start_button=1; cycles(10);
        if(starts!=2) $fatal(1,"START accepted while STOP held");
        stop_button=0; cycles(10);
        if(starts!=2) $fatal(1,"held START replayed after STOP release");
        start_button=0; cycles(10);
        stop_button=1;
        repeat(12) begin sw[0]=~sw[0]; cycles(1); end
        if(stops!=3) $fatal(1,"unrelated switch bounce delayed STOP");
        reset=1; cycles(2);
        if(selection!=0 || start_pulse || stop_pulse) $fatal(1,"reset");
        $display("PASS: controls debounce, held button, mode entry, fresh press and reset");
        $finish;
    end
    initial begin #10000; $fatal(1,"controls timeout"); end
endmodule
