`timescale 1ns / 1ps

// Registered quadrature A/B generator. RESUME advances once immediately.
module encoder_ab #(
    parameter integer QUAD_STEP_US = 12_500
)(
    input  wire       clk,
    input  wire       reset,
    input  wire       tick_ce,
    input  wire [2:0] wave_cmd,
    input  wire       hold_at_boundary,
    output reg        enc_a,
    output reg        enc_b
);
    localparam [2:0] W_IDLE=0, W_START=1, W_RUN=2, W_HOLD=3, W_RESUME=4;

    reg [1:0] phase;
    reg [31:0] step_count;
    reg resume_seen;

    task advance_phase;
        begin
            phase <= phase + 1'b1;
            case (phase)
                2'd0: begin enc_a <= 1'b0; enc_b <= 1'b1; end // 00 -> 01
                2'd1: begin enc_a <= 1'b1; enc_b <= 1'b1; end // 01 -> 11
                2'd2: begin enc_a <= 1'b1; enc_b <= 1'b0; end // 11 -> 10
                default: begin enc_a <= 1'b0; enc_b <= 1'b0; end // 10 -> 00
            endcase
        end
    endtask

    always @(posedge clk) begin
        if (reset || wave_cmd == W_IDLE) begin
            phase <= 2'd0;
            step_count <= 32'd0;
            enc_a <= 1'b0;
            enc_b <= 1'b0;
            resume_seen <= 1'b0;
        end else if (wave_cmd == W_START) begin
            phase <= 2'd0;
            step_count <= 32'd0;
            enc_a <= 1'b0;
            enc_b <= 1'b0;
            resume_seen <= 1'b0;
        end else if (wave_cmd == W_HOLD || hold_at_boundary) begin
            step_count <= 32'd0;
            resume_seen <= 1'b0;
        end else if (wave_cmd == W_RESUME) begin
            if (!resume_seen) begin
                advance_phase();
                step_count <= 32'd0;
                resume_seen <= 1'b1;
            end
        end else begin // W_RUN
            resume_seen <= 1'b0;
            if (tick_ce) begin
                if (step_count >= QUAD_STEP_US - 1) begin
                    step_count <= 32'd0;
                    advance_phase();
                end else begin
                    step_count <= step_count + 1'b1;
                end
            end
        end
    end
endmodule
