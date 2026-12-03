`timescale 1ns/1ps

module board_controls #(
    parameter integer STABLE_CYCLES = 2_000_000
)(
    input wire clk,
    input wire reset,
    input wire [2:0] sw,
    input wire start_button,
    input wire stop_button,
    output reg [2:0] selection,
    output reg start_pulse,
    output reg stop_pulse
);
    localparam integer WIDTH = STABLE_CYCLES > 1 ? $clog2(STABLE_CYCLES) : 1;
    (* ASYNC_REG = "TRUE" *) reg [4:0] meta, synced;
    reg [3:0] candidate, stable;
    reg [WIDTH-1:0] count;
    reg start_armed;
    reg stop_candidate, stop_stable, stop_armed;
    reg [WIDTH-1:0] stop_count;
    always @(posedge clk) begin
        if (reset) begin
            meta <= 0; synced <= 0; candidate <= 0; stable <= 0;
            count <= 0; selection <= 0;
            start_pulse <= 0; stop_pulse <= 0;
            start_armed <= 0;
            stop_candidate <= 0; stop_stable <= 0; stop_armed <= 0;
            stop_count <= 0;
        end else begin
            meta <= {stop_button, start_button, sw};
            synced <= meta;
            start_pulse <= 0;
            stop_pulse <= 0;
            if (synced[3:0] != candidate) begin
                candidate <= synced[3:0];
                count <= 0;
            end else if (count == STABLE_CYCLES - 1) begin
                stable <= candidate;
                selection <= candidate[2:0];
                if (candidate[2] != stable[2]) begin
                    start_armed <= !candidate[3];
                end else if (!candidate[3]) begin
                    start_armed <= 1;
                end else if (!stable[3] && start_armed) begin
                    start_pulse <= !stop_stable;
                    start_armed <= 0;
                end
            end else begin
                count <= count + 1'b1;
            end

            // 스위치와 시작 버튼이 바뀌어도 중단 입력의 안정 확인은 계속한다.
            if (synced[4] != stop_candidate) begin
                stop_candidate <= synced[4];
                stop_count <= 0;
            end else if (stop_count == STABLE_CYCLES - 1) begin
                stop_stable <= stop_candidate;
                if (!stop_candidate) begin
                    stop_armed <= 1;
                end else if (!stop_stable && stop_armed) begin
                    stop_pulse <= 1;
                    stop_armed <= 0;
                end
            end else begin
                stop_count <= stop_count + 1'b1;
            end
        end
    end
endmodule
