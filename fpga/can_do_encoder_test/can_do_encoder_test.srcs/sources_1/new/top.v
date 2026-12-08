`timescale 1ns / 1ps

module top #(
    parameter integer CLOCK_HZ = 100_000_000,
    parameter integer FIFO_DEPTH = 16,
    parameter integer CLOCKS_PER_BIT = 868,
    parameter [15:0] INITIAL_TX_SEQ = 16'd3,
    parameter integer STATUS_PERIOD_MS = 100
)(
    input  wire         clk,
    input  wire         reset,
    input  wire [2:0]   sw,
    input  wire         btnU,
    input  wire         btnD,
    input  wire         test_ready,
    input  wire         diag_fault,
    output wire         enc_a,
    output wire         enc_b,
    output wire         uart_tx,
    output wire [3:0]   an,
    output wire [7:0]   seg,
    output wire [15:0]  led
);
    localparam integer CLOCKS_PER_MS = CLOCK_HZ / 1000;
    localparam integer MS_COUNT_WIDTH = $clog2(CLOCKS_PER_MS);
    localparam integer STATUS_COUNT_WIDTH = (STATUS_PERIOD_MS > 1) ? $clog2(STATUS_PERIOD_MS) : 1;
    localparam [2:0] ERROR_001 = 3'd4;
    localparam [2:0] ERROR_002 = 3'd5;

    wire w_clk = clk;
    (* ASYNC_REG = "TRUE" *) reg [1:0] reset_sync = 2'b11;
    wire core_reset = reset_sync[1];
    wire [2:0] sw_sync;
    wire start_pulse, stop_pulse;
    reg [MS_COUNT_WIDTH-1:0] ms_count;
    reg tick_1ms;

    wire event_valid;
    wire event_ready;
    wire uart_overflow, scheduler_overflow;
    wire overflow_latched = uart_overflow || scheduler_overflow;
    wire ready, ready_rise, ready_fall, diag, diag_rise;
    wire [31:0] tick_us, t0_us, t1_us, latency_us;
    wire tick_ce;
    wire [7:0] scenario, phase;
    wire [15:0] run_seq;
    wire [2:0] wave_cmd;
    wire start_evt, inject_evt, end_evt, abort_evt, diag_evt;
    wire aborted_hold, invalid, local_active, batch_active, timing_valid, diag_seen;
    wire active_batch_run, hold_at_boundary;
    wire scheduled_valid, uart_queue_idle;
    wire [119:0] scheduled_data;
    wire [119:0] event_data;
    reg [STATUS_COUNT_WIDTH-1:0] status_ms;
    reg status_pending;
    wire [2:0] fnd_state = overflow_latched ? ERROR_001 :
                           invalid ? ERROR_002 :
                           phase == 3 ? 3'd3 :
                           wave_cmd != 0 ? 3'd2 :
                           (batch_active || local_active) ? 3'd1 : 3'd0;
    wire [13:0] fnd_data = {11'd0, fnd_state};
    wire [15:0] uart_flags = {12'd0, overflow_latched || invalid,
                              timing_valid, diag, ready};

    // 보드 스위치는 즉시 리셋을 걸고, 해제는 내부 클록의 두 단계에 맞춘다.
    always @(posedge w_clk or posedge reset) begin
        if (reset)
            reset_sync <= 2'b11;
        else
            reset_sync <= {reset_sync[0], 1'b0};
    end

    board_controls #(.STABLE_CYCLES(CLOCK_HZ / 50)) controls (
        .clk(w_clk), .reset(core_reset), .sw(sw),
        .start_button(btnU), .stop_button(btnD), .selection(sw_sync),
        .start_pulse(start_pulse), .stop_pulse(stop_pulse)
    );
    timebase #(.CLOCK_HZ(CLOCK_HZ)) clock_us (
        .clk(w_clk), .reset(core_reset), .tick(tick_ce), .tick_us(tick_us)
    );
    input_conditioner inputs (
        .clk(w_clk), .reset(core_reset), .start(1'b0), .sw(2'd0),
        .test_ready(test_ready), .diag_fault(diag_fault),
        .ready(ready), .ready_rise(ready_rise), .ready_fall(ready_fall),
        .diag(diag), .diag_rise(diag_rise)
    );

    // shortcut: board buttons supply batch pulses until the UART command format is agreed.
    wire batch_start = !sw_sync[2] && start_pulse && !stop_pulse;
    wire batch_stop = stop_pulse;
    scenario_ctrl #(
        .LOCAL_BASELINE_US(2_000_000),
        .LOCAL_NORMAL_END_US(7_000_000),
        .LOCAL_FAULT_END_US(7_000_000),
        .LOCAL_GAP_END_US(7_500_000)
    ) controller (
        .clk(w_clk), .reset(core_reset), .batch_start(batch_start), .batch_stop(batch_stop),
        .ready(ready), .ready_rise(ready_rise), .ready_fall(ready_fall),
        .diag(diag), .diag_rise(diag_rise), .diag_seen(diag_seen), .tick_us(tick_us),
        .overflow(overflow_latched), .dbg_enable(sw_sync[2]), .dbg_sel(sw_sync[1:0]),
        .dbg_start(start_pulse), .dbg_stop(stop_pulse),
        .scenario(scenario), .phase(phase), .run_seq(run_seq), .wave_cmd(wave_cmd),
        .start_evt(start_evt), .inject_evt(inject_evt), .end_evt(end_evt), .abort_evt(abort_evt),
        .aborted_hold(aborted_hold), .invalid(invalid),
        .local_active(local_active), .batch_active(batch_active),
        .active_batch_run(active_batch_run), .hold_at_boundary(hold_at_boundary)
    );
    wire basic_a, basic_b, captured_a, captured_b;
    encoder_ab encoder (
        .clk(w_clk), .reset(core_reset), .tick_ce(tick_ce), .wave_cmd(wave_cmd),
        .hold_at_boundary(hold_at_boundary),
        .enc_a(basic_a), .enc_b(basic_b)
    );
    captured_encoder measured_encoder (
        .clk(w_clk), .reset(core_reset || !local_active), .wave_cmd(wave_cmd),
        .enc_a(captured_a), .enc_b(captured_b)
    );
    assign enc_a = local_active ? captured_a : basic_a;
    assign enc_b = local_active ? captured_b : basic_b;
    diag_capture capture (
        .clk(w_clk), .reset(core_reset), .start_evt(start_evt), .inject_evt(inject_evt),
        .diag_rise(diag_rise && active_batch_run),
        .scenario(scenario), .tick_us(tick_us),
        .diag_evt(diag_evt), .t0_us(t0_us), .t1_us(t1_us),
        .latency_us(latency_us), .timing_valid(timing_valid), .diag_seen(diag_seen)
    );

    // Align controller pulses with the registered DIAG result, including END ties.
    reg [3:0] delayed_events;
    reg [15:0] saved_run_seq;
    reg [7:0] saved_scenario, saved_phase, run_scenario;
    reg [31:0] saved_tick;
    reg [15:0] saved_flags;
    always @(posedge w_clk) begin
        if (core_reset) begin
            delayed_events <= 0; saved_run_seq <= 0;
            saved_scenario <= 0; saved_phase <= 0; run_scenario <= 0;
            saved_tick <= 0; saved_flags <= 0;
        end else begin
            delayed_events <= {abort_evt, end_evt, inject_evt, start_evt};
            saved_run_seq <= run_seq;
            if (start_evt) run_scenario <= scenario;
            saved_scenario <= start_evt ? scenario : run_scenario;
            saved_phase <= phase;
            saved_tick <= tick_us;
            saved_flags <= uart_flags;
        end
    end
    wire [15:0] measured_flags = {saved_flags[15:3],
                                 timing_valid, saved_flags[1:0]};
    wire [4:0] event_requests = {delayed_events[3:2], diag_evt, delayed_events[1:0]};
    event_scheduler scheduler (
        .clk(w_clk), .reset(core_reset),
        .requests(event_requests),
        .records({
            {8'd6, saved_run_seq, saved_scenario, 8'd3, saved_tick, 32'd0, saved_flags},
            {8'd5, saved_run_seq, saved_scenario, 8'd3, saved_tick, 32'd0, measured_flags},
            {8'd4, saved_run_seq, saved_scenario, saved_phase, t1_us,
             (timing_valid ? latency_us : 32'd0), measured_flags},
            {8'd3, saved_run_seq, saved_scenario, 8'd2, saved_tick, 32'd0, saved_flags},
            {8'd2, saved_run_seq, saved_scenario, 8'd1, saved_tick, 32'd0,
             {saved_flags[15:3], 1'b0, saved_flags[1:0]}}
        }),
        .event_valid(scheduled_valid), .event_data(scheduled_data), .event_ready(event_ready),
        .overflow_latched(scheduler_overflow)
    );

    always @(posedge w_clk) begin
        if (core_reset) begin
            ms_count <= 0;
            tick_1ms <= 1'b0;
        end else if (ms_count == CLOCKS_PER_MS - 1) begin
            ms_count <= 0;
            tick_1ms <= 1'b1;
        end else begin
            ms_count <= ms_count + 1'b1;
            tick_1ms <= 1'b0;
        end
    end

    // 시험 이벤트가 대기 중이면 STATUS 요청 하나만 남기고 송신 시점의 상태를 담는다.
    wire send_status = status_pending && uart_queue_idle && !scheduled_valid &&
                       !event_requests && !(start_evt || inject_evt || end_evt || abort_evt);
    wire [119:0] status_data = {
        8'd1, run_seq, (active_batch_run ? scenario : 8'd0),
        (active_batch_run ? phase : 8'd0), tick_us, 32'd0,
        {uart_flags[15:3], active_batch_run && timing_valid, uart_flags[1:0]}
    };
    assign event_valid = scheduled_valid || send_status;
    assign event_data = send_status ? status_data : scheduled_data;

    always @(posedge w_clk) begin
        if (core_reset) begin
            status_ms <= 0;
            status_pending <= 1'b1;
        end else begin
            if (send_status)
                status_pending <= 1'b0;
            if (tick_1ms) begin
                if (status_ms == STATUS_PERIOD_MS - 1) begin
                    status_ms <= 0;
                    status_pending <= !send_status;
                end else begin
                    status_ms <= status_ms + 1'b1;
                end
            end
        end
    end

    event_uart_pipeline #(
        .FIFO_DEPTH(FIFO_DEPTH),
        .CLOCKS_PER_BIT(CLOCKS_PER_BIT),
        .INITIAL_TX_SEQ(INITIAL_TX_SEQ)
    ) uart_pipeline (
        .clk(w_clk),
        .reset(core_reset),
        .event_valid(event_valid),
        .event_ready(event_ready),
        .queue_idle(uart_queue_idle),
        .event_kind(event_data[119:112]),
        .run_seq(event_data[111:96]),
        .scenario(event_data[95:88]),
        .phase(event_data[87:80]),
        .tick_us(event_data[79:48]),
        .value(event_data[47:16]),
        .flags(event_data[15:0]),
        .overflow_latched(uart_overflow),
        .uart_tx_pin(uart_tx)
    );

    fnd_controller u_fnd_controller (
        .clk(w_clk),
        .reset(core_reset),
        .tick(tick_1ms),
        .in_data(fnd_data),
        .dp_enable(1'b0),
        .an(an),
        .seg(seg)
    );

    assign led[0] = event_ready;
    assign led[1] = overflow_latched;
    assign led[2] = invalid;
    assign led[3] = ready;
    assign led[4] = diag;
    assign led[5] = batch_active;
    assign led[6] = local_active;
    assign led[15:7] = 9'd0;
endmodule
