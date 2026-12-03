`timescale 1ns/1ps

module event_uart_pipeline #(
    parameter integer FIFO_DEPTH = 16,
    parameter integer CLOCKS_PER_BIT = 868,
    parameter [15:0] INITIAL_TX_SEQ = 16'd0
) (
    input  wire          clk,
    input  wire          reset,
    input  wire          event_valid,
    output wire          event_ready,
    output wire          queue_idle,
    input  wire [7:0]    event_kind,
    input  wire [15:0]   run_seq,
    input  wire [7:0]    scenario,
    input  wire [7:0]    phase,
    input  wire [31:0]   tick_us,
    input  wire [31:0]   value,
    input  wire [15:0]   flags,
    output wire          overflow_latched,
    output wire          uart_tx_pin
);
    wire [119:0] incoming_event = {
        event_kind, run_seq, scenario, phase, tick_us, value, flags
    };
    wire fifo_valid;
    wire [119:0] fifo_data;
    wire fifo_pop;
    wire frame_byte_valid;
    wire [7:0] frame_byte;
    wire uart_byte_ready;

    assign queue_idle = !fifo_valid && fifo_pop;

    event_fifo #(
        .WIDTH(120),
        .DEPTH(FIFO_DEPTH)
    ) event_queue (
        .clk(clk),
        .reset(reset),
        .push_valid(event_valid),
        .push_data(incoming_event),
        .push_ready(event_ready),
        .pop_valid(fifo_valid),
        .pop_data(fifo_data),
        .pop_ready(fifo_pop),
        .overflow_latched(overflow_latched)
    );

    frame_encoder #(
        .INITIAL_TX_SEQ(INITIAL_TX_SEQ)
    ) encoder (
        .clk(clk),
        .reset(reset),
        .event_valid(fifo_valid),
        .event_data(fifo_data),
        .event_ready(fifo_pop),
        .byte_valid(frame_byte_valid),
        .byte_data(frame_byte),
        .byte_ready(uart_byte_ready),
        .tx_seq()
    );

    uart_tx #(
        .CLOCKS_PER_BIT(CLOCKS_PER_BIT)
    ) serial_output (
        .clk(clk),
        .reset(reset),
        .byte_valid(frame_byte_valid),
        .byte_data(frame_byte),
        .byte_ready(uart_byte_ready),
        .tx(uart_tx_pin)
    );
endmodule
