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
    reg [4:0] candidate, stable;
    reg [WIDTH-1:0] count;
    reg start_armed, stop_armed;
    always @(posedge clk) begin
        if (reset) begin
            meta <= 0; synced <= 0; candidate <= 0; stable <= 0;
            count <= 0; selection <= 0;
            start_pulse <= 0; stop_pulse <= 0;
            start_armed <= 0; stop_armed <= 0;
        end else begin
            meta <= {start_button, stop_button, sw};
            synced <= meta;
            start_pulse <= 0;
            stop_pulse <= 0;
            if (synced != candidate) begin
                candidate <= synced;
                count <= 0;
            end else if (count == STABLE_CYCLES - 1) begin
                stable <= candidate;
                selection <= candidate[2:0];
                if (!candidate[4]) start_armed <= 1;
                if (!candidate[3]) stop_armed <= 1;
                if (candidate[2] != stable[2]) begin
                    start_armed <= !candidate[4];
                    stop_armed <= !candidate[3];
                end else begin
                    if (candidate[4] && !stable[4] && start_armed) begin
                        start_pulse <= 1;
                        start_armed <= 0;
                    end
                    if (candidate[3] && !stable[3] && stop_armed) begin
                        stop_pulse <= 1;
                        stop_armed <= 0;
                    end
                end
            end else begin
                count <= count + 1'b1;
            end
        end
    end
endmodule
