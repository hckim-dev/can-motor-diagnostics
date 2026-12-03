`timescale 1ns/1ps
module tb_top_integrated;
    localparam integer CLOCKS_PER_BIT = 4;
    localparam integer CLOCKS_PER_US = 10;
    localparam integer STATUS_PERIOD_MS = 1;
    localparam integer BASELINE_US = 2200;
    localparam integer NORMAL_END_US = 4800;
    localparam integer FAULT_END_US = 2700;
    localparam integer READY_GRACE_US = 80;
    localparam integer RUN_EVENT_COUNT = 24;
    reg clk=0, reset=1, btnU=0, btnD=0, test_ready=0, diag_fault=0;
    reg [2:0] sw=0;
    wire uart_tx, enc_a, enc_b;
    wire [3:0] an;
    wire [7:0] seg;
    wire [15:0] led;
    top #(
        .CLOCK_HZ(1_000_000 * CLOCKS_PER_US), .CLOCKS_PER_BIT(CLOCKS_PER_BIT), .INITIAL_TX_SEQ(0),
        .STATUS_PERIOD_MS(STATUS_PERIOD_MS)
    ) dut(.*);
    defparam dut.controls.STABLE_CYCLES=3;
    defparam dut.controller.BASELINE_US=BASELINE_US;
    defparam dut.controller.NORMAL_END_US=NORMAL_END_US;
    defparam dut.controller.FAULT_END_US=FAULT_END_US;
    defparam dut.controller.GAP_US=10;
    defparam dut.controller.READY_GRACE_US=READY_GRACE_US;
    defparam dut.encoder.QUAD_STEP_US=5;
    always #5 clk=~clk;
    reg [119:0] expected_records [0:127];
    reg [31:0] expected_events [0:RUN_EVENT_COUNT-1];
    reg [31:0] previous_status_tick, baseline_tick, inject_tick;
    reg [15:0] idle_status_run;
    reg baseline_status_seen=0, observe_status_seen=0, status_deferred=0;
    integer accepted=0, received=0, index, bit_index;
    integer run_events=0, status_count=0;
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
    always @(posedge clk) if (!dut.core_reset) begin
        if (dut.status_pending && !dut.uart_queue_idle && !dut.send_status)
            status_deferred=1;
        if (dut.event_valid && dut.event_ready) begin
            if (accepted >= 128)
                $fatal(1,"unexpected UART frame count");
            if (dut.event_data[119:112] == 1) begin
                if (dut.event_data[47:16] != 0 || dut.scheduled_valid || dut.event_requests)
                    $fatal(1,"STATUS must yield to run events and carry no value");
                case (dut.event_data[87:80])
                    0: begin
                        if (dut.event_data[95:88] != 0 || dut.event_data[2])
                            $fatal(1,"idle STATUS must have no scenario or valid timing");
                        idle_status_run=dut.event_data[111:96];
                    end
                    1, 2: begin
                        if (dut.event_data[111:96] == 0 || dut.event_data[95:88] == 0)
                            $fatal(1,"active STATUS must identify the run");
                        if (dut.event_data[111:96] == 1) begin
                            if (dut.event_data[87:80] == 1)
                                baseline_status_seen=1;
                            else
                                observe_status_seen=1;
                        end
                    end
                    default: $fatal(1,"unexpected STATUS phase");
                endcase
                if (status_count == 2 &&
                    dut.event_data[79:48] - previous_status_tick != STATUS_PERIOD_MS * 1000)
                    $fatal(1,"idle STATUS period");
                previous_status_tick=dut.event_data[79:48];
                status_count=status_count+1;
            end else begin
                if (run_events >= RUN_EVENT_COUNT ||
                    dut.event_data[119:88] !== expected_events[run_events])
                    $fatal(1,"kind/run/scenario at %0d: %h",run_events,dut.event_data[119:88]);
                if (dut.event_data[119:112] == 2)
                    baseline_tick=dut.event_data[79:48];
                if (dut.event_data[119:112] == 3) begin
                    inject_tick=dut.event_data[79:48];
                    if (inject_tick - baseline_tick != BASELINE_US)
                        $fatal(1,"UART baseline length: %0d, expected %0d",
                               inject_tick - baseline_tick, BASELINE_US);
                end
                if (dut.event_data[119:112] == 5 &&
                    dut.event_data[79:48] - inject_tick !=
                    (dut.event_data[95:88] == 1 ? NORMAL_END_US : FAULT_END_US) - BASELINE_US)
                    $fatal(1,"UART observation duration");
                if (dut.event_data[119:112] == 4) begin
                    if (dut.event_data[95:88] == 1) begin
                        if (dut.event_data[47:16] != 0 || dut.event_data[2] || !dut.event_data[1])
                            $fatal(1,"unexpected NORMAL DIAG must carry only edge evidence");
                    end else if (dut.event_data[47:16] == 0 || !dut.event_data[2] ||
                                 dut.event_data[47:16] !== dut.t1_us-dut.t0_us ||
                                 dut.event_data[79:48] !== dut.t1_us) begin
                        $fatal(1,"DIAG must carry valid measured latency and timestamp");
                    end
                end
                run_events=run_events+1;
            end
            expected_records[accepted]=dut.event_data;
            accepted=accepted+1;
        end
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
        if ($test$plusargs("uart_hex")) begin
            $write("UART ");
            for (index=0;index<22;index=index+1) $write("%02x",frame[index]);
            $write("\n");
        end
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
    task pulse_diag;
        // STATUS 주기보다 짧은 펄스도 DIAG_EDGE로 보존한다.
        @(negedge clk); diag_fault=1;
        @(negedge clk); diag_fault=0;
    endtask
    task press_stop;
        @(negedge clk); btnD=1; cycles(8);
        if (dut.batch_active || {enc_a,enc_b} !== 0)
            $fatal(1,"STOP must cancel batch and return to 00");
        @(negedge clk); btnD=0; cycles(8);
    endtask
    initial begin
        // 프레임 종류, 회차 번호, 시나리오 순으로 기대값을 비교한다.
        expected_events[0]=32'h02_0001_01; expected_events[1]=32'h03_0001_01; expected_events[2]=32'h05_0001_01;
        expected_events[3]=32'h02_0002_02; expected_events[4]=32'h03_0002_02;
        expected_events[5]=32'h04_0002_02; expected_events[6]=32'h05_0002_02;
        expected_events[7]=32'h02_0003_03; expected_events[8]=32'h03_0003_03;
        expected_events[9]=32'h04_0003_03; expected_events[10]=32'h05_0003_03;
        expected_events[11]=32'h02_0004_01; expected_events[12]=32'h06_0004_01;
        expected_events[13]=32'h02_0005_01; expected_events[14]=32'h04_0005_01;
        expected_events[15]=32'h03_0005_01; expected_events[16]=32'h05_0005_01;
        expected_events[17]=32'h02_0006_01; expected_events[18]=32'h03_0006_01;
        expected_events[19]=32'h04_0006_01; expected_events[20]=32'h05_0006_01;
        expected_events[21]=32'h02_0007_01; expected_events[22]=32'h03_0007_01;
        expected_events[23]=32'h06_0007_01;
        cycles(5); @(negedge clk); reset=0;
        cycles(1);
        if(dut.core_reset !== 1'b1) $fatal(1,"reset released before synchronization");
        cycles(1);
        if(dut.core_reset !== 1'b0) $fatal(1,"reset must release after two clocks");
        cycles(8);
        if(an!==4'b1110 || seg!==8'h92) $fatal(1,"idle FND S");
        wait(status_count==3);
        if(idle_status_run!==0) $fatal(1,"boot STATUS run/scenario");
        @(negedge clk); force dut.uart_queue_idle=1'b0;
        wait(dut.status_pending); cycles(2);
        if(status_count!=3 || !dut.status_pending)
            $fatal(1,"busy UART must retain pending STATUS");
        @(negedge clk); release dut.uart_queue_idle;
        wait(status_count==4);
        press_start();
        if(!dut.batch_active || dut.run_seq!=0) $fatal(1,"must wait for READY");
        if(dut.u_fnd_controller.u_fnd_digit_display.display_data!==16'hfffb)
            $fatal(1,"waiting FND P");
        press_stop();
        if(run_events!=0 || dut.run_seq!=0) $fatal(1,"STOP before first run must not create ABORT");
        press_start();
        // 동기화된 READY 상승과 µs 카운터 증가를 같은 클록에 맞춘다.
        wait(dut.clock_us.div_count==CLOCKS_PER_US-3);
        @(negedge clk); test_ready=1;
        wait(dut.wave_cmd==1); #1;
        if({enc_a,enc_b}!==0) $fatal(1,"START must begin at 00");
        wait({enc_a,enc_b}==2'b01);
        wait({enc_a,enc_b}==2'b11);
        wait({enc_a,enc_b}==2'b10);
        wait(dut.inject_evt); #1;
        if(dut.wave_cmd!=2 || dut.timing_valid)
            $fatal(1,"NORMAL INJECT must preserve the waveform and leave timing invalid");
        wait(dut.end_evt); cycles(2);
        if(dut.wave_cmd!=2) $fatal(1,"NORMAL must keep running until READY falls");
        next_ready();
        wait(dut.scenario==2 && dut.inject_evt); cycles(2 * CLOCKS_PER_US);
        if(dut.wave_cmd!=3) $fatal(1,"NO_EDGE must HOLD");
        @(negedge clk); diag_fault=1; test_ready=0;
        wait(dut.diag_seen); cycles(2);
        if(!dut.timing_valid || dut.aborted_hold) $fatal(1,"DIAG/grace capture");
        wait(dut.end_evt); cycles(3);
        if(dut.scenario!=3) $fatal(1,"advance to GAP_500");
        next_ready();
        wait(dut.inject_evt); #1;
        if({enc_a,enc_b}!==2'b10) $fatal(1,"GAP must suppress the scheduled edge");
        wait(dut.wave_cmd==4); cycles(1);
        if(dut.wave_cmd!=2 || {enc_a,enc_b}!==2'b00) $fatal(1,"GAP must resume with skipped edge");
        // 입력 동기화가 끝난 DIAG와 READY 하강을 END 예정 클록에 맞춘다.
        wait(dut.controller.run_elapsed==FAULT_END_US-1);
        wait(dut.clock_us.div_count==CLOCKS_PER_US-2);
        @(negedge clk); diag_fault=1; test_ready=0;
        wait(dut.end_evt); #1;
        if(!dut.diag_evt || !dut.timing_valid) $fatal(1,"DIAG/END boundary capture");
        cycles(2);
        @(negedge clk); test_ready=0; diag_fault=0; cycles(6);
        if(dut.batch_active || dut.invalid) $fatal(1,"batch completion");
        press_start(); next_ready(); wait(dut.start_evt);
        @(negedge clk); sw=3'b100; btnD=1; cycles(8);
        if(dut.batch_active || {enc_a,enc_b}!==0)
            $fatal(1,"STOP during a mode change must end the active batch");
        @(negedge clk); sw=0; btnD=0; test_ready=0; cycles(10);

        press_start(); next_ready();
        wait(dut.start_evt); cycles(4);
        pulse_diag();
        wait(dut.end_evt); cycles(3);
        press_stop();
        @(negedge clk); test_ready=0; cycles(10);

        press_start(); next_ready();
        wait(dut.inject_evt); cycles(4);
        pulse_diag();
        wait(dut.end_evt); cycles(3);
        @(negedge clk); test_ready=0; cycles(10);
        if(!dut.batch_active || dut.wave_cmd!=0) $fatal(1,"must wait between runs");
        wait(idle_status_run==6);
        press_stop();

        press_start(); next_ready();
        wait(dut.controller.run_elapsed==NORMAL_END_US-1);
        wait(dut.clock_us.div_count==CLOCKS_PER_US-2);
        @(negedge clk); test_ready=0;
        wait(dut.controller.run_elapsed==NORMAL_END_US + READY_GRACE_US/4);
        @(negedge clk); test_ready=1;
        wait(dut.controller.run_elapsed==NORMAL_END_US + READY_GRACE_US/2);
        @(negedge clk); test_ready=0;
        wait(dut.abort_evt);
        if(dut.controller.run_elapsed != NORMAL_END_US + READY_GRACE_US)
            $fatal(1,"READY grace must expire from the first unresolved falling edge");
        wait(run_events==RUN_EVENT_COUNT && received==accepted);
        if(!baseline_status_seen || !observe_status_seen || !status_deferred)
            $fatal(1,"missing active or deferred STATUS coverage");
        if(led[1] || led[2]) $fatal(1,"unexpected overflow/invalid");
        @(negedge clk); btnU=1; sw=3'b111; cycles(12);
        if(!dut.local_active || dut.wave_cmd!=0) $fatal(1,"held button on mode entry");
        @(negedge clk); btnU=0; cycles(8);
        press_start();
        if(dut.run_seq!=7 || run_events!=RUN_EVENT_COUNT || dut.wave_cmd==0)
            $fatal(1,"local mode must reuse waveform without batch events");
        @(negedge clk); sw=0; cycles(10);
        if({enc_a,enc_b}!==0 || dut.local_active) $fatal(1,"local mode exit");
        $display("PASS: Top scenarios, DIAG timing, STATUS cadence/priority, UART sequence/CRC and STOP boundaries");
        $finish;
    end
    initial begin #6_000_000; $fatal(1,"Top timeout"); end
endmodule
