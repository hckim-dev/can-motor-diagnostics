`timescale 1ns / 1ps

module top #(
    parameter integer CLOCK_HZ = 100_000_000,
    parameter integer FIFO_DEPTH = 16,
    parameter integer CLOCKS_PER_BIT = 868,
    parameter [15:0] INITIAL_TX_SEQ = 16'd3
)(
    input  wire         clk,
    input  wire         reset,
    input  wire [2:0]   sw,
    input  wire         btnU,
    input  wire         btnD,
    output wire         uart_tx,
    output wire [3:0]   an,
    output wire [7:0]   seg,
    output wire [15:0]  led
);
    localparam integer CLOCKS_PER_MS = CLOCK_HZ / 1000;
    localparam integer MS_COUNT_WIDTH = $clog2(CLOCKS_PER_MS);
    localparam [2:0] ERROR_001 = 3'd4;
    localparam [2:0] ERROR_002 = 3'd5;

    wire w_clk = clk;
    reg btn_u_meta;
    reg btn_u_sync;
    reg btn_u_previous;
    reg btn_d_meta;
    reg btn_d_sync;
    reg [2:0] sw_meta;
    reg [2:0] sw_sync;
    reg [MS_COUNT_WIDTH-1:0] ms_count;
    reg tick_1ms;

    wire event_valid = btn_u_sync && !btn_u_previous;
    wire event_ready;
    wire overflow_latched;
    wire [2:0] fnd_state = overflow_latched ? ERROR_001 :
                           btn_d_sync ? ERROR_002 : sw_sync;
    wire [13:0] fnd_data = {11'd0, fnd_state};
    wire [15:0] uart_flags = 16'h0001 |
                             ((overflow_latched || btn_d_sync) ? 16'h0008 : 16'h0000);

    // shortcut: btnU is synchronized only; add debounce if one press must create exactly one frame.
    always @(posedge w_clk) begin
        if (reset) begin
            btn_u_meta <= 1'b0;
            btn_u_sync <= 1'b0;
            btn_u_previous <= 1'b0;
            btn_d_meta <= 1'b0;
            btn_d_sync <= 1'b0;
            sw_meta <= 3'b000;
            sw_sync <= 3'b000;
        end else begin
            btn_u_meta <= btnU;
            btn_u_sync <= btn_u_meta;
            btn_u_previous <= btn_u_sync;
            btn_d_meta <= btnD;
            btn_d_sync <= btn_d_meta;
            sw_meta <= sw;
            sw_sync <= sw_meta;
        end
    end

    always @(posedge w_clk) begin
        if (reset) begin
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

    event_uart_pipeline #(
        .FIFO_DEPTH(FIFO_DEPTH),
        .CLOCKS_PER_BIT(CLOCKS_PER_BIT),
        .INITIAL_TX_SEQ(INITIAL_TX_SEQ)
    ) uart_pipeline (
        .clk(w_clk),
        .reset(reset),
        .event_valid(event_valid),
        .event_ready(event_ready),
        .event_kind(8'd3),
        .run_seq(16'd1),
        .scenario(8'd2),
        .phase(8'd2),
        .tick_us(32'd1_000_000),
        .value(32'd0),
        .flags(uart_flags),
        .overflow_latched(overflow_latched),
        .uart_tx_pin(uart_tx)
    );

    fnd_controller board_display (
        .clk(w_clk),
        .reset(reset),
        .tick(tick_1ms),
        .in_data(fnd_data),
        .dp_enable(1'b0),
        .an(an),
        .seg(seg)
    );

    assign led[0] = event_ready;
    assign led[1] = overflow_latched;
    assign led[2] = btn_d_sync;
    assign led[15:3] = 13'd0;
endmodule
