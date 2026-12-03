`timescale 1ns/1ps

module uart_tx #(
    parameter integer CLOCKS_PER_BIT = 868
) (
    input  wire        clk,
    input  wire        reset,
    input  wire        byte_valid,
    input  wire [7:0]  byte_data,
    output wire        byte_ready,
    output wire        tx
);
    localparam integer COUNTER_WIDTH = CLOCKS_PER_BIT > 1 ? $clog2(CLOCKS_PER_BIT) : 1;

    reg [COUNTER_WIDTH-1:0] clock_count;
    reg [3:0] bits_left;
    reg [9:0] shift_register;

    assign byte_ready = bits_left == 0;
    assign tx = byte_ready ? 1'b1 : shift_register[0];

    always @(posedge clk) begin
        if (reset) begin
            clock_count <= 0;
            bits_left <= 0;
            shift_register <= 10'h3FF;
        end else if (byte_ready) begin
            if (byte_valid) begin
                shift_register <= {1'b1, byte_data, 1'b0};
                bits_left <= 4'd10;
                clock_count <= CLOCKS_PER_BIT - 1;
            end
        end else if (clock_count == 0) begin
            shift_register <= {1'b1, shift_register[9:1]};
            bits_left <= bits_left - 1'b1;
            clock_count <= CLOCKS_PER_BIT - 1;
        end else begin
            clock_count <= clock_count - 1'b1;
        end
    end
endmodule
