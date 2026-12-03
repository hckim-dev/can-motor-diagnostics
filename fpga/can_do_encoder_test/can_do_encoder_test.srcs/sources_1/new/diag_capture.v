`timescale 1ns / 1ps

// 주입 후 첫 DIAG 지연과 정상·기준 구간의 비계측 상승을 기록한다.
module diag_capture(
    input  wire        clk,
    input  wire        reset,
    input  wire        start_evt,
    input  wire        inject_evt,
    input  wire        diag_rise,
    input  wire [7:0]  scenario,
    input  wire [31:0] tick_us,
    output reg         diag_evt,
    output reg  [31:0] t0_us,
    output reg  [31:0] t1_us,
    output reg  [31:0] latency_us,
    output reg         timing_valid,
    output reg         diag_seen
);
    localparam [7:0] SC_NO_EDGE=2, SC_GAP_500=3;
    reg t0_valid;
    reg capture_done;
    reg unmeasured_reported;

    always @(posedge clk) begin
        if (reset) begin
            diag_evt <= 1'b0;
            t0_us <= 32'd0;
            t1_us <= 32'd0;
            latency_us <= 32'd0;
            timing_valid <= 1'b0;
            diag_seen <= 1'b0;
            t0_valid <= 1'b0;
            capture_done <= 1'b0;
            unmeasured_reported <= 1'b0;
        end else begin
            diag_evt <= 1'b0;

            if (start_evt) begin
                t0_us <= 32'd0;
                t1_us <= 32'd0;
                latency_us <= 32'd0;
                timing_valid <= 1'b0;
                diag_seen <= 1'b0;
                t0_valid <= 1'b0;
                capture_done <= 1'b0;
                unmeasured_reported <= 1'b0;
            end else if (inject_evt && (scenario == SC_NO_EDGE || scenario == SC_GAP_500)) begin
                t0_us <= tick_us;
                t0_valid <= 1'b1;
                if (diag_rise && !capture_done) begin
                    t1_us <= tick_us;
                    latency_us <= 32'd0;
                    timing_valid <= 1'b1;
                    diag_seen <= 1'b1;
                    diag_evt <= 1'b1;
                    capture_done <= 1'b1;
                end
            end else if (t0_valid && !capture_done && diag_rise) begin
                t1_us <= tick_us;
                latency_us <= tick_us - t0_us;
                timing_valid <= 1'b1;
                diag_seen <= 1'b1;
                diag_evt <= 1'b1;
                capture_done <= 1'b1;
            end else if (diag_rise && !capture_done && !unmeasured_reported) begin
                t1_us <= tick_us;
                diag_evt <= 1'b1;
                unmeasured_reported <= 1'b1;
            end
        end
    end
endmodule
