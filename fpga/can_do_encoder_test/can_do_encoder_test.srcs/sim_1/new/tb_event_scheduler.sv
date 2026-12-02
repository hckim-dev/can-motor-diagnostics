`timescale 1ns/1ps
module tb_event_scheduler;
    reg clk=0, reset=1, event_ready=0;
    reg [4:0] requests=0;
    reg [599:0] records=0;
    wire event_valid, overflow_latched;
    wire [119:0] event_data;
    integer i;
    event_scheduler dut(.*);
    always #5 clk=~clk;
    task cycle;
        @(posedge clk); #1; @(negedge clk);
    endtask
    initial begin
        cycle(); reset=0;
        for(i=0;i<5;i=i+1) records[i*120 +: 120]=i+1;
        requests=5'b11111; cycle(); requests=0;
        repeat(3) cycle();
        if(!event_valid || event_data!==120'd1 || overflow_latched)
            $fatal(1,"simultaneous events not held");
        event_ready=1;
        for(i=1;i<=5;i=i+1) begin
            if(!event_valid || event_data!==i) $fatal(1,"event order %0d",i);
            cycle();
        end
        if(event_valid) $fatal(1,"queue must be empty");
        event_ready=0;
        requests=5'b11111; cycle();
        requests=5'b00111; cycle(); requests=0;
        if(dut.count!=8 || overflow_latched) $fatal(1,"capacity");
        // A full queue can pop and accept one event in the same clock.
        event_ready=1; requests=1; cycle();
        event_ready=0; requests=0;
        if(dut.count!=8 || overflow_latched || event_data!==120'd2)
            $fatal(1,"full simultaneous pop/push");
        requests=1; cycle(); requests=0;
        if(!overflow_latched || dut.count!=8) $fatal(1,"overflow not latched");
        reset=1; cycle();
        if(event_valid || overflow_latched) $fatal(1,"reset");
        $display("PASS: scheduler simultaneous order, backpressure, full pop/push, overflow and reset");
        $finish;
    end
    initial begin #10000; $fatal(1,"scheduler timeout"); end
endmodule
