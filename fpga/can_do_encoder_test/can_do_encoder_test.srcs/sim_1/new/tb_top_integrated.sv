`timescale 1ns/1ps
module tb_top_integrated;
    localparam integer CLOCKS_PER_BIT = 4;
    reg clk=0, reset=1, btnU=0, btnD=0, test_ready=0, diag_fault=0;
    reg [2:0] sw=0;
    wire uart_tx, enc_a, enc_b;
    wire [3:0] an;
    wire [7:0] seg;
    wire [15:0] led;
    top #(.CLOCK_HZ(1_000_000), .CLOCKS_PER_BIT(CLOCKS_PER_BIT), .INITIAL_TX_SEQ(0)) dut(.*);
    defparam dut.controls.STABLE_CYCLES=3;
    defparam dut.controller.BASELINE_US=20;
    defparam dut.controller.NORMAL_END_US=60;
    defparam dut.controller.FAULT_END_US=50;
    defparam dut.controller.GAP_US=10;
    defparam dut.controller.READY_GRACE_US=5;
    defparam dut.encoder.QUAD_STEP_US=5;
    always #5 clk=~clk;
    reg [119:0] expected_records [0:31];
    reg [7:0] expected_kinds [0:11];
    integer accepted=0, received=0, index, bit_index;
    reg [7:0] frame [0:21];
    reg [15:0] crc;
    reg [119:0] actual;
    function [15:0] crc_next(input [15:0] old_crc, input [7:0] data);
        reg [15:0] work;
        integer bit_no;
        begin
            work=old_crc ^ {data,8'h00};
            for(bit_no=0;bit_no<8;bit_no=bit_no+1)
                work=work[15] ? (work<<1)^16'h1021 : work<<1;
            crc_next=work;
        end
    endfunction
    always @(posedge clk) if(!reset && dut.event_valid && dut.event_ready) begin
        if(accepted>=12 || dut.event_data[119:112] !== expected_kinds[accepted])
            $fatal(1,"event order at %0d: type %0d",accepted,dut.event_data[119:112]);
        if(dut.event_data[119:112]==4 && (dut.event_data[47:16]==0 || !dut.event_data[2]))
            $fatal(1,"DIAG must carry measured latency and timing_valid");
        if(dut.event_data[111:96] !== (accepted<2 ? 16'd1 : accepted<6 ? 16'd2 : accepted<10 ? 16'd3 : 16'd4) ||
           dut.event_data[95:88] !== (accepted<2 || accepted>=10 ? 8'd1 : accepted<6 ? 8'd2 : 8'd3))
            $fatal(1,"run/scenario snapshot at %0d",accepted);
        if(dut.event_data[119:112]==4 &&
           (dut.event_data[47:16] !== dut.t1_us-dut.t0_us || dut.event_data[79:48] !== dut.t1_us))
            $fatal(1,"DIAG timestamp/latency snapshot");
        expected_records[accepted]=dut.event_data;
        accepted=accepted+1;
    end
    initial forever begin
        for(index=0;index<22;index=index+1) begin
            @(negedge uart_tx);
            repeat(CLOCKS_PER_BIT/2) @(posedge clk);
            if(uart_tx!==0) $fatal(1,"UART start");
            for(bit_index=0;bit_index<8;bit_index=bit_index+1) begin
                repeat(CLOCKS_PER_BIT) @(posedge clk);
                frame[index][bit_index]=uart_tx;
            end
            repeat(CLOCKS_PER_BIT) @(posedge clk);
            if(uart_tx!==1) $fatal(1,"UART stop");
        end
        if(frame[0]!==8'ha5 || frame[1]!==8'h5a || frame[2]!==1)
            $fatal(1,"UART header");
        if({frame[5],frame[4]}!==received) $fatal(1,"tx_seq");
        crc=16'hffff;
        for(index=2;index<20;index=index+1) crc=crc_next(crc,frame[index]);
        if({frame[21],frame[20]}!==crc) $fatal(1,"UART CRC");
        actual={frame[3],frame[7],frame[6],frame[8],frame[9],
                frame[13],frame[12],frame[11],frame[10],
                frame[17],frame[16],frame[15],frame[14],frame[19],frame[18]};
        if(received>=accepted || actual!==expected_records[received])
            $fatal(1,"UART snapshot mismatch at %0d",received);
        received=received+1;
    end
    task cycles(input integer n);
        repeat(n) begin @(posedge clk); #1; end
    endtask
    task press_start;
        @(negedge clk); btnU=1; cycles(8);
        @(negedge clk); btnU=0; cycles(8);
    endtask
    task next_ready;
        @(negedge clk); test_ready=0; diag_fault=0;
        cycles(6);
        @(negedge clk); test_ready=1;
    endtask
    initial begin
        expected_kinds[0]=2; expected_kinds[1]=5;
        expected_kinds[2]=2; expected_kinds[3]=3; expected_kinds[4]=4; expected_kinds[5]=5;
        expected_kinds[6]=2; expected_kinds[7]=3; expected_kinds[8]=4; expected_kinds[9]=5;
        expected_kinds[10]=2; expected_kinds[11]=6;
        cycles(5); @(negedge clk); reset=0; cycles(10);
        if(an!==4'b1110 || seg!==8'h92) $fatal(1,"idle FND S");
        press_start();
        if(!dut.batch_active || dut.run_seq!=0) $fatal(1,"must wait for READY");
        if(dut.u_fnd_controller.u_fnd_digit_display.display_data!==16'hfffb)
            $fatal(1,"waiting FND P");
        @(negedge clk); test_ready=1;
        wait(dut.wave_cmd==1); #1;
        if({enc_a,enc_b}!==0) $fatal(1,"START must begin at 00");
        wait({enc_a,enc_b}==2'b01);
        wait({enc_a,enc_b}==2'b11);
        wait({enc_a,enc_b}==2'b10);
        wait(dut.end_evt); cycles(2);
        if(dut.wave_cmd!=2) $fatal(1,"NORMAL must keep running until READY falls");
        next_ready();
        wait(dut.scenario==2 && dut.inject_evt); cycles(3);
        if(dut.wave_cmd!=3) $fatal(1,"NO_EDGE must HOLD");
        @(negedge clk); diag_fault=1; test_ready=0;
        wait(dut.diag_seen); cycles(2);
        if(!dut.timing_valid || dut.aborted_hold) $fatal(1,"DIAG/grace capture");
        wait(dut.end_evt); cycles(3);
        if(dut.scenario!=3) $fatal(1,"advance to GAP_500");
        next_ready();
        wait(dut.inject_evt);
        wait(dut.wave_cmd==4); cycles(1);
        if(dut.wave_cmd!=2) $fatal(1,"GAP resume");
        // Account for the two input synchronizer stages: DIAG and READY fall
        // reach the controller on the END boundary, not after observation closes.
        wait(dut.controller.run_elapsed==48);
        @(negedge clk); diag_fault=1; test_ready=0;
        wait(dut.end_evt); #1;
        if(!dut.diag_evt || !dut.timing_valid) $fatal(1,"DIAG/END boundary capture");
        cycles(2);
        @(negedge clk); test_ready=0; diag_fault=0; cycles(6);
        if(dut.batch_active || dut.invalid) $fatal(1,"batch completion");
        press_start(); next_ready(); wait(dut.start_evt);
        @(negedge clk); btnD=1; cycles(8);
        if(dut.batch_active || {enc_a,enc_b}!==0) $fatal(1,"STOP must return to 00");
        @(negedge clk); btnD=0; test_ready=0; cycles(10);
        wait(received==12);
        if(led[1] || led[2]) $fatal(1,"unexpected overflow/invalid");
        @(negedge clk); btnU=1; sw=3'b111; cycles(12);
        if(!dut.local_active || dut.wave_cmd!=0) $fatal(1,"held button on mode entry");
        @(negedge clk); btnU=0; cycles(8);
        press_start();
        if(dut.run_seq!=4 || accepted!=12 || dut.wave_cmd==0)
            $fatal(1,"local mode must reuse waveform without batch events");
        @(negedge clk); sw=0; cycles(10);
        if({enc_a,enc_b}!==0 || dut.local_active) $fatal(1,"local mode exit");
        $display("PASS: Top NORMAL/NO_EDGE/GAP, READY/DIAG latency, UART snapshots/CRC, STOP and local mode");
        $finish;
    end
    initial begin #500_000; $fatal(1,"Top timeout"); end
endmodule
