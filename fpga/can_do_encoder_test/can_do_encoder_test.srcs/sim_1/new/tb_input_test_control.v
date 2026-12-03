`timescale 1ns / 1ps

// Test area 1/3: board GPIO conditioning, test sequencing, A/B generation and DIAG capture.
module tb_input_test_control;
    localparam [2:0] W_IDLE=0, W_START=1, W_RUN=2, W_HOLD=3, W_RESUME=4;

    reg clk=1'b0, reset=1'b1;
    reg batch_start=1'b0, batch_stop=1'b0;
    reg test_ready=1'b1, diag_fault=1'b1;
    reg [31:0] tick_us=0;
    reg overflow=1'b0;
    reg dbg_enable=1'b0;
    reg [1:0] dbg_sel=0;
    reg dbg_start=1'b0, dbg_stop=1'b0;

    wire ready, ready_rise, ready_fall, diag, diag_rise;
    wire [7:0] scenario, phase;
    wire [15:0] run_seq;
    wire [2:0] wave_cmd;
    wire start_evt, inject_evt, end_evt, abort_evt;
    wire aborted_hold, invalid, local_active, batch_active;
    wire enc_a, enc_b;
    wire active_batch_run, hold_at_boundary;
    wire diag_evt, timing_valid, diag_seen;
    wire [31:0] t0_us, t1_us, latency_us;
    wire [3:0] ignored_an;
    wire [7:0] ignored_seg;
    wire tick_ce = !reset;

    integer start_count=0;
    integer inject_count=0;
    integer end_count=0;
    integer abort_count=0;
    integer diag_event_count=0;
    reg [1:0] previous_ab=2'b00;
    reg [1:0] expected_ab=2'b01;
    reg [2:0] previous_wave_cmd=W_IDLE;

    always #5 clk=~clk;

    always @(posedge clk) begin
        if (reset)
            tick_us <= 32'd0;
        else
            tick_us <= tick_us + 1'b1;

        if (start_evt) start_count <= start_count + 1;
        if (inject_evt) inject_count <= inject_count + 1;
        if (end_evt) end_count <= end_count + 1;
        if (abort_evt) abort_count <= abort_count + 1;
        if (diag_evt) diag_event_count <= diag_event_count + 1;
    end

    always @(negedge clk) begin
        if (!reset && wave_cmd == W_START && {enc_a, enc_b} !== 2'b00)
            $fatal(1, "encoder did not start at 00");
        if (reset || wave_cmd == W_IDLE || wave_cmd == W_START) begin
            previous_ab = {enc_a, enc_b};
            expected_ab = 2'b01;
            previous_wave_cmd = wave_cmd;
        end else if (wave_cmd == W_HOLD) begin
            if (previous_wave_cmd == W_HOLD && {enc_a, enc_b} !== previous_ab)
                $fatal(1, "A/B changed while HOLD was active");
            if (previous_wave_cmd != W_HOLD) begin
                case ({enc_a, enc_b})
                    2'b00: expected_ab=2'b01;
                    2'b01: expected_ab=2'b11;
                    2'b11: expected_ab=2'b10;
                    default: expected_ab=2'b00;
                endcase
            end
            previous_ab = {enc_a, enc_b};
            previous_wave_cmd = wave_cmd;
        end else if (wave_cmd == W_RUN || wave_cmd == W_RESUME) begin
            if ({enc_a, enc_b} !== previous_ab) begin
                if ({enc_a, enc_b} !== expected_ab)
                    $fatal(1, "quadrature order error: got %b expected %b", {enc_a,enc_b}, expected_ab);
                if (({enc_a,enc_b} ^ previous_ab) !== 2'b01 &&
                    ({enc_a,enc_b} ^ previous_ab) !== 2'b10)
                    $fatal(1, "quadrature transition changed both bits");
                case (expected_ab)
                    2'b01: expected_ab=2'b11;
                    2'b11: expected_ab=2'b10;
                    2'b10: expected_ab=2'b00;
                    default: expected_ab=2'b01;
                endcase
            end
            previous_ab = {enc_a, enc_b};
            previous_wave_cmd = wave_cmd;
        end
    end

    input_conditioner u_input_conditioner(
        .clk(clk), .reset(reset), .start(1'b0), .sw(2'b00),
        .test_ready(test_ready), .diag_fault(diag_fault),
        .ready(ready), .ready_rise(ready_rise), .ready_fall(ready_fall),
        .diag(diag), .diag_rise(diag_rise)
    );

    scenario_ctrl #(
        .BASELINE_US(30), .NORMAL_END_US(90), .FAULT_END_US(60),
        .GAP_US(15), .READY_GRACE_US(5)
    ) u_scenario_ctrl(
        .clk(clk), .reset(reset), .batch_start(batch_start), .batch_stop(batch_stop),
        .ready(ready), .ready_rise(ready_rise), .ready_fall(ready_fall),
        .diag(diag), .diag_rise(diag_rise), .diag_seen(diag_seen), .tick_us(tick_us),
        .overflow(overflow), .dbg_enable(dbg_enable), .dbg_sel(dbg_sel),
        .dbg_start(dbg_start), .dbg_stop(dbg_stop), .scenario(scenario), .phase(phase),
        .run_seq(run_seq), .wave_cmd(wave_cmd), .start_evt(start_evt),
        .inject_evt(inject_evt), .end_evt(end_evt), .abort_evt(abort_evt),
        .aborted_hold(aborted_hold), .invalid(invalid), .local_active(local_active),
        .batch_active(batch_active), .active_batch_run(active_batch_run),
        .hold_at_boundary(hold_at_boundary)
    );

    encoder_ab #(.QUAD_STEP_US(2)) u_encoder_ab(
        .clk(clk), .reset(reset), .tick_ce(tick_ce), .wave_cmd(wave_cmd), .hold_at_boundary(hold_at_boundary),
        .enc_a(enc_a), .enc_b(enc_b)
    );

    diag_capture u_diag_capture(
        .clk(clk), .reset(reset), .start_evt(start_evt), .inject_evt(inject_evt),
        .diag_rise(diag_rise && active_batch_run), .scenario(scenario), .tick_us(tick_us),
        .diag_evt(diag_evt), .t0_us(t0_us), .t1_us(t1_us),
        .latency_us(latency_us), .timing_valid(timing_valid), .diag_seen(diag_seen)
    );

    task cycles;
        input integer count;
        integer n;
        begin
            for (n=0; n<count; n=n+1) begin
                @(posedge clk);
                #1;
            end
        end
    endtask

    task pulse_batch_start;
        begin
            @(negedge clk); batch_start=1'b1;
            @(posedge clk); #1;
            @(negedge clk); batch_start=1'b0;
        end
    endtask

    task ready_high;
        begin test_ready=1'b1; cycles(5); end
    endtask

    task ready_low;
        begin @(negedge clk); test_ready=1'b0; end
    endtask

    task pulse_local_start;
        input [1:0] selected;
        begin
            @(negedge clk); dbg_sel=selected; dbg_start=1'b1;
            @(posedge clk); #1;
            @(negedge clk); dbg_start=1'b0;
        end
    endtask

    initial begin
        $display("TEST 1/3: board input + test control + A/B + response timing");
        cycles(4);
        reset=1'b0;
        cycles(6);
        if (ready_rise || diag_rise)
            $fatal(1, "HIGH-at-boot was incorrectly treated as a fresh rising edge");

        pulse_batch_start();
        if (!batch_active || run_seq!=0)
            $fatal(1, "batch must wait for a fresh READY rise after power-up");
        ready_low();
        diag_fault=1'b0;
        cycles(5);
        ready_high();
        cycles(2);
        if (scenario!=1 || phase!=1 || run_seq!=1 || start_count!=1)
            $fatal(1, "NORMAL did not start on the synchronized READY rise");

        // Four-phase sequence and one-bit-at-a-time checks are monitored every clock.
        cycles(27);
        if (phase!=2 || inject_count!=1 || wave_cmd!=W_RUN)
            $fatal(1, "NORMAL baseline boundary is incorrect");
        cycles(60);
        if (phase!=3 || end_count!=1 || scenario!=1 || wave_cmd!=W_RUN)
            $fatal(1, "NORMAL END or post-END waveform behavior is incorrect");

        ready_low();
        cycles(2);
        ready_high();
        cycles(2);
        if (scenario!=2 || phase!=1 || run_seq!=2 || start_count!=2)
            $fatal(1, "NO_EDGE did not start as the second automatic case");
        cycles(30);
        if (phase!=2 || inject_count!=2 || wave_cmd!=W_HOLD)
            $fatal(1, "NO_EDGE did not inject and hold at 1 second");

        // Drop READY first, then raise DIAG within the documented grace interval.
        ready_low();
        cycles(1);
        diag_fault=1'b1;
        cycles(5);
        if (aborted_hold || abort_count!=0 || !diag_seen || !timing_valid)
            $fatal(1, "DIAG inside the READY grace interval was not accepted");
        if (latency_us==0 || t1_us<=t0_us || latency_us != (t1_us-t0_us) || diag_event_count!=1)
            $fatal(1, "DIAG response interval was not measured from t0");
        diag_fault=1'b0;
        cycles(25);
        if (phase!=3 || end_count!=2 || scenario!=3 || run_seq!=2)
            $fatal(1, "NO_EDGE did not finish before the next case");

        ready_high();
        cycles(2);
        if (scenario!=3 || phase!=1 || run_seq!=3 || start_count!=3)
            $fatal(1, "GAP_500 did not start as the third automatic case");
        cycles(30);
        if (inject_count!=3 || wave_cmd!=W_HOLD)
            $fatal(1, "GAP_500 did not enter HOLD at baseline end");
        cycles(11);
        if (wave_cmd!=W_RESUME)
            $fatal(1, "GAP_500 did not resume after 500 ms equivalent");
        cycles(1);
        if (wave_cmd!=W_RUN)
            $fatal(1, "RESUME was not a single transition command");
        cycles(15);
        if (phase!=3 || end_count!=3 || !batch_active)
            $fatal(1, "GAP_500 END or final READY wait is incorrect");
        ready_low();
        cycles(5);
        if (batch_active || aborted_hold || invalid)
            $fatal(1, "automatic three-case batch did not complete cleanly");

        dbg_enable=1'b1; cycles(1);
        if (!local_active)
            $fatal(1, "SW14-equivalent did not select local waveform mode");
        pulse_local_start(2'd3);
        if (scenario!=3 || phase!=1 || run_seq!=3 || start_count!=3)
            $fatal(1, "local pattern must not create a batch run or UART event");
        dbg_stop=1'b1; cycles(1); dbg_stop=1'b0;
        if (!local_active || wave_cmd!=W_IDLE || scenario!=0)
            $fatal(1, "local stop did not return A/B to idle");
        dbg_enable=1'b0; cycles(1);

        // UART start wins if it coincides with a request to enter local mode.
        pulse_batch_start();
        if (!batch_active || local_active)
            $fatal(1, "UART batch start did not take priority over local mode");
        ready_high();
        cycles(2);
        if (run_seq!=4 || start_count!=4 || local_active)
            $fatal(1, "UART batch did not resume after local mode");
        batch_stop=1'b1; cycles(1); batch_stop=1'b0; cycles(1);
        if (!aborted_hold || abort_count!=1)
            $fatal(1, "batch STOP did not emit ABORT");

        $display("PASS 1/3: input qualification, batch control, quadrature and DIAG timing");
        $finish;
    end

    initial begin
        #100000;
        $fatal(1, "tb_input_test_control timeout");
    end
endmodule
