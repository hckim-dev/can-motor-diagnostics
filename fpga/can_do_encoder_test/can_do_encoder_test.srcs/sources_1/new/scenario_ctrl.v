`timescale 1ns / 1ps

// Scenario sequencer. UART byte parsing and board-input conditioning are external.
module scenario_ctrl #(
    parameter integer BASELINE_US = 1_000_000,
    parameter integer NORMAL_END_US = 3_000_000,
    parameter integer FAULT_END_US = 2_000_000,
    parameter integer GAP_US = 500_000,
    parameter integer READY_GRACE_US = 2_000,
    parameter integer LOCAL_BASELINE_US = BASELINE_US,
    parameter integer LOCAL_NORMAL_END_US = NORMAL_END_US,
    parameter integer LOCAL_FAULT_END_US = FAULT_END_US,
    parameter integer LOCAL_GAP_END_US = FAULT_END_US
)(
    input  wire        clk,
    input  wire        reset,
    input  wire        batch_start,
    input  wire        batch_stop,
    input  wire        ready,
    input  wire        ready_rise,
    input  wire        ready_fall,
    input  wire        diag,
    input  wire        diag_rise,
    input  wire        diag_seen,
    input  wire [31:0] tick_us,
    input  wire        overflow,
    input  wire        dbg_enable,
    input  wire [1:0]  dbg_sel,
    input  wire        dbg_start,
    input  wire        dbg_stop,
    output reg  [7:0]  scenario,
    output reg  [7:0]  phase,
    output reg  [15:0] run_seq,
    output reg  [2:0]  wave_cmd,
    output reg         start_evt,
    output reg         inject_evt,
    output reg         end_evt,
    output reg         abort_evt,
    output wire        aborted_hold,
    output reg         invalid,
    output reg         local_active,
    output reg         batch_active,
    output wire        active_batch_run,
    output wire        hold_at_boundary
);
    localparam [7:0] SC_IDLE=0, SC_NORMAL=1, SC_NO_EDGE=2, SC_GAP_500=3;
    localparam [2:0] W_IDLE=0, W_START=1, W_RUN=2, W_HOLD=3, W_RESUME=4;
    localparam [3:0] ST_IDLE=0, ST_WAIT_READY=1, ST_BASELINE=2,
                     ST_OBSERVE=3, ST_WAIT_END=4, ST_BATCH_DONE=5,
                     ST_ABORTED=6, ST_INVALID=7, ST_LOCAL_IDLE=8;

    reg [3:0] state;
    reg local_mode;
    reg gap_resumed;
    reg ready_drop_pending;
    reg [31:0] run_start_us;
    reg [31:0] ready_fall_us;
    wire [31:0] run_elapsed = tick_us - run_start_us;
    wire [31:0] ready_drop_elapsed = tick_us - ready_fall_us;
    wire [31:0] baseline_us = local_mode ? LOCAL_BASELINE_US : BASELINE_US;
    wire [31:0] end_us = local_mode ?
        (scenario == SC_NORMAL ? LOCAL_NORMAL_END_US :
         scenario == SC_GAP_500 ? LOCAL_GAP_END_US : LOCAL_FAULT_END_US) :
        (scenario == SC_NORMAL ? NORMAL_END_US : FAULT_END_US);
    assign active_batch_run = batch_active && !local_mode &&
                              (state == ST_BASELINE || state == ST_OBSERVE);
    wire grace_expired = ready_drop_pending && !diag_seen && !diag_rise &&
                         (ready_drop_elapsed >= READY_GRACE_US);

    // END와 겹친 READY 하강도 DIAG 유예를 마친 뒤 분류한다.
    wire awaiting_diag = active_batch_run && (ready_drop_pending || ready_fall) &&
                         !diag_seen && !diag_rise;

    // 관측 시작과 같은 틱의 A/B 전이를 막도록 마지막 기준 구간에서 HOLD를 예고한다.
    assign hold_at_boundary = state == ST_BASELINE && wave_cmd == W_RUN &&
                              scenario != SC_NORMAL &&
                              run_elapsed >= baseline_us - 1;
    assign aborted_hold = (state == ST_ABORTED);

    task launch_run;
        input [7:0] selected_scenario;
        input       is_local;
        begin
            if (!is_local && run_seq == 16'hffff) begin
                invalid <= 1'b1;
                batch_active <= 1'b0;
                state <= ST_INVALID;
                wave_cmd <= W_IDLE;
            end else begin
                scenario <= selected_scenario;
                phase <= 8'd1;
                gap_resumed <= 1'b0;
                ready_drop_pending <= 1'b0;
                state <= ST_BASELINE;
                wave_cmd <= W_START;
                if (is_local) begin
                    local_active <= 1'b1;
                end else begin
                    run_seq <= run_seq + 1'b1;
                    start_evt <= 1'b1;
                end
            end
        end
    endtask

    task advance_batch;
        begin
            wave_cmd <= W_IDLE;
            ready_drop_pending <= 1'b0;
            if (scenario == SC_GAP_500) begin
                batch_active <= 1'b0;
                state <= ST_BATCH_DONE;
            end else if (invalid || overflow || run_seq == 16'hffff) begin
                invalid <= 1'b1;
                batch_active <= 1'b0;
                state <= ST_INVALID;
            end else begin
                scenario <= scenario + 1'b1;
                state <= ST_WAIT_READY;
            end
        end
    endtask

    always @(posedge clk) begin
        if (reset) begin
            state <= ST_IDLE;
            local_mode <= 1'b0;
            local_active <= 1'b0;
            batch_active <= 1'b0;
            scenario <= SC_IDLE;
            phase <= 8'd0;
            run_seq <= 16'd0;
            wave_cmd <= W_IDLE;
            start_evt <= 1'b0;
            inject_evt <= 1'b0;
            end_evt <= 1'b0;
            abort_evt <= 1'b0;
            invalid <= 1'b0;
            gap_resumed <= 1'b0;
            ready_drop_pending <= 1'b0;
            run_start_us <= 32'd0;
            ready_fall_us <= 32'd0;
        end else begin
            start_evt <= 1'b0;
            inject_evt <= 1'b0;
            end_evt <= 1'b0;
            abort_evt <= 1'b0;

            if (overflow)
                invalid <= 1'b1;

            if (batch_active && batch_stop) begin
                abort_evt <= active_batch_run;
                batch_active <= 1'b0;
                local_active <= 1'b0;
                local_mode <= 1'b0;
                phase <= active_batch_run ? 8'd3 : 8'd0;
                wave_cmd <= W_IDLE;
                state <= ST_ABORTED;
                ready_drop_pending <= 1'b0;
            end else if (local_mode && (dbg_stop || !dbg_enable) &&
                         (state == ST_LOCAL_IDLE || state == ST_BASELINE || state == ST_OBSERVE)) begin
                wave_cmd <= W_IDLE;
                scenario <= SC_IDLE;
                phase <= 8'd0;
                ready_drop_pending <= 1'b0;
                if (dbg_enable) begin
                    state <= ST_LOCAL_IDLE;
                    local_active <= 1'b1;
                end else begin
                    state <= ST_IDLE;
                    local_mode <= 1'b0;
                    local_active <= 1'b0;
                end
            end else if (active_batch_run && grace_expired) begin
                abort_evt <= 1'b1;
                batch_active <= 1'b0;
                phase <= 8'd3;
                wave_cmd <= W_IDLE;
                state <= ST_ABORTED;
                ready_drop_pending <= 1'b0;
            end else begin
                if (overflow && (state == ST_IDLE || state == ST_WAIT_READY || state == ST_LOCAL_IDLE)) begin
                    invalid <= 1'b1;
                    batch_active <= 1'b0;
                    local_active <= 1'b0;
                    local_mode <= 1'b0;
                    phase <= 8'd0;
                    wave_cmd <= W_IDLE;
                    state <= ST_INVALID;
                end else begin
                    if (active_batch_run) begin
                        if (diag_seen || diag_rise)
                            ready_drop_pending <= 1'b0;
                        else if (ready_fall && !ready_drop_pending) begin
                            ready_drop_pending <= 1'b1;
                            ready_fall_us <= tick_us;
                        end
                    end

                    case (state)
                        ST_IDLE: begin
                            wave_cmd <= W_IDLE;
                            scenario <= SC_IDLE;
                            phase <= 8'd0;
                            local_active <= 1'b0;
                            if (batch_start) begin
                                if (invalid || overflow || run_seq == 16'hffff) begin
                                    invalid <= 1'b1;
                                    state <= ST_INVALID;
                                end else begin
                                    batch_active <= 1'b1;
                                    local_mode <= 1'b0;
                                    scenario <= SC_NORMAL;
                                    if (ready_rise && !diag)
                                        launch_run(SC_NORMAL, 1'b0);
                                    else
                                        state <= ST_WAIT_READY;
                                end
                            end else if (dbg_enable && !invalid) begin
                                local_mode <= 1'b1;
                                local_active <= 1'b1;
                                state <= ST_LOCAL_IDLE;
                            end
                        end

                        ST_WAIT_READY: begin
                            wave_cmd <= W_IDLE;
                            if (invalid || overflow) begin
                                invalid <= 1'b1;
                                batch_active <= 1'b0;
                                state <= ST_INVALID;
                            end else if (ready_rise && !diag) begin
                                launch_run(scenario, 1'b0);
                            end
                        end

                        ST_BASELINE: begin
                            wave_cmd <= W_RUN;
                            if (wave_cmd == W_START) begin
                                // A/B 초기화 및 BASELINE_START 캡처와 같은 클록을 기준으로 삼는다.
                                run_start_us <= tick_us;
                            end else if (run_elapsed >= baseline_us) begin
                                phase <= 8'd2;
                                state <= ST_OBSERVE;
                                if (!local_mode)
                                    inject_evt <= 1'b1;
                                if (scenario == SC_NORMAL) begin
                                    wave_cmd <= W_RUN;
                                end else begin
                                    wave_cmd <= W_HOLD;
                                    gap_resumed <= 1'b0;
                                end
                            end
                        end

                        ST_OBSERVE: begin
                            if (scenario == SC_NORMAL || gap_resumed)
                                wave_cmd <= W_RUN;
                            else
                                wave_cmd <= W_HOLD;

                            if (scenario == SC_GAP_500 && !gap_resumed &&
                                run_elapsed >= baseline_us + GAP_US) begin
                                wave_cmd <= W_RESUME;
                                gap_resumed <= 1'b1;
                            end

                            if (!awaiting_diag &&
                                run_elapsed >= end_us) begin
                                phase <= 8'd3;
                                if (local_mode) begin
                                    wave_cmd <= W_IDLE;
                                    local_active <= 1'b1;
                                    state <= ST_LOCAL_IDLE;
                                end else begin
                                    end_evt <= 1'b1;
                                    if (!ready)
                                        advance_batch();
                                    else
                                        state <= ST_WAIT_END;
                                end
                            end
                        end

                        ST_WAIT_END: begin
                            if (!ready || ready_fall)
                                advance_batch();
                        end

                        ST_BATCH_DONE: begin
                            wave_cmd <= W_IDLE;
                            if (!ready) begin
                                state <= ST_IDLE;
                                scenario <= SC_IDLE;
                                phase <= 8'd0;
                            end
                        end

                        ST_ABORTED: begin
                            wave_cmd <= W_IDLE;
                            if (!ready) begin
                                state <= ST_IDLE;
                                scenario <= SC_IDLE;
                                phase <= 8'd0;
                            end
                        end

                        ST_INVALID: begin
                            wave_cmd <= W_IDLE;
                            batch_active <= 1'b0;
                            local_active <= 1'b0;
                        end

                        ST_LOCAL_IDLE: begin
                            wave_cmd <= W_IDLE;
                            if (!dbg_enable) begin
                                local_mode <= 1'b0;
                                local_active <= 1'b0;
                                scenario <= SC_IDLE;
                                phase <= 8'd0;
                                state <= ST_IDLE;
                            end else if (dbg_start && dbg_sel != 2'd0 && !invalid) begin
                                launch_run({6'd0, dbg_sel}, 1'b1);
                            end
                        end

                        default: begin
                            state <= ST_INVALID;
                            invalid <= 1'b1;
                            batch_active <= 1'b0;
                            local_active <= 1'b0;
                            wave_cmd <= W_IDLE;
                        end
                    endcase
                end
            end
        end
    end
endmodule
